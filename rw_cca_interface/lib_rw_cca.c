#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include "lib_rw_cca.h"

#define DEVICE_PATH "/dev/rw_cca_char"
#define PAGE_SIZE 4096

#define GPT_IOC_MAGIC 'G'
#define GPT_IOC_SET_GPTBREL3 _IOW(GPT_IOC_MAGIC, 1, unsigned long)
#define GPT_IOC_GET_GPTBREL3 _IOR(GPT_IOC_MAGIC, 2, unsigned long)
#define GPT_IOC_SET_GPI _IOW(GPT_IOC_MAGIC, 3, struct gpt_gpi_args)
#define GPT_IOC_GET_GPI _IOWR(GPT_IOC_MAGIC, 4, struct gpt_gpi_args)
#define GPT_IOC_TEST_RW_CCA _IO(GPT_IOC_MAGIC, 5)

#define GPT_GPI_NO_ACCESS 0b0000
#define GPT_GPI_NS_RO 0b0001
#define GPT_GPI_SECURE_RO 0b0010
#define GPT_GPI_REALM_RO 0b0011
#define GPT_GPI_NS 0b1001
#define GPT_GPI_SECURE 0b1010
#define GPT_GPI_REALM 0b1011
#define GPT_GPI_ROOT 0b1100
#define GPT_GPI_ANY 0b1111

#define GPT_GPI_RO 0x0
#define GPT_GPI_RW 0x1

struct gpt_gpi_args
{
    unsigned long phys;
    int pagecount;
    unsigned int gpi;
    unsigned int rw_gpi;
};

// Global device file descriptor
static int g_device_fd = -1;

int error_test_gpi()
{
    int ret;

    ret = ioctl(g_device_fd, GPT_IOC_TEST_RW_CCA, NULL);
}

/**
 * Internal helper function to set GPI for pages
 */
static int set_gpi_internal(unsigned long phys_addr, int num_pages, unsigned int gpi, unsigned int rw_gpi)
{
    struct gpt_gpi_args args;
    int ret;

    if (g_device_fd < 0)
    {
        printf("Error: RW CCA library not initialized\n");
        return RW_CCA_ERROR_INIT;
    }

    if (num_pages <= 0)
    {
        printf("Error: Invalid number of pages: %d\n", num_pages);
        return RW_CCA_ERROR_PARAM;
    }

    if (phys_addr % PAGE_SIZE != 0)
    {
        printf("Warning: Physical address 0x%lx is not page-aligned\n", phys_addr);
    }

    memset(&args, 0, sizeof(args));
    args.phys = phys_addr;
    args.pagecount = num_pages;
    args.gpi = gpi;
    args.rw_gpi = rw_gpi;

    printf("Setting GPI: phys=0x%lx, pages=%d, gpi=0x%x, rw_gpi=0x%x\n",
           phys_addr, num_pages, gpi, rw_gpi);

    ret = ioctl(g_device_fd, GPT_IOC_SET_GPI, &args);
    if (ret < 0)
    {
        switch (errno)
        {
        case EINVAL:
            printf("Error: Invalid arguments for SET_GPI ioctl\n");
            return RW_CCA_ERROR_PARAM;
        case EFAULT:
            printf("Error: Bad address in SET_GPI ioctl\n");
            return RW_CCA_ERROR_PARAM;
        case ENOTTY:
            printf("Error: Inappropriate ioctl for device (SET_GPI not supported)\n");
            return RW_CCA_ERROR_IOCTL;
        default:
            perror("ioctl SET_GPI");
            return RW_CCA_ERROR_IOCTL;
        }
    }

    printf("GPI set successfully (returned %d)\n", ret);
    return RW_CCA_SUCCESS;
}

int rw_cca_init(void)
{
    if (g_device_fd >= 0)
    {
        printf("Warning: RW CCA library already initialized\n");
        return RW_CCA_SUCCESS;
    }

    g_device_fd = open(DEVICE_PATH, O_RDWR);
    if (g_device_fd < 0)
    {
        switch (errno)
        {
        case ENOENT:
            printf("Error: Device file %s does not exist. Is the kernel module loaded?\n", DEVICE_PATH);
            break;
        case EACCES:
            printf("Error: Permission denied accessing %s. Try running as root.\n", DEVICE_PATH);
            break;
        case ENODEV:
            printf("Error: No such device. The kernel module may not be properly loaded.\n");
            break;
        default:
            perror("open device");
            break;
        }
        return RW_CCA_ERROR_DEVICE;
    }

    printf("RW CCA library initialized successfully (fd=%d)\n", g_device_fd);
    return RW_CCA_SUCCESS;
}

