#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/memory/paging.h"

__attribute__((aligned(0x1000))) struct PageDirectory _paging_kernel_page_directory = {
    .table = {
        [0] = {
            .flag.present_bit       = 1,
            .flag.write_bit         = 1,
            .flag.use_pagesize_4_mb = 1,
            // .flag.user_supervisor_bit = 1,
            .lower_address          = 0,
        },
        [0x300] = {
            .flag.present_bit       = 1,
            .flag.write_bit         = 1,
            .flag.use_pagesize_4_mb = 1,
            .lower_address          = 0,
        },
    }
};
 
static struct PageManagerState page_manager_state = {
    .page_frame_map = {
        [0]                            = true,
        [1 ... PAGE_FRAME_MAX_COUNT-1] = false
    },
    .free_page_frame_count = PAGE_FRAME_MAX_COUNT - 1
};

void update_page_directory_entry(
    struct PageDirectory *page_dir,
    void *physical_addr, 
    void *virtual_addr, 
    struct PageDirectoryEntryFlag flag
) {
    uint32_t page_index = ((uint32_t) virtual_addr >> 22) & 0x3FF;
    page_dir->table[page_index].flag = flag;
    page_dir->table[page_index].lower_address = ((uint32_t) physical_addr >> 22) & 0x3FF;
    flush_single_tlb(virtual_addr);
}

void flush_single_tlb(void *virtual_addr) {
    asm volatile("invlpg (%0)" : /* <Empty> */ : "b"(virtual_addr): "memory");
}



/* --- Memory Management --- */
bool paging_allocate_check(uint32_t amount) {
    if (page_manager_state.free_page_frame_count >= amount) {
        return true;
    }   
    return false;
}


bool paging_allocate_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    /**
     * TODO: Find free physical frame and map virtual frame into it
     * - Find free physical frame in page_manager_state.page_frame_map[] using any strategies
     * - Mark page_manager_state.page_frame_map[]
     * - Update page directory with user flags:
     *     > present bit    true
     *     > write bit      true
     *     > user bit       true
     *     > pagesize 4 mb  true
     */ 

    // first-fit algorithm
    if (page_manager_state.free_page_frame_count > 0) {
        for (int i = 0; i < PAGE_FRAME_MAX_COUNT; i++) {
            if (page_manager_state.page_frame_map[i] == false) {
                page_manager_state.page_frame_map[i] = true;
                page_manager_state.free_page_frame_count--;
                void *physical_addr = (void *) (i * PAGE_FRAME_SIZE);
                struct PageDirectoryEntryFlag flag = {
                    .present_bit  = 1,
                    .write_bit = 1,
                    .user_supervisor_bit = 1,
                    .use_pagesize_4_mb = 1
                };
                update_page_directory_entry(page_dir, physical_addr, virtual_addr, flag);
                break;
            }
        }
        return true;
    }
    return false;
}

bool paging_free_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    /* 
     * TODO: Deallocate a physical frame from respective virtual address
     * - Use the page_dir.table values to check mapped physical frame
     * - Remove the entry by setting it into 0
     */
    uint32_t page_index = ((uint32_t) virtual_addr >> 22) & 0x3FF;
    struct PageDirectoryEntry *entry = &page_dir->table[page_index];
    if (entry->flag.present_bit) {
        uint32_t frame_index = ((uint32_t)entry->higher_address) << 10 | entry->lower_address;

        if (frame_index < PAGE_FRAME_MAX_COUNT) {
            page_manager_state.page_frame_map[frame_index] = false;
            page_manager_state.free_page_frame_count++;

            entry->flag.present_bit = 0;
            entry->flag.user_supervisor_bit = 0;
            entry->flag.write_bit = 0;
            entry->higher_address = 0;
            entry->lower_address = 0;
            flush_single_tlb(virtual_addr);

            return true;
        }
    }
    return false;
}


// helper function

// __attribute__((aligned(0x1000))) static struct PageDirectory page_directory_list[PAGE_DIR_TABLE_MAX_COUNT] = {0};

// static struct {
//     bool page_directory_used[PAGE_DIR_TABLE_MAX_COUNT];
// } page_directory_manager = {
//     .page_directory_used = {false},
// };

// struct PageDirectoryManager {
//     bool page_directory_used[PAGE_DIR_TABLE_MAX_COUNT];
// };

// static struct PageDirectoryManager _pagedir_manager = {0};

// struct PageDirectory* paging_create_new_page_directory(void) {
//     int i = -1;
//     do {
//         i++;
//     } while (
//         i != PAGE_DIR_TABLE_MAX_COUNT &&
//         _pagedir_manager.page_directory_used[i] == true
//     );
//     if (i == PAGE_DIR_TABLE_MAX_COUNT) return NULL;

//     _pagedir_manager.page_directory_used[i] = 1; 

//     page_directory_list[i].table[0x300].flag.present_bit = 1;
//     page_directory_list[i].table[0x300].flag.write_bit = 1;
//     page_directory_list[i].table[0x300].flag.use_pagesize_4_mb = 1;
//     page_directory_list[i].table[0x300].lower_address = 0;

//     return &page_directory_list[i];
// }

// bool paging_free_page_directory(struct PageDirectory *page_dir_virtual) {
//     int i = 0;
//     while (i < PAGE_ENTRY_COUNT) {
//         page_dir_virtual->table[i].flag.present_bit = 0;
//         page_dir_virtual->table[i].flag.use_pagesize_4_mb = 0;
//         i++;
//     }

//     i = -1;
//     do {
//         i++;
//     } while (
//         i != PAGE_DIR_TABLE_MAX_COUNT &&
//         &page_directory_list[i] != page_dir_virtual
//     );
//     if (i == PAGE_DIR_TABLE_MAX_COUNT) return false;

//     _pagedir_manager.page_directory_used[i] = 0;

//     return true;
// }

// struct PageDirectory* paging_get_current_page_directory_addr(void) {
//     uint32_t current_page_directory_phy_addr;
//     __asm__ volatile("mov %%cr3, %0" : "=r"(current_page_directory_phy_addr):);
//     uint32_t virtual_addr_page_dir = current_page_directory_phy_addr + KERNEL_VIRTUAL_ADDRESS_BASE;
//     return (struct PageDirectory*) virtual_addr_page_dir;
// }

// void paging_load_page_directory(struct PageDirectory *page_dir_virtual_addr) {
//     uint32_t physical_addr_page_dir = (uint32_t) page_dir_virtual_addr;
//     if ((uint32_t) page_dir_virtual_addr > KERNEL_VIRTUAL_ADDRESS_BASE)
//         physical_addr_page_dir -= KERNEL_VIRTUAL_ADDRESS_BASE;
//     __asm__  volatile("mov %0, %%cr3" : /* <Empty> */ : "r"(physical_addr_page_dir): "memory");
// }

// void initialize_paging(void) {
//     void* kernel_page_dir_physical_addr = (void*)&_paging_kernel_page_directory;
//     asm volatile("mov %0, %%cr3" : : "r"(kernel_page_dir_physical_addr)); // untuk memberitahu CPU page directory yang digunakan
//     // untuk mengaktifkan fitur halaman 4 MB
//     uint32_t cr4;
//     asm volatile("mov %%cr4, %0" : "=r"(cr4));
//     cr4 |= 0x00000010;
//     asm volatile("mov %0, %%cr4" : : "r"(cr4));
//     // untuk mengaktifkan paging
//     uint32_t cr0;
//     asm volatile("mov %%cr0, %0" : "=r"(cr0));
//     cr0 |= 0x80000001;
//     asm volatile("mov %0, %%cr0" : : "r"(cr0));
// }