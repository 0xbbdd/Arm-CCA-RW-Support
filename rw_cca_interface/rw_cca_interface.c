#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/ioctl.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/types.h>
#include <asm/gpt_smc.h>
#include <asm/gpt_cmds.h>

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("test lkm");

#define DEVICE_NAME "rw_cca_char"
#define CLASS_NAME "rw_cca"

#define GPT_IOC_MAGIC 'G'
#define GPT_IOC_SET_GPTBREL3 _IOW(GPT_IOC_MAGIC, 1, phys_addr_t)
#define GPT_IOC_GET_GPTBREL3 _IOR(GPT_IOC_MAGIC, 2, phys_addr_t)
#define GPT_IOC_SET_GPI _IOW(GPT_IOC_MAGIC, 3, struct gpt_gpi_args)
#define GPT_IOC_GET_GPI _IOWR(GPT_IOC_MAGIC, 4, struct gpt_gpi_args)
#define GPT_IOC_TEST_RW_CCA _IO(GPT_IOC_MAGIC, 5)

struct gpt_gpi_args
{
    phys_addr_t phys;
    int pagecount;
    unsigned int gpi;
    unsigned int rw_gpi;
};

static int major;
static struct cdev gpt_cdev;
static struct class *gpt_class;

static long rw_cca_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    phys_addr_t phys;
    struct gpt_gpi_args args;
    long ret = 0;
    void *virt;
    unsigned long value;

    switch (cmd)
    {
    case GPT_IOC_SET_GPTBREL3:
        if (copy_from_user(&phys, (void __user *)arg, sizeof(phys_addr_t)))
            return -EFAULT;
        gpt_set_gptbrel3(phys);
        break;
    case GPT_IOC_GET_GPTBREL3:
        phys = gpt_get_gptbrel3();
        if (copy_to_user((void __user *)arg, &phys, sizeof(phys_addr_t)))
            return -EFAULT;
        break;
    case GPT_IOC_SET_GPI:
        if (copy_from_user(&args, (void __user *)arg, sizeof(args)))
            return -EFAULT;
        gpt_set_gpi(args.phys, args.pagecount, args.gpi, args.rw_gpi);
        break;
    case GPT_IOC_GET_GPI:
        if (copy_from_user(&args, (void __user *)arg, sizeof(args)))
            return -EFAULT;
        args.gpi = gpt_get_gpi(args.phys);
        if (copy_to_user((void __user *)arg, &args, sizeof(args)))
            return -EFAULT;
        break;
    case GPT_IOC_TEST_RW_CCA:
        // virt = (void *)__get_free_pages(GFP_KERNEL, 0);
        // *(unsigned long *)virt = 0x12345678;
        // phys = virt_to_phys(virt);
        // pr_info("%s: phys=0x%08lx\n", THIS_MODULE->name, (unsigned long)phys);
        // value = *(unsigned long *)virt;
        // pr_info("%s: value=0x%08lx\n", THIS_MODULE->name, value);

        // // ret = gpt_set_gpi(phys, 1, GPT_GPI_REALM, GPT_GPI_RO);
        // // pr_info("%s: res=%d", THIS_MODULE->name, ret);

        // // // value = gpt_read_any_phy_addr(phys);
        // // value = *(unsigned long *)virt;
        // // pr_info("%s: value=0x%08lx\n", THIS_MODULE->name, value);

        // ret = gpt_set_gpi(phys, 1, GPT_GPI_NS, GPT_GPI_RO);
        // pr_info("%s: res=%ld", THIS_MODULE->name, ret);

        // pr_info("%s: try to write\n", THIS_MODULE->name);
        // *(unsigned long *)virt = 0x87654321;
        // pr_info("%s: failed to set read-only bit\n", THIS_MODULE->name);
        pr_info("%s: testing error handling of GPI SMC calls\n", THIS_MODULE->name);
        ret = k_error_test_gpi();
        pr_info("%s: k_error_test_gpi returned: %ld\n", THIS_MODULE->name, ret);
        break;
    default:
        ret = -ENOTTY;
        break;
    }
    return ret;
}

static int rw_cca_open(struct inode *inode, struct file *file)
{
    return 0;
}

static int rw_cca_release(struct inode *inode, struct file *file)
{
    return 0;
}

static const struct file_operations rw_cca_fops = {
    .owner = THIS_MODULE,
    .unlocked_ioctl = rw_cca_ioctl,
    .open = rw_cca_open,
    .release = rw_cca_release,
};

static int lkm_init(void)
{
    dev_t dev;
    int ret;

    pr_info("%s: module loaded\n", THIS_MODULE->name);

    ret = alloc_chrdev_region(&dev, 0, 1, DEVICE_NAME);
    if (ret < 0)
        return ret;
    major = MAJOR(dev);

    cdev_init(&gpt_cdev, &rw_cca_fops);
    gpt_cdev.owner = THIS_MODULE;
    ret = cdev_add(&gpt_cdev, dev, 1);
    if (ret)
        goto unregister;

    gpt_class = class_create(CLASS_NAME);
    if (IS_ERR(gpt_class))
    {
        ret = PTR_ERR(gpt_class);
        goto del_cdev;
    }
    device_create(gpt_class, NULL, dev, NULL, DEVICE_NAME);
    pr_info("gpt_char: device created\n");
    return 0;

del_cdev:
    cdev_del(&gpt_cdev);
unregister:
    unregister_chrdev_region(dev, 1);
    return ret;
}

static void lkm_exit(void)
{
    pr_info("%s: module removed\n", THIS_MODULE->name);
}

module_init(lkm_init);
module_exit(lkm_exit);