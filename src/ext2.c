#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
// #include <string.h>
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"

static struct EXT2Superblock superblock;
static struct EXT2BlockGroupDescriptorTable bgd_table;
static struct BlockBuffer block_buffer;

const uint8_t fs_signature[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};





/* ====================== UTILITY FUNCTIONS ====================== */





static uint32_t allocate_block(uint32_t preferred_bgd) {
    for (uint32_t bgd_index = preferred_bgd; bgd_index < GROUPS_COUNT; bgd_index++) {
        if (bgd_table.table[bgd_index].bg_free_blocks_count == 0) {
            continue;
        }
        
        uint8_t block_bitmap[BLOCK_SIZE];
        read_blocks(block_bitmap, bgd_table.table[bgd_index].bg_block_bitmap, 1);
        
        for (uint32_t i = 0; i < BLOCKS_PER_GROUP; i++) {
            if (!(block_bitmap[i/8] & (1 << (i%8)))) {
                block_bitmap[i/8] |= (1 << (i%8));
                write_blocks(block_bitmap, bgd_table.table[bgd_index].bg_block_bitmap, 1);
                
                bgd_table.table[bgd_index].bg_free_blocks_count--;
                superblock.s_free_blocks_count--;
                write_blocks(&bgd_table, 2, 1);
                write_blocks(&superblock, 1, 1);
                
                return bgd_index * BLOCKS_PER_GROUP + i;
            }
        }
    }
    return 0;
}

static int read_inode(struct EXT2Inode *inode, uint32_t inode_num) {
    uint32_t bgd_index = inode_to_bgd(inode_num);
    uint32_t local_index = inode_to_local(inode_num);
    uint32_t inode_table_block = bgd_table.table[bgd_index].bg_inode_table;
    
    uint32_t block_offset = (local_index * sizeof(struct EXT2Inode)) / BLOCK_SIZE;
    uint32_t byte_offset = (local_index * sizeof(struct EXT2Inode)) % BLOCK_SIZE;
    
    uint8_t block_buffer[BLOCK_SIZE];
    read_blocks(block_buffer, inode_table_block + block_offset, 1);
    
    memcpy(inode, block_buffer + byte_offset, sizeof(struct EXT2Inode));
    return 0;
}





/**
 *  REGULAR function
 */





char *get_entry_name(void *entry) {
    return entry + sizeof(struct EXT2DirectoryEntry);
}

struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset) {
    uint8_t *buffer = (uint8_t *)ptr;
    return (struct EXT2DirectoryEntry *)(buffer + offset);
}

struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry) {
    return (struct EXT2DirectoryEntry *)((uint8_t *)entry + entry->rec_len);
}

uint16_t get_entry_record_len(uint8_t name_len) {
    uint16_t size = sizeof(struct EXT2DirectoryEntry) + name_len;
    size = (size + 3) & ~0x03; // align to 4-byte boundary
    return size;
}

uint32_t get_dir_first_child_offset(void *ptr) {
    struct EXT2DirectoryEntry *first = get_directory_entry(ptr, 0);
    struct EXT2DirectoryEntry *second = get_next_directory_entry(first);
    return second->rec_len + first->rec_len;
}





/* =================== MAIN FUNCTION OF EXT32 FILESYSTEM ============================*/






uint32_t inode_to_bgd(uint32_t inode) {
    return (inode - 1u) / INODES_PER_GROUP;
}

uint32_t inode_to_local(uint32_t inode) {
    return (inode - 1u) % INODES_PER_GROUP;
}

void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    uint8_t buffer[BLOCK_SIZE] = {0};
    struct EXT2DirectoryEntry *entry;
    
    // first entry: "." (self)
    entry = (struct EXT2DirectoryEntry *)buffer;
    entry->inode = inode;
    entry->name_len = 1;
    entry->file_type = EXT2_FT_DIR;
    entry->rec_len = get_entry_record_len(entry->name_len);
    strncpy(get_entry_name(entry), ".", entry->name_len);
    
    // second entry: ".." (parent)
    entry = get_next_directory_entry(entry);
    entry->inode = parent_inode;
    entry->name_len = 2;
    entry->file_type = EXT2_FT_DIR;
    entry->rec_len = BLOCK_SIZE - ((uint8_t *)entry - buffer);
    strncpy(get_entry_name(entry), "..", entry->name_len);
    
    // write directory contents to disk
    node->i_size = BLOCK_SIZE;
    node->i_mode = EXT2_S_IFDIR;
    node->i_blocks = 1;
    allocate_node_blocks(buffer, node, inode_to_bgd(inode));
    sync_node(node, inode);
}

