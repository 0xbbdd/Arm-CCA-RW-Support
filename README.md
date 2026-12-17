# Arm CCA Read/Write (RW) Granule Protection Support

This repository contains the patches and test tooling used to prototype
**read-only / read-write (RO/RW) Granule Protection Information (GPI)** support
on top of the [Linaro QEMU CCA environment](https://linaro.atlassian.net/wiki/spaces/QEMU/pages/29051027459/Building+an+RME+stack+for+QEMU).

Upstream Arm CCA/RME only distinguishes *which* security state (Secure,
Non-secure, Root, Realm) owns a granule. The patches in this repository add a
RW bit to the GPI so that a granule can additionally be marked read-only for
its owning state, and wire this check through TF-A (EL3), QEMU (GPT walk) and
the host Linux (SMC interface).

## Repository layout

| Path | Description |
| ---- | ----------- |
| `trusted-firmware-a.diff` | TF-A (EL3) changes: new GPI encoding, `gpt_set_gpi()`/`gpt_get_gpi()`, the GPT SMC service (`services/std_svc/gpt_svc.c`) and the mapped GPT copy area at `0xC0000000`. |
| `linux.diff` | Host Linux changes: SMC call wrappers (`asm/gpt_smc.h`, `asm/gpt_cmds.h`) and reservation of the `0xC0000000`/`0xD0000000` GPT scratch areas. |
| `qemu.diff` | QEMU changes: RO/RW granularity in `granule_protection_check()` (`target/arm/ptw.c`), new `GPCF_RW` fault class and the matching GPI decoding. |
| `build.diff` | Linaro build changes: adds `-monitor stdio` to the `run-only` QEMU command line. |
| `rw_cca_interface/` | Test interface: a kernel module exposing `/dev/rw_cca_char`, a user-space library (`lib_rw_cca.c`) and an example program (`example.c`). |
| `generate-diff.sh` | Helper script that regenerates the per-component `.diff` files from the component Git trees. |

## Prerequisites

- An x86_64 Linux host with roughly 50 GB of free disk space.
- `git`, `repo`, `socat`, Python 3, `make`, `gcc` and the usual AArch64
  cross-build dependencies. See the Linaro wiki page linked above for the full package
  list.
- Network access to `git.codelinaro.org`.

## Build

The steps below assume the Linaro CCA workspace lives in `~/cca` and this
repository is checked out at `~/Arm-CCA-RW-Support`. Adjust the two variables
if your paths differ.

### 1. Fetch the Linaro CCA stack

```bash
mkdir -p ~/cca
cd ~/cca
repo init -u https://git.codelinaro.org/linaro/dcap/op-tee-4.2.0/manifest.git -b cca/v8 -m qemu_v8_cca.xml
repo sync -j8 --no-clone-bundle
```

After the sync, `~/cca` contains the `trusted-firmware-a/`, `linux/`, `qemu/`
and `build/` Git projects (among others).

### 2. Apply the patches

```bash
export CCA=~/cca
export SUPPORT=~/Arm-CCA-RW-Support

cd "$CCA"
git -C trusted-firmware-a apply "$SUPPORT/trusted-firmware-a.diff"
git -C linux              apply "$SUPPORT/linux.diff"
git -C qemu               apply "$SUPPORT/qemu.diff"
git -C build              apply "$SUPPORT/build.diff"
```

Each diff is generated against the root of its component repository, so
`git apply` can be run from the component directory as shown. You can verify
the result with, for example, `git -C qemu status`.

### 3. Build the firmware and host rootfs

```bash
cd "$CCA/build"
make -j2 toolchains
make -j"$(nproc)"
```

`make toolchains` downloads the Linaro AArch64 toolchain into
`$CCA/toolchains/aarch64`; the second command builds TF-A, TF-RMM, U-Boot,
EDK2, Linux, the host rootfs and the QEMU binary.

### 4. Build the RW CCA test interface

The `rw_cca_interface/Makefile` resolves the toolchain and the kernel tree
relative to its own location (`../toolchains` and `../linux`), so copy the
directory to the workspace root before building it:

```bash
cp -r "$SUPPORT/rw_cca_interface" "$CCA/"
cd "$CCA/rw_cca_interface"
make -j"$(nproc)"
```

This produces:

- `example` — statically linked user-space test program;
- `lib_rw_cca.o` — user-space library object;
- `rw_cca_interface.ko` — kernel module (`/dev/rw_cca_char`).

If your kernel was built out of tree (for example by Buildroot), point the
Makefile at the configured kernel tree, i.e. the one containing `.config` and
`Module.symvers`:

```bash
make -j"$(nproc)" LINUX_DIR="$CCA/path/to/configured/linux/tree"
```

Alternatively, build in place from this repository by overriding both
variables (run `make` from inside the directory, because the Makefile uses
`$(PWD)` for the external module build):

```bash
cd "$SUPPORT/rw_cca_interface"
make -j"$(nproc)" \
     LINUX_DIR="$CCA/linux" \
     CROSS_COMPILE="$CCA/toolchains/aarch64/bin/aarch64-linux-gnu-"
```

The module must be built against the same kernel version that runs in the
guest, otherwise `insmod` will fail with an invalid module format error.

### 5. Boot the stack

```bash
# terminal 1: start QEMU
cd "$CCA/build"
make run-only

# terminal 2: attach to the host Linux console
socat - TCP:localhost:54320
```

`build.diff` adds `-monitor stdio`, so the QEMU monitor stays on the terminal
that runs `make run-only` (`quit` exits QEMU). The guest serial consoles are
exported on TCP ports 54320 (host Linux) and 54321 (realm), which is why a
second terminal with `socat` (or `telnet localhost 54320`) is needed.

### 6. Run the test in the host Linux

The default `qemu_v8_cca.mk` exports the workspace root to the guest as a 9p
share with the mount tag `shr0` (check `$CCA/build/qemu_v8_cca.mk` if your
build was customised). In the host Linux console:

```bash
mkdir -p /mnt
mount -t 9p -o trans=virtio shr0 /mnt    # skip if already mounted
cd /mnt/rw_cca_interface

insmod rw_cca_interface.ko
ls -l /dev/rw_cca_char
./example
```

Run these commands as root. The example sets the GPI of its own test page to
Non-secure read-only and then tries to write to it, so a data abort
(`Bus error`) is the expected result — it demonstrates that the RO bit is
enforced by the QEMU GPT walk.

Notes:

- The `error_test_gpi()` call at the start of the example issues the
  `ERROR_TEST_SMC` SMC, which re-marks the whole 256 MB at `0xC0000000` in
  EL3. This can take a while and is why the example appears to hang.
- The GPI change is persistent. After the run the test page remains
  Non-secure read-only, so use a disposable guest/VM.

## GPI encoding

The patches replace the upstream 4-bit security-state encoding with an
explicit RO/RW bit (bit 3) for the Non-secure, Secure and Realm states:

| GPI | Security state | Access |
| --- | -------------- | ------ |
| `0b0000` | — | No access |
| `0b0001` | Non-secure | Read-only |
| `0b0010` | Secure | Read-only |
| `0b0011` | Realm | Read-only |
| `0b1001` | Non-secure | Read/write |
| `0b1010` | Secure | Read/write |
| `0b1011` | Realm | Read/write |
| `0b1100` | Root | Read/write |
| `0b1111` | Any | Read/write |

## Architecture

```txt
       |    REALM     |  NON-SECURE  |
-------+--------------+--------------+
  EL0  | Guest Rootfs |  Host Rootfs |
       |              |  QEMU VMM    |
-------+--------------+--------------+
  EL1  |        EDK2  |              |
       | Linux Guest  |              |
       |              |  EDK2        |
-------+--------------+  Linux Host  |
  EL2  |      TF-RMM  |    (KVM)     |
       |              |              |
-------+--------------+--------------+
 (ROOT)|                             |
  EL3  |            TF-A             |
-------+-----------------------------+
  HW   |            QEMU             |
-------+-----------------------------+
```

`target/arm/cpu.h` (GPC registers in `CPUARMState`):

```cpp
typedef struct CPUArchState {
	...
    /* System control coprocessor (cp15) */
    struct {
	    ...
        /* RME registers */
        uint64_t gpccr_el3;
        uint64_t gptbr_el3;
        uint64_t mfar_el3;
        ...
    } cp15;
	...
} CPUARMState;
```

`target/arm/ptw.c` (Page Table Walking, upstream reference implementation
before the RO/RW patches):

```cpp
static bool granule_protection_check(CPUARMState *env, uint64_t paddress,
                                     ARMSecuritySpace pspace,
                                     ARMMMUFaultInfo *fi)
{
    MemTxAttrs attrs = {
        .secure = true,
        .space = ARMSS_Root,
    };
    ARMCPU *cpu = env_archcpu(env);
    uint64_t gpccr = env->cp15.gpccr_el3;
    unsigned pps, pgs, l0gptsz, level = 0;
    uint64_t tableaddr, pps_mask, align, entry, index;
    AddressSpace *as;
    MemTxResult result;
    int gpi;

    if (!FIELD_EX64(gpccr, GPCCR, GPC)) {
        return true;
    }

    /*
     * GPC Priority 1 (R_GMGRR):
     * R_JWCSM: If the configuration of GPCCR_EL3 is invalid,
     * the access fails as GPT walk fault at level 0.
     */

    /*
     * Configuration of PPS to a value exceeding the implemented
     * physical address size is invalid.
     */
    pps = FIELD_EX64(gpccr, GPCCR, PPS);
    if (pps > FIELD_EX64(cpu->isar.id_aa64mmfr0, ID_AA64MMFR0, PARANGE)) {
        goto fault_walk;
    }
    pps = pamax_map[pps];
    pps_mask = MAKE_64BIT_MASK(0, pps);

    switch (FIELD_EX64(gpccr, GPCCR, SH)) {
    case 0b10: /* outer shareable */
        break;
    case 0b00: /* non-shareable */
    case 0b11: /* inner shareable */
        /* Inner and Outer non-cacheable requires Outer shareable. */
        if (FIELD_EX64(gpccr, GPCCR, ORGN) == 0 &&
            FIELD_EX64(gpccr, GPCCR, IRGN) == 0) {
            goto fault_walk;
        }
        break;
    default:   /* reserved */
        goto fault_walk;
    }

    switch (FIELD_EX64(gpccr, GPCCR, PGS)) {
    case 0b00: /* 4KB */
        pgs = 12;
        break;
    case 0b01: /* 64KB */
        pgs = 16;
        break;
    case 0b10: /* 16KB */
        pgs = 14;
        break;
    default: /* reserved */
        goto fault_walk;
    }

    /* Note this field is read-only and fixed at reset. */
    l0gptsz = 30 + FIELD_EX64(gpccr, GPCCR, L0GPTSZ);

    /*
     * GPC Priority 2: Secure, Realm or Root address exceeds PPS.
     * R_CPDSB: A NonSecure physical address input exceeding PPS
     * does not experience any fault.
     */
    if (paddress & ~pps_mask) {
        if (pspace == ARMSS_NonSecure) {
            return true;
        }
        goto fault_size;
    }

    /* GPC Priority 3: the base address of GPTBR_EL3 exceeds PPS. */
    tableaddr = env->cp15.gptbr_el3 << 12;
    if (tableaddr & ~pps_mask) {
        goto fault_size;
    }

    /*
     * BADDR is aligned per a function of PPS and L0GPTSZ.
     * These bits of GPTBR_EL3 are RES0, but are not a configuration error,
     * unlike the RES0 bits of the GPT entries (R_XNKFZ).
     */
    align = MAX(pps - l0gptsz + 3, 12);
    align = MAKE_64BIT_MASK(0, align);
    tableaddr &= ~align;

    as = arm_addressspace(env_cpu(env), attrs);

    /* Level 0 lookup. */
    index = extract64(paddress, l0gptsz, pps - l0gptsz);
    tableaddr += index * 8;
    entry = address_space_ldq_le(as, tableaddr, attrs, &result);
    if (result != MEMTX_OK) {
        goto fault_eabt;
    }

    switch (extract32(entry, 0, 4)) {
    case 1: /* block descriptor */
        if (entry >> 8) {
            goto fault_walk; /* RES0 bits not 0 */
        }
        gpi = extract32(entry, 4, 4);
        goto found;
    case 3: /* table descriptor */
        tableaddr = entry & ~0xf;
        align = MAX(l0gptsz - pgs - 1, 12);
        align = MAKE_64BIT_MASK(0, align);
        if (tableaddr & (~pps_mask | align)) {
            goto fault_walk; /* RES0 bits not 0 */
        }
        break;
    default: /* invalid */
        goto fault_walk;
    }

    /* Level 1 lookup */
    level = 1;
    index = extract64(paddress, pgs + 4, l0gptsz - pgs - 4);
    tableaddr += index * 8;
    entry = address_space_ldq_le(as, tableaddr, attrs, &result);
    if (result != MEMTX_OK) {
        goto fault_eabt;
    }

    switch (extract32(entry, 0, 4)) {
    case 1: /* contiguous descriptor */
        if (entry >> 10) {
            goto fault_walk; /* RES0 bits not 0 */
        }
        /*
         * Because the softmmu tlb only works on units of TARGET_PAGE_SIZE,
         * and because we cannot invalidate by pa, and thus will always
         * flush entire tlbs, we don't actually care about the range here
         * and can simply extract the GPI as the result.
         */
        if (extract32(entry, 8, 2) == 0) {
            goto fault_walk; /* reserved contig */
        }
        gpi = extract32(entry, 4, 4);
        break;
    default:
        index = extract64(paddress, pgs, 4);
        gpi = extract64(entry, index * 4, 4);
        break;
    }

 found:
    switch (gpi) {
    case 0b0000: /* no access */
        break;
    case 0b1111: /* all access */
        return true;
    case 0b1000:
    case 0b1001:
    case 0b1010:
    case 0b1011:
        if (pspace == (gpi & 3)) {
            return true;
        }
        break;
    default:
        goto fault_walk; /* reserved */
    }

    fi->gpcf = GPCF_Fail;
    goto fault_common;
 fault_eabt:
    fi->gpcf = GPCF_EABT;
    goto fault_common;
 fault_size:
    fi->gpcf = GPCF_AddressSize;
    goto fault_common;
 fault_walk:
    fi->gpcf = GPCF_Walk;
 fault_common:
    fi->level = level;
    fi->paddr = paddress;
    fi->paddr_space = pspace;
    return false;
}
```