void rw_cca_cleanup(void)
{
    if (g_device_fd >= 0)
    {
        close(g_device_fd);
        g_device_fd = -1;
        printf("RW CCA library cleanup completed\n");
    }
}

int set_pages_no_access(unsigned long phys_addr, int num_pages)
{
    return set_gpi_internal(phys_addr, num_pages, GPT_GPI_NO_ACCESS, GPT_GPI_RO);
}

int set_pages_normal(unsigned long phys_addr, int num_pages, int writable)
{
    unsigned int gpi = GPT_GPI_NS;
    unsigned int rw_gpi = writable ? GPT_GPI_RW : GPT_GPI_RO;
    return set_gpi_internal(phys_addr, num_pages, gpi, rw_gpi);
}

int set_pages_secure(unsigned long phys_addr, int num_pages, int writable)
{
    unsigned int gpi = GPT_GPI_SECURE;
    unsigned int rw_gpi = writable ? GPT_GPI_RW : GPT_GPI_RO;
    return set_gpi_internal(phys_addr, num_pages, gpi, rw_gpi);
}

int set_pages_realm(unsigned long phys_addr, int num_pages, int writable)
{
    unsigned int gpi = GPT_GPI_REALM;
    unsigned int rw_gpi = writable ? GPT_GPI_RW : GPT_GPI_RO;
    return set_gpi_internal(phys_addr, num_pages, gpi, rw_gpi);
}

int set_pages_root(unsigned long phys_addr, int num_pages)
{
    return set_gpi_internal(phys_addr, num_pages, GPT_GPI_ROOT, GPT_GPI_RW);
}

int set_pages_any(unsigned long phys_addr, int num_pages)
{
    return set_gpi_internal(phys_addr, num_pages, GPT_GPI_ANY, GPT_GPI_RW);
}

int get_page_gpi(unsigned long phys_addr, unsigned int *gpi)
{
    struct gpt_gpi_args args;
    int ret;

    if (g_device_fd < 0)
    {
        printf("Error: RW CCA library not initialized\n");
        return RW_CCA_ERROR_INIT;
    }

    if (!gpi)
    {
        printf("Error: NULL pointer for gpi output\n");
        return RW_CCA_ERROR_PARAM;
    }

    if (phys_addr % PAGE_SIZE != 0)
    {
        printf("Warning: Physical address 0x%lx is not page-aligned\n", phys_addr);
    }

    memset(&args, 0, sizeof(args));
    args.phys = phys_addr;

    printf("Getting GPI for physical address 0x%lx\n", phys_addr);

    ret = ioctl(g_device_fd, GPT_IOC_GET_GPI, &args);
    if (ret < 0)
    {
        switch (errno)
        {
        case EINVAL:
            printf("Error: Invalid arguments for GET_GPI ioctl\n");
            return RW_CCA_ERROR_PARAM;
        case EFAULT:
            printf("Error: Bad address in GET_GPI ioctl\n");
            return RW_CCA_ERROR_PARAM;
        case ENOTTY:
            printf("Error: Inappropriate ioctl for device (GET_GPI not supported)\n");
            return RW_CCA_ERROR_IOCTL;
        default:
            perror("ioctl GET_GPI");
            return RW_CCA_ERROR_IOCTL;
        }
    }

    *gpi = args.gpi;
    printf("GET_GPI success (returned %d), gpi=0x%x\n", ret, args.gpi);

    return RW_CCA_SUCCESS;
}