bool is_empty_storage(void) {
    read_blocks(&block_buffer, BOOT_SECTOR, 1);
    return memcmp(&block_buffer, fs_signature, BLOCK_SIZE);
}

void create_ext2(void) {
    write_blocks(fs_signature, BOOT_SECTOR, 1);

    memset(&superblock, 0, sizeof(struct EXT2Superblock));
    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;

    superblock.s_free_blocks_count = superblock.s_blocks_count;
    superblock.s_free_inodes_count = superblock.s_inodes_count;
    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 1;
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;

    memset(&bgd_table, 0, sizeof(struct EXT2BlockGroupDescriptorTable));

    bgd_table.table[0].bg_block_bitmap = 3;
    bgd_table.table[0].bg_inode_bitmap = 4;
    bgd_table.table[0].bg_inode_table  = 5;

    for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
        if (i > 0) {
             bgd_table.table[i].bg_block_bitmap = bgd_table.table[i-1].bg_inode_table + INODES_TABLE_BLOCK_COUNT;
             bgd_table.table[i].bg_inode_bitmap = bgd_table.table[i].bg_block_bitmap + 1;
             bgd_table.table[i].bg_inode_table  = bgd_table.table[i].bg_inode_bitmap + 1;
        }
        bgd_table.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP;
        bgd_table.table[i].bg_free_inodes_count = INODES_PER_GROUP;
        bgd_table.table[i].bg_used_dirs_count = 0;
    }

    struct BlockBuffer empty_bitmap_buffer;
    memset(empty_bitmap_buffer.buf, 0, BLOCK_SIZE);

    uint32_t total_blocks_used_for_metadata_precise = 0;
    total_blocks_used_for_metadata_precise++; // Superblock (blok 1)
    total_blocks_used_for_metadata_precise++; // BGD Table (blok 2)

    for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
        write_blocks(empty_bitmap_buffer.buf, bgd_table.table[i].bg_block_bitmap, 1);
        total_blocks_used_for_metadata_precise++;
        bgd_table.table[i].bg_free_blocks_count--;

        write_blocks(empty_bitmap_buffer.buf, bgd_table.table[i].bg_inode_bitmap, 1);
        total_blocks_used_for_metadata_precise++;
        bgd_table.table[i].bg_free_blocks_count--;

        for (uint32_t k = 0; k < INODES_TABLE_BLOCK_COUNT; ++k) {
            write_blocks(empty_bitmap_buffer.buf, bgd_table.table[i].bg_inode_table + k, 1);
            total_blocks_used_for_metadata_precise++;
            bgd_table.table[i].bg_free_blocks_count--;
        }
    }
    
    struct BlockBuffer bgd0_block_bitmap_actual;
    read_blocks(bgd0_block_bitmap_actual.buf, bgd_table.table[0].bg_block_bitmap, 1);

    // Tandai Superblock (blok 1 global) jika berada di BGD 0
    // Superblock adalah blok 1 global.
    if ( (1 / BLOCKS_PER_GROUP) == 0 ) { // Cek apakah blok 1 (global) ada di BGD 0
        // uint32_t sb_local_idx = 1 % BLOCKS_PER_GROUP; // Variabel ini dihapus karena tidak digunakan
        uint32_t sb_idx_in_group = 1 % BLOCKS_PER_GROUP;
         if (!(bgd0_block_bitmap_actual.buf[sb_idx_in_group/8] & (1 << (sb_idx_in_group%8)))) {
            // Hanya kurangi jika belum ditandai (seharusnya belum)
            // Counter sudah diurus oleh total_blocks_used_for_metadata_precise
         }
        bgd0_block_bitmap_actual.buf[sb_idx_in_group/8] |= (1 << (sb_idx_in_group%8));
    }
    
    // Tandai BGD Table (blok 2 global) jika berada di BGD 0
    if ( (2 / BLOCKS_PER_GROUP) == 0 ) { // Cek apakah blok 2 (global) ada di BGD 0
        uint32_t bgdt_idx_in_group = 2 % BLOCKS_PER_GROUP;
        if (!(bgd0_block_bitmap_actual.buf[bgdt_idx_in_group/8] & (1 << (bgdt_idx_in_group%8)))) {
            // Hanya kurangi jika belum ditandai
            // Counter sudah diurus oleh total_blocks_used_for_metadata_precise
        }
        bgd0_block_bitmap_actual.buf[bgdt_idx_in_group/8] |= (1 << (bgdt_idx_in_group%8));
    }

    // Tandai block bitmap, inode bitmap, dan inode table milik BGD 0 di block bitmap BGD 0
    uint32_t bb0_num_global = bgd_table.table[0].bg_block_bitmap;
    if ( (bb0_num_global / BLOCKS_PER_GROUP) == 0 ) { // Cek apakah block bitmap BGD0 ada di BGD0
        bgd0_block_bitmap_actual.buf[(bb0_num_global % BLOCKS_PER_GROUP)/8] |= (1 << ((bb0_num_global % BLOCKS_PER_GROUP)%8));
    }
    uint32_t ib0_num_global = bgd_table.table[0].bg_inode_bitmap;
     if ( (ib0_num_global / BLOCKS_PER_GROUP) == 0 ) { // Cek apakah inode bitmap BGD0 ada di BGD0
        bgd0_block_bitmap_actual.buf[(ib0_num_global % BLOCKS_PER_GROUP)/8] |= (1 << ((ib0_num_global % BLOCKS_PER_GROUP)%8));
    }
    for (uint32_t k = 0; k < INODES_TABLE_BLOCK_COUNT; ++k) {
        uint32_t it0_k_num_global = bgd_table.table[0].bg_inode_table + k;
        if ( (it0_k_num_global / BLOCKS_PER_GROUP) == 0 ) { // Cek apakah blok inode table BGD0 ada di BGD0
             bgd0_block_bitmap_actual.buf[(it0_k_num_global % BLOCKS_PER_GROUP)/8] |= (1 << ((it0_k_num_global % BLOCKS_PER_GROUP)%8));
        }
    }
    write_blocks(bgd0_block_bitmap_actual.buf, bgd_table.table[0].bg_block_bitmap, 1); // Tulis kembali block bitmap BGD0 yang sudah diupdate
    
    superblock.s_free_blocks_count = superblock.s_blocks_count - total_blocks_used_for_metadata_precise;
    write_blocks(&superblock, 1, 1);
    write_blocks(&bgd_table, 2, 1);

    struct EXT2Inode root_inode_struct;
    memset(&root_inode_struct, 0, sizeof(struct EXT2Inode));
    init_directory_table(&root_inode_struct, 1, 1);

    uint32_t root_bgd_idx = inode_to_bgd(1);
    if (root_bgd_idx < GROUPS_COUNT) {
        read_blocks(&bgd_table, 2, 1);
        bgd_table.table[root_bgd_idx].bg_used_dirs_count++;
        write_blocks(&bgd_table, 2, 1);
        
        read_blocks(&superblock, 1, 1);
        write_blocks(&superblock, 1, 1);
    }
}

