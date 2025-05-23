#ifndef _PAGING_H
#define _PAGING_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifndef KERNEL_VIRTUAL_ADDRESS_BASE // Definisi ada di sini
#define KERNEL_VIRTUAL_ADDRESS_BASE 0xC0000000
#endif

// Note: MB often referring to MiB in context of memory management
#define SYSTEM_MEMORY_MB     128

#define PAGE_ENTRY_COUNT     1024
// Page Frame (PF) Size: (1 << 22) B = 4*1024*1024 B = 4 MiB
#define PAGE_FRAME_SIZE      (1 << (2 + 10 + 10))
// Maximum usable page frame. Default count: 128 / 4 = 32 page frame
#define PAGE_FRAME_MAX_COUNT ((SYSTEM_MEMORY_MB << 20) / PAGE_FRAME_SIZE)

#define PAGE_DIR_TABLE_MAX_COUNT 32

// Operating system page directory, using page size PAGE_FRAME_SIZE (4 MiB)
extern struct PageDirectory _paging_kernel_page_directory;




/**
 * Page Directory Entry Flag, only first 8 bit
 * 
 * @param present_bit           Indicate whether this entry is exist or not
 * @param write_bit             Indicate whether this entry is writable or not
 * @param user_supervisor_bit   Indicate whether this entry is accessible by user or not
 * @param write_through_bit     Indicate whether this entry is write-through or not
 * @param cache_disabled_bit    Indicate whether this entry is cache disabled or not
 * @param accessed_bit          Indicate whether this entry is accessed or not
 * @param dirty_bit             Indicate whether this entry is dirty or not
 * @param use_pagesize_4_mb     Indicate whether this entry is page size or not
 */
struct PageDirectoryEntryFlag {
    uint8_t present_bit        : 1;
    uint8_t write_bit     : 1;
    uint8_t user_supervisor_bit: 1;
    uint8_t write_through_bit  : 1;
    uint8_t cache_disabled_bit : 1;
    uint8_t accessed_bit       : 1;
    uint8_t dirty_bit          : 1;
    uint8_t use_pagesize_4_mb  : 1;
} __attribute__((packed));

/**
 * Page Directory Entry, for page size 4 MB.
 * Check Intel Manual 3a - Ch 4 Paging - Figure 4-4 PDE: 4MB page
 *
 * @param flag            Contain 8-bit page directory entry flag
 * @param global_page     Is this page translation global & cannot be flushed?
 * @param ignored         Ignored bit (3-bit)
 * @param pat             Page Attribute Table (PAT) bit (1-bit)
 * @param higher_address  8-bit page frame higher address, note directly correspond with 4 MiB memory (= 0x40 0000 = 1
 * @param reserved_2      Reserved bit (1-bit)
 * @param lower_address   10-bit page frame lower address, note directly correspond with 4 MiB memory (= 0x40 0000 = 1
 * Note:
 * - "Bits 39:32 of address" (higher_address) is 8-bit
 * - "Bits 31:22 of address" is called lower_address in kit
 */
struct PageDirectoryEntry {
    struct PageDirectoryEntryFlag flag;
    uint16_t global_page    : 1;
    uint16_t ignored        : 3;
    uint16_t pat            : 1;
    uint16_t higher_address : 8;
    uint16_t reserved_2     : 1;
    uint16_t lower_address  : 10;
} __attribute__((packed));

/**
 * Page Directory, contain array of PageDirectoryEntry.
 * Note: This data structure is volatile (can be modified from outside this code, check "C volatile keyword"). 
 * MMU operation, TLB hit & miss also affecting this data structure (dirty, accessed bit, etc).
 * 
 * Warning: Address must be aligned in 4 KB (listed on Intel Manual), use __attribute__((aligned(0x1000))), 
 *   unaligned definition of PageDirectory will cause triple fault
 * 
 * @param table Fixed-width array of PageDirectoryEntry with size PAGE_ENTRY_COUNT
 */
struct PageDirectory {
    struct PageDirectoryEntry table[PAGE_ENTRY_COUNT];
} __attribute__((packed)) __attribute__((aligned(0x1000)));

/**
 * Containing page manager states.
 * 
 * @param page_frame_map Keeping track empty space. True when the page frame is currently used
 * @param free_page_frame_count Count of free page frame
 */
struct PageManagerState {
    bool     page_frame_map[PAGE_FRAME_MAX_COUNT];
    uint32_t free_page_frame_count;
} __attribute__((packed));

/**
 * Initialize paging system.
 * This function should set up the kernel's page directory and enable paging.
 */
void initialize_paging(void);

/**
 * Edit page directory with respective parameter
 * 
 * @param page_dir      Page directory to update
 * @param physical_addr Physical address to map
 * @param virtual_addr  Virtual address to map
 * @param flag          Page entry flags
 */
void update_page_directory_entry(
    struct PageDirectory *page_dir,
    void *physical_addr, 
    void *virtual_addr, 
    struct PageDirectoryEntryFlag flag
);

/**
 * Invalidate page that contain virtual address in parameter
 * 
 * @param virtual_addr Virtual address to flush
 */
void flush_single_tlb(void *virtual_addr);

/* --- Memory Management --- */
/**
 * Check whether a certain amount of physical memory is available
 * 
 * @param amount Requested amount of physical memory in bytes
 * @return       Return true when there's enough free memory available
 */
bool paging_allocate_check(uint32_t amount);

/**
 * Allocate single user page frame in page directory
 * 
 * @param page_dir     Page directory to update
 * @param virtual_addr Virtual address to be allocated
 * @return             Physical address of allocated frame
 */
bool paging_allocate_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr);

/**
 * Deallocate single user page frame in page directory
 * 
 * @param page_dir      Page directory to update
 * @param virtual_addr  Virtual address to be allocated
 * @return              Will return true if success, false otherwise
 */
bool paging_free_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr);

/**
 * Create new page directory prefilled with kernel higher half mapping.
 * Also maps the first 4MB of physical memory to the first 4MB of virtual memory (identity map for early user code).
 * * @return Pointer to the newly created page directory (virtual address). Returns NULL if allocation failed.
 */
struct PageDirectory* paging_create_new_page_directory(void);

/**
 * Free page directory and release all associated page frames (excluding kernel mappings).
 * * @param page_dir Pointer to page directory (virtual address) to be freed.
 */
void paging_free_page_directory(struct PageDirectory *page_dir);

/**
 * Get currently active page directory (physical address from CR3).
 * This function would typically return the physical address, or you might have a companion
 * function to convert this physical address to a kernel virtual address if needed.
 * * @return Physical address of the current page directory.
 */
void* paging_get_current_page_directory_physical_addr(void);

/**
 * Change active page directory (loads physical address into CR3).
 * * @param page_dir_physical_addr Physical address of the page directory to switch into.
 */
void paging_load_page_directory(struct PageDirectory *page_dir_virtual_addr);

#endif