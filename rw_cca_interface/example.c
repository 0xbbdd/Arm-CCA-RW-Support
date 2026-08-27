#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lib_rw_cca.h"

#define PAGE_SIZE 4096

int main()
{
    int ret;
    unsigned long virt_addr, phys_addr;
    unsigned int gpi;

    printf("=== RW CCA Library Test Program ===\n");

    // Initialize the RW CCA library
    ret = rw_cca_init();
    if (ret != RW_CCA_SUCCESS)
    {
        printf("Failed to initialize RW CCA library: %d\n", ret);
        return 1;
    }

    // 分配页对齐的测试内存
    virt_addr = (unsigned long)alloc_page_aligned_memory(PAGE_SIZE);
    if (!virt_addr)
    {
        printf("Error: Failed to allocate page-aligned memory\n");
        rw_cca_cleanup();
        return 1;
    }

    printf("Allocated page-aligned test buffer at virtual address: 0x%lx\n", virt_addr);

    // 向缓冲区写入数据以确保页面被分配
    const char *test_data = "Test data for RW CCA library";
    strncpy((char *)virt_addr, test_data, strlen(test_data) + 1);

    // 获取物理地址
    printf("\n=== Virtual to Physical Address Conversion ===\n");
    phys_addr = virt_to_phys(virt_addr);
    if (phys_addr == 0)
    {
        printf("Failed to get physical address, using example address for testing\n");
    }
    else
    {
        printf("SUCCESS: Virtual 0x%lx -> Physical 0x%lx\n", virt_addr, phys_addr);
    }

    // 测试各种 GPI 设置
    printf("\n=== Testing GPI APIs ===\n");

    error_test_gpi();

    printf("\n--- Set pages to Normal World (RO) ---\n");
    for (int i = 0; i < 64; i += 1)
    {
        ret = get_page_gpi(phys_addr + i * PAGE_SIZE, &gpi);
        if (ret == RW_CCA_SUCCESS)
        {
            printf("Current GPI of page at phys addr 0x%lx: 0x%x\n", phys_addr + i * PAGE_SIZE, gpi);
        }
    }
    ret = set_pages_normal(phys_addr, 1, 0);
    if (ret == RW_CCA_SUCCESS)
    {
        printf("✓ Successfully set page to Normal World RO\n");

        ret = get_page_gpi(phys_addr, &gpi);
        if (ret == RW_CCA_SUCCESS)
        {
            printf("✓ Current GPI: 0x%x\n", gpi);
        }
    }
    else
    {
        printf("✗ Failed to set page to Normal World RO: %d\n", ret);
    }
    for (int i = 0; i < 64; i += 1)
    {
        ret = get_page_gpi(phys_addr + i * PAGE_SIZE, &gpi);
        if (ret == RW_CCA_SUCCESS)
        {
            printf("Current GPI of page at phys addr 0x%lx: 0x%x\n", phys_addr + i * PAGE_SIZE, gpi);
        }
    }

    // 测试访问内存内容（如果可能）
    printf("\n=== Memory Write Test ===\n");
    printf("Attempting to write to buffer at virtual address 0x%lx\n", virt_addr);
    *(char *)virt_addr = 'A'; // 写入一个字符 ==> `Bus error`
    printf("Wrote 'A' to buffer at virtual address 0x%lx\n", virt_addr);
    printf("Buffer content: %s\n", (char *)virt_addr);

    // 清理资源
    printf("\n=== Cleanup ===\n");
    if (virt_addr)
    {
        free_page_aligned_memory((void *)virt_addr);
        printf("✓ Freed allocated memory\n");
    }

    rw_cca_cleanup();
    printf("✓ RW CCA library cleanup completed\n");

    printf("\n=== Test Program Completed Successfully ===\n");
    return 0;
}