void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2();
    }
    else {
        read_blocks(&superblock, 1, 1);
        read_blocks(&bgd_table, 2, 1);
    }
}

bool is_directory_empty(uint32_t inode) {
    struct EXT2Inode dir_inode;
    if (read_inode(&dir_inode, inode) != 0) {
        return false;
    }
    
    uint8_t buffer[BLOCK_SIZE];
    read_blocks(buffer, dir_inode.i_block[0], 1);
    
    struct EXT2DirectoryEntry *dot = (struct EXT2DirectoryEntry *)buffer;
    struct EXT2DirectoryEntry *dotdot = get_next_directory_entry(dot);
    struct EXT2DirectoryEntry *first_child = get_next_directory_entry(dotdot);
    
    return first_child->inode == 0;
}





/* =============================== CRUD FUNC ======================================== */






int8_t read_directory(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent_inode;
    if (read_inode(&parent_inode, request->parent_inode) != 0) {
        return 3;
    }

    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 1;
    }

    uint8_t dir_buffer[BLOCK_SIZE];
    read_blocks(dir_buffer, parent_inode.i_block[0], 1);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    while ((uint8_t *)entry < dir_buffer + BLOCK_SIZE) {
        if (entry->inode != 0 && 
            entry->name_len == request->name_len &&
            memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
            
            struct EXT2Inode dir_inode;
            read_inode(&dir_inode, entry->inode);
            read_blocks(request->buf, dir_inode.i_block[0], 1);
            return 0;
        }
        entry = get_next_directory_entry(entry);
    }
    
    return 2;
}

