#ifndef LIB_RW_CCA_H
#define LIB_RW_CCA_H

#include <stddef.h>

/**
 * RW CCA Library - ARM CCA (Confidential Compute Architecture)
 * GPI (Granule Protection Information) Management APIs
 */

// Return codes
#define RW_CCA_SUCCESS 0
#define RW_CCA_ERROR_DEVICE -1
#define RW_CCA_ERROR_IOCTL -2
#define RW_CCA_ERROR_PARAM -3
#define RW_CCA_ERROR_INIT -4

int error_test_gpi(void);

/**
 * Initialize the RW CCA library
 * Must be called before using any other APIs
 * @return RW_CCA_SUCCESS on success, error code on failure
 */
int rw_cca_init(void);

/**
 * Cleanup the RW CCA library
 * Should be called when done using the library
 */
void rw_cca_cleanup(void);

/**
 * Set pages to no access (GPT_GPI_NO_ACCESS)
 * @param phys_addr Physical address of the first page
 * @param num_pages Number of pages to set
 * @return RW_CCA_SUCCESS on success, error code on failure
 */
int set_pages_no_access(unsigned long phys_addr, int num_pages);

/**
 * Set pages to normal world access
 * @param phys_addr Physical address of the first page
 * @param num_pages Number of pages to set
 * @param writable 1 for read-write, 0 for read-only
 * @return RW_CCA_SUCCESS on success, error code on failure
 */
int set_pages_normal(unsigned long phys_addr, int num_pages, int writable);

/**
 * Set pages to secure world access
 * @param phys_addr Physical address of the first page
 * @param num_pages Number of pages to set
 * @param writable 1 for read-write, 0 for read-only
 * @return RW_CCA_SUCCESS on success, error code on failure
 */
int set_pages_secure(unsigned long phys_addr, int num_pages, int writable);

/**
 * Set pages to realm world access
 * @param phys_addr Physical address of the first page
 * @param num_pages Number of pages to set
 * @param writable 1 for read-write, 0 for read-only
 * @return RW_CCA_SUCCESS on success, error code on failure
 */
int set_pages_realm(unsigned long phys_addr, int num_pages, int writable);

/**
 * Set pages to root world access (read-write only)
 * @param phys_addr Physical address of the first page
 * @param num_pages Number of pages to set
 * @return RW_CCA_SUCCESS on success, error code on failure
 */
int set_pages_root(unsigned long phys_addr, int num_pages);

/**
 * Set pages to any world access (read-write only)
 * @param phys_addr Physical address of the first page
 * @param num_pages Number of pages to set
 * @return RW_CCA_SUCCESS on success, error code on failure
 */
int set_pages_any(unsigned long phys_addr, int num_pages);

/**
 * Get GPI information for a physical address
 * @param phys_addr Physical address to query
 * @param gpi Pointer to store the GPI value
 * @return RW_CCA_SUCCESS on success, error code on failure
 */
int get_page_gpi(unsigned long phys_addr, unsigned int *gpi);

/**
 * Convert virtual address to physical address
 * @param virt_addr Virtual address
 * @return Physical address on success, 0 on failure
 */
unsigned long virt_to_phys(unsigned long virt_addr);

/**
 * Allocate page-aligned memory
 * @param size Size of memory to allocate (in bytes)
 * @return Pointer to allocated memory on success, NULL on failure
 */
void *alloc_page_aligned_memory(size_t size);

/**
 * Free page-aligned memory allocated by alloc_page_aligned_memory
 * @param ptr Pointer to memory to free
 */
void free_page_aligned_memory(void *ptr);

#endif /* LIB_RW_CCA_H */