unsigned long virt_to_phys(unsigned long virt_addr)
{
    char pagemap_path[256];
    int fd;
    unsigned long page_frame_number = 0;
    unsigned long phys_addr = 0;
    uint64_t page_info;
    unsigned long offset;

    // 输入参数验证
    if (virt_addr == 0)
    {
        printf("Error: Invalid virtual address (NULL pointer)\n");
        return 0;
    }

    // 检查地址是否页对齐（虽然不是必须的，但提供警告）
    if (virt_addr % PAGE_SIZE != 0)
    {
        printf("Warning: Virtual address 0x%lx is not page-aligned\n", virt_addr);
    }

    // 构建 pagemap 文件路径
    int snprintf_ret = snprintf(pagemap_path, sizeof(pagemap_path), "/proc/%ju/pagemap", (uintmax_t)getpid());
    if (snprintf_ret >= (int)sizeof(pagemap_path))
    {
        printf("Error: pagemap path too long\n");
        return 0;
    }

    fd = open(pagemap_path, O_RDONLY);
    if (fd < 0)
    {
        if (errno == EACCES)
        {
            printf("Permission denied. Try running as root to access pagemap.\n");
        }
        else
        {
            perror("open pagemap");
        }
        return 0;
    }

    // 计算虚拟地址在 pagemap 中的偏移
    // 每个虚拟页面在 pagemap 中占用 8 字节
    offset = (virt_addr / PAGE_SIZE) * sizeof(uint64_t);

    // 检查偏移量是否合理（避免整数溢出）
    if (offset < (virt_addr / PAGE_SIZE) * sizeof(uint64_t))
    {
        printf("Error: Integer overflow in offset calculation\n");
        close(fd);
        return 0;
    }

    // 定位到对应位置
    off_t seek_result = lseek(fd, (off_t)offset, SEEK_SET);
    if (seek_result == -1)
    {
        perror("lseek pagemap");
        close(fd);
        return 0;
    }
    if (seek_result != (off_t)offset)
    {
        printf("Error: lseek returned unexpected position: expected %lu, got %ld\n", offset, seek_result);
        close(fd);
        return 0;
    }

    // 读取页面信息
    ssize_t bytes_read = read(fd, &page_info, sizeof(page_info));
    if (bytes_read != sizeof(page_info))
    {
        if (bytes_read == -1)
        {
            perror("read pagemap");
        }
        else
        {
            printf("Error: Partial read from pagemap: expected %zu bytes, got %zd bytes\n",
                   sizeof(page_info), bytes_read);
        }
        close(fd);
        return 0;
    }

    close(fd);

    // 检查页面是否存在 (bit 63)
    if (!(page_info & (1ULL << 63)))
    {
        printf("Error: Page not present in memory for virtual address 0x%lx\n", virt_addr);
        return 0;
    }

    // 检查页面是否被交换出去 (bit 62)
    if (page_info & (1ULL << 62))
    {
        printf("Warning: Page is swapped out for virtual address 0x%lx\n", virt_addr);
    }

    // 提取页面帧号 (bits 0-54)
    page_frame_number = page_info & ((1ULL << 55) - 1);

    // 验证页面帧号是否有效
    if (page_frame_number == 0)
    {
        printf("Error: Invalid page frame number (0) for virtual address 0x%lx\n", virt_addr);
        return 0;
    }

    // 计算物理地址：页面帧号 * PAGE_SIZE + 页内偏移
    phys_addr = (page_frame_number * PAGE_SIZE) + (virt_addr % PAGE_SIZE);

    // 检查物理地址计算是否有整数溢出
    if (phys_addr < page_frame_number * PAGE_SIZE)
    {
        printf("Error: Integer overflow in physical address calculation\n");
        return 0;
    }

    printf("Debug: Virtual 0x%lx -> PFN 0x%lx -> Physical 0x%lx\n",
           virt_addr, page_frame_number, phys_addr);

    return phys_addr;
}

/**
 * Allocate page-aligned memory
 */
void *alloc_page_aligned_memory(size_t size)
{
    void *ptr = NULL;
    int ret;

    // 确保分配至少一个页面大小
    if (size == 0)
    {
        printf("Error: Cannot allocate zero bytes\n");
        return NULL;
    }

    // 将大小向上对齐到页面边界
    size_t aligned_size = (size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    ret = posix_memalign(&ptr, PAGE_SIZE, aligned_size);
    if (ret != 0)
    {
        printf("Error: Failed to allocate page-aligned memory: %s\n", strerror(ret));
        return NULL;
    }

    // 验证地址确实是页对齐的
    if (((unsigned long)ptr % PAGE_SIZE) != 0)
    {
        printf("Error: posix_memalign failed to provide page-aligned address\n");
        free(ptr);
        return NULL;
    }

    printf("Debug: Allocated %zu bytes of page-aligned memory at 0x%lx\n",
           aligned_size, (unsigned long)ptr);

    return ptr;
}

/**
 * Free page-aligned memory allocated by alloc_page_aligned_memory
 */
void free_page_aligned_memory(void *ptr)
{
    if (ptr == NULL)
    {
        printf("Warning: Attempting to free NULL pointer\n");
        return;
    }

    printf("Debug: Freeing page-aligned memory at 0x%lx\n", (unsigned long)ptr);
    free(ptr);
}