int8_t read(struct EXT2DriverRequest request) {
    struct EXT2Inode parent_inode;
    if (read_inode(&parent_inode, request.parent_inode) != 0) {
        return 4;
    }

    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 4;
    }

    uint8_t dir_buffer[BLOCK_SIZE];
    read_blocks(dir_buffer, parent_inode.i_block[0], 1);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    while ((uint8_t *)entry < dir_buffer + BLOCK_SIZE) {
        if (entry->inode != 0 && 
            entry->name_len == request.name_len &&
            memcmp(get_entry_name(entry), request.name, request.name_len) == 0) {
            
            struct EXT2Inode file_inode;
            read_inode(&file_inode, entry->inode);
            
            if (!(file_inode.i_mode & EXT2_S_IFREG)) {
                return 1;
            }
            
            if (file_inode.i_size > request.buffer_size) {
                return 2;
            }
            
            uint32_t blocks_to_read = (file_inode.i_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
            read_blocks(request.buf, file_inode.i_block[0], blocks_to_read);
            return 0;
        }
        entry = get_next_directory_entry(entry);
    }
    
    return 3;
}

int8_t write(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent_inode_struct;
    uint32_t target_inode_num = 0;
    struct EXT2Inode target_inode_struct;
    bool entry_exists = false;
    uint8_t dir_buffer[BLOCK_SIZE];
    struct EXT2DirectoryEntry *entry = NULL;
    struct EXT2DirectoryEntry *prev_entry = NULL;
    struct EXT2DirectoryEntry *iter_entry = NULL;
    struct EXT2DirectoryEntry *new_entry_spot = NULL;
    uint16_t current_offset = 0;

    if (read_inode(&parent_inode_struct, request->parent_inode) != 0) {
        return -2;
    }
    if (!(parent_inode_struct.i_mode & EXT2_S_IFDIR)) {
        return -2;
    }

    if (parent_inode_struct.i_blocks > 0) {
        read_blocks(dir_buffer, parent_inode_struct.i_block[0], 1);
        entry = (struct EXT2DirectoryEntry *)dir_buffer;
        current_offset = 0;
        while (current_offset < BLOCK_SIZE) {
            if (entry->inode == 0 && entry->rec_len == 0) break;
            if (entry->inode != 0 && entry->name_len == request->name_len &&
                memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
                entry_exists = true;
                target_inode_num = entry->inode;
                read_inode(&target_inode_struct, target_inode_num);
                break;
            }
            if (entry->rec_len == 0) break;
             if (current_offset + entry->rec_len > BLOCK_SIZE && entry->rec_len !=0) {
                break;
            }
            current_offset += entry->rec_len;
            if (current_offset >= BLOCK_SIZE) break;
            entry = (struct EXT2DirectoryEntry *)(dir_buffer + current_offset);
        }
    }


    if (entry_exists) {
        if (request->is_directory) {
            if (!(target_inode_struct.i_mode & EXT2_S_IFDIR)) {
                return -1;
            }
            return -1;
        } else {
            if (target_inode_struct.i_mode & EXT2_S_IFDIR) {
                return -1;
            }
            if (request->buffer_size > 0) {
                if (target_inode_struct.i_blocks > 0) {
                    deallocate_blocks(target_inode_struct.i_block, target_inode_struct.i_blocks);
                }
                target_inode_struct.i_size = request->buffer_size;
                target_inode_struct.i_blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
                allocate_node_blocks(request->buf, &target_inode_struct, inode_to_bgd(target_inode_num));
                sync_node(&target_inode_struct, target_inode_num);
                return 0;
            } else {
                if (target_inode_struct.i_blocks > 0) {
                    deallocate_blocks(target_inode_struct.i_block, target_inode_struct.i_blocks);
                }
                target_inode_struct.i_size = 0;
                target_inode_struct.i_blocks = 0;
                for(int i=0; i<15; ++i) target_inode_struct.i_block[i] = 0;
                sync_node(&target_inode_struct, target_inode_num);
                return 0;
            }
        }
    } else {
        target_inode_num = allocate_node();
        if (target_inode_num == 0) {
            return -3;
        }

        if (request->is_directory) {
            target_inode_struct.i_mode = EXT2_S_IFDIR | 0755; // Mode direktori dengan izin
            target_inode_struct.i_size = BLOCK_SIZE;
            target_inode_struct.i_blocks = 1;
            // Inisialisasi i_block sebelum init_directory_table jika init_directory_table mengharapkannya
            for(int i=0; i<15; ++i) target_inode_struct.i_block[i] = 0;
            init_directory_table(&target_inode_struct, target_inode_num, request->parent_inode);
        } else {
            target_inode_struct.i_mode = EXT2_S_IFREG | 0644; // Mode berkas dengan izin
            if (request->buffer_size > 0) {
                target_inode_struct.i_size = request->buffer_size;
                target_inode_struct.i_blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
                allocate_node_blocks(request->buf, &target_inode_struct, inode_to_bgd(target_inode_num));
            } else {
                target_inode_struct.i_size = 0;
                target_inode_struct.i_blocks = 0;
                for(int i=0; i<15; ++i) target_inode_struct.i_block[i] = 0;
            }
            sync_node(&target_inode_struct, target_inode_num);
        }

        current_offset = 0;
        iter_entry = (struct EXT2DirectoryEntry *)dir_buffer;
        prev_entry = NULL;
        new_entry_spot = NULL;

        while(current_offset < BLOCK_SIZE) {
            uint16_t required_len_new = get_entry_record_len(request->name_len);
            
            if (iter_entry->inode == 0 && iter_entry->rec_len != 0) {
                if (iter_entry->rec_len >= required_len_new) {
                    new_entry_spot = iter_entry;
                    break;
                }
            } else if (iter_entry->inode != 0 && iter_entry->rec_len != 0) {
                uint16_t required_len_current_actual = get_entry_record_len(iter_entry->name_len);
                if (iter_entry->rec_len >= required_len_current_actual + required_len_new) {
                    new_entry_spot = (struct EXT2DirectoryEntry *)((uint8_t *)iter_entry + required_len_current_actual);
                    break;
                }
            } else if (iter_entry->rec_len == 0 && current_offset < BLOCK_SIZE) {
                 uint16_t remaining_space_in_block = BLOCK_SIZE - current_offset;
                 if (remaining_space_in_block >= required_len_new) {
                    new_entry_spot = iter_entry;
                    break;
                 } else {
                    // Tidak cukup sisa ruang di akhir blok
                    deallocate_node(target_inode_num);
                    return -4;
                 }
            }


            if (iter_entry->rec_len == 0) break;
            if (current_offset + iter_entry->rec_len > BLOCK_SIZE) break;

            prev_entry = iter_entry;
            current_offset += iter_entry->rec_len;

            if (current_offset >= BLOCK_SIZE) break;
            iter_entry = (struct EXT2DirectoryEntry *)(dir_buffer + current_offset);
        }


        if (new_entry_spot) {
            new_entry_spot->inode = target_inode_num;
            new_entry_spot->name_len = request->name_len;
            new_entry_spot->file_type = request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
            
            if (new_entry_spot == (struct EXT2DirectoryEntry *)((uint8_t *)prev_entry + get_entry_record_len(prev_entry->name_len)) && prev_entry != NULL) {
                 uint16_t old_prev_rec_len = prev_entry->rec_len;
                 prev_entry->rec_len = get_entry_record_len(prev_entry->name_len);
                 new_entry_spot->rec_len = old_prev_rec_len - prev_entry->rec_len;
            } else {
                 new_entry_spot->rec_len = BLOCK_SIZE - ((uint8_t *)new_entry_spot - dir_buffer);
            }
            memcpy(get_entry_name(new_entry_spot), request->name, request->name_len);
            write_blocks(dir_buffer, parent_inode_struct.i_block[0], 1);

            if (request->is_directory) {
                bgd_table.table[inode_to_bgd(request->parent_inode)].bg_used_dirs_count++;
                write_blocks(&bgd_table, 2, 1); // Sinkronkan BGD
            }

        } else {
            deallocate_node(target_inode_num);
            return -4;
        }
    }
    return 0;
}

int8_t delete(struct EXT2DriverRequest request) {
    struct EXT2Inode parent_inode;
    if (read_inode(&parent_inode, request.parent_inode) != 0 || 
        !(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 3;
    }

    uint8_t dir_buffer[BLOCK_SIZE];
    read_blocks(dir_buffer, parent_inode.i_block[0], 1);

    struct EXT2DirectoryEntry *prev_entry = NULL;
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    bool found = false;
    
    while ((uint8_t *)entry < dir_buffer + BLOCK_SIZE) {
        if (entry->inode != 0 && 
            entry->name_len == request.name_len &&
            memcmp(get_entry_name(entry), request.name, request.name_len) == 0) {
            found = true;
            break;
        }
        prev_entry = entry;
        entry = get_next_directory_entry(entry);
    }

    if (!found) return 1;

    struct EXT2Inode target_inode;
    read_inode(&target_inode, entry->inode);
    
    if (request.is_directory) {
        if (!(target_inode.i_mode & EXT2_S_IFDIR)) {
            return 1;
        }
        
        if (!is_directory_empty(entry->inode)) {
            return 2;
        }
    }

    deallocate_node(entry->inode);

    if (prev_entry != NULL) {
        prev_entry->rec_len += entry->rec_len;
    } else {
        entry->inode = 0;
    }

    write_blocks(dir_buffer, parent_inode.i_block[0], 1);
    return 0;
}






/* =============================== MEMORY ==========================================*/







uint32_t allocate_node(void) {
    for (uint32_t bgd_index = 0; bgd_index < GROUPS_COUNT; bgd_index++) {
        if (bgd_table.table[bgd_index].bg_free_inodes_count == 0) {
            continue;
        }
        
        uint8_t inode_bitmap[BLOCK_SIZE];
        read_blocks(inode_bitmap, bgd_table.table[bgd_index].bg_inode_bitmap, 1);
        
        for (uint32_t i = 0; i < INODES_PER_GROUP; i++) {
            if (!(inode_bitmap[i/8] & (1 << (i%8)))) {
                inode_bitmap[i/8] |= (1 << (i%8));
                write_blocks(inode_bitmap, bgd_table.table[bgd_index].bg_inode_bitmap, 1);
                
                bgd_table.table[bgd_index].bg_free_inodes_count--;
                superblock.s_free_inodes_count--;
                write_blocks(&bgd_table, 2, 1);
                write_blocks(&superblock, 1, 1);
                
                return bgd_index * INODES_PER_GROUP + i + 1;
            }
        }
    }
    return 0;
}

void deallocate_node(uint32_t inode) {
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    
    struct EXT2Inode node;
    read_inode(&node, inode);
    
    deallocate_blocks(node.i_block, node.i_blocks);
    
    uint8_t inode_bitmap[BLOCK_SIZE];
    read_blocks(inode_bitmap, bgd_table.table[bgd_index].bg_inode_bitmap, 1);
    inode_bitmap[local_index/8] &= ~(1 << (local_index%8));
    write_blocks(inode_bitmap, bgd_table.table[bgd_index].bg_inode_bitmap, 1);
    
    bgd_table.table[bgd_index].bg_free_inodes_count++;
    superblock.s_free_inodes_count++;
    write_blocks(&bgd_table, 2, 1);
    write_blocks(&superblock, 1, 1);
}

void deallocate_blocks(void *_locations, uint32_t blocks) {
    if (blocks == 0) return;

    uint32_t *locations = (uint32_t *)_locations;
    uint32_t last_bgd = 0;
    struct BlockBuffer block;

    for (uint32_t i = 0; i < 15 && blocks > 0; i++)
    {
        uint32_t deallocated;
        if (i < 12)
        {
        deallocated = deallocate_block(locations + i, blocks, &block, 0, &last_bgd, i != 0);
        }
        else
        {
        deallocated = deallocate_block(locations + i, blocks, &block, i - 11, &last_bgd, TRUE);
        }
        blocks -= deallocated;
        // uint32_t bgd = locations[i] / BLOCKS_PER_GROUP;
    }
    // update last bgd bitmap
    write_blocks(&block, bgd_table.table[last_bgd].bg_block_bitmap, 1);
    // sync bgd
    write_blocks(&bgd_table, 2, 1);
}

uint32_t deallocate_block(uint32_t *locations, uint32_t blocks, struct BlockBuffer *bitmap, uint32_t depth, uint32_t *last_bgd, bool bgd_loaded) {
    if (blocks == 0) return 0;
    uint32_t bgd = *locations / BLOCKS_PER_GROUP;
    if (!bgd_loaded || bgd != *last_bgd)
    {
        if (bgd_loaded)
        {
        // update previous bgd_bitmap
        write_blocks(bitmap, bgd_table.table[*last_bgd].bg_block_bitmap, 1);
        }
        // load a new one
        read_blocks(bitmap, bgd_table.table[bgd].bg_block_bitmap, 1);
        *last_bgd = bgd;
    }
    uint32_t local_idx = *locations % BLOCKS_PER_GROUP;
    uint8_t offset = 7 - local_idx % 8;
    // set flag of the block bitmap
    bitmap->buf[local_idx / 8] &= 0xFFu ^ (1u << offset);
    bgd_table.table[*last_bgd].bg_free_blocks_count++;
    if (depth == 0)
    {
        return 1;
    }
    struct BlockBuffer child_buf;

    // load the direct block
    read_blocks(child_buf.buf, *locations, 1);
    uint32_t *child_loc = (uint32_t *)child_buf.buf;
    uint32_t deallocated = 0;
    for (uint32_t i = 0; i < BLOCK_SIZE / 4u; i++)
    {
        uint32_t new_deallocated = deallocate_block(child_loc, blocks, bitmap, depth - 1, last_bgd, TRUE);
        deallocated += new_deallocated;
        blocks -= new_deallocated;
        if (blocks == 0)
        {
        return deallocated;
        }
    }
    return deallocated;
}

void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t preferred_bgd) {
    uint32_t blocks_needed = node->i_blocks;
    uint32_t blocks_allocated = 0;
    
    for (uint32_t i = 0; i < 12 && blocks_allocated < blocks_needed; i++) {
        node->i_block[i] = allocate_block(preferred_bgd);
        write_blocks((uint8_t *)ptr + blocks_allocated * BLOCK_SIZE, node->i_block[i], 1);
        blocks_allocated++;
    }
    
    if (blocks_allocated < blocks_needed) {
        uint32_t indirect[BLOCK_SIZE/sizeof(uint32_t)] = {0};
        node->i_block[12] = allocate_block(preferred_bgd);
        
        for (uint32_t i = 0; i < BLOCK_SIZE/sizeof(uint32_t) && blocks_allocated < blocks_needed; i++) {
            indirect[i] = allocate_block(preferred_bgd);
            write_blocks((uint8_t *)ptr + blocks_allocated * BLOCK_SIZE, indirect[i], 1);
            blocks_allocated++;
        }
        
        write_blocks(indirect, node->i_block[12], 1);
    }
}

void sync_node(struct EXT2Inode *node, uint32_t inode) {
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    uint32_t inode_table_block = bgd_table.table[bgd_index].bg_inode_table;
    
    write_blocks(node, inode_table_block + (local_index * sizeof(struct EXT2Inode)) / BLOCK_SIZE, 1);
}
