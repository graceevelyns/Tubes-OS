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
    return;

    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;
    superblock.s_free_blocks_count = (DISK_SPACE / BLOCK_SIZE) - 10;
    superblock.s_free_inodes_count = (INODES_PER_GROUP * GROUPS_COUNT) - 1;
    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 1;
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;
    
    write_blocks(&superblock, 1, 1);
    
    struct EXT2BlockGroupDescriptorTable bgdt;
    for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
        bgdt.table[i].bg_block_bitmap = 3 + i * 3;
        bgdt.table[i].bg_inode_bitmap = 4 + i * 3;
        bgdt.table[i].bg_inode_table = 5 + i * 3;
        bgdt.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - 3;
        bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP;
    }
    
    write_blocks(&bgdt, 2, 1);
    
    uint8_t bitmap[BLOCK_SIZE] = {0};
    for (unsigned int i = 0; i < 5 + (GROUPS_COUNT-1)*3; i++) {
        bitmap[i/8] |= (1 << (i%8));
    }
    
    for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
        write_blocks(bitmap, 3 + i*3, 1);
        write_blocks(bitmap, 4 + i*3, 1);
    }
    
    struct EXT2Inode root_inode;
    init_directory_table(&root_inode, 1, 1);
    
    uint32_t inode_table_block = bgdt.table[0].bg_inode_table;
    write_blocks(&root_inode, inode_table_block, 1);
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

// int8_t write(struct EXT2DriverRequest *request) {
//     int8_t retval = resolve_path(request);
//     if (retval != 0)
//       // invalid parent folder
//       return 2;
//     uint32_t bgd = inode_to_bgd(request->parent_inode);
//     uint32_t local_idx = inode_to_local(request->parent_inode);

//     struct EXT2InodeTable inode_table_buf;
  
//     // get node corresponding to request->inode
//     read_blocks(&inode_table_buf, bgd_table.table[bgd].bg_inode_table, INODES_TABLE_BLOCK_COUNT);
  
//     struct EXT2INode *node = &inode_table_buf.table[local_idx];
  
//     if (node != EXT2_S_IFDIR)
//     {
//       // parent folder invalid
//       return 2;
//     }
  
//     uint32_t block_num = node->block[0];
  
//     // read the directory entry
//     struct BlockBuffer block;
//     read_blocks(&block, block_num, 1);
  
//     // get the first children entry
//     uint32_t offset = get_directory_first_child_offset(&block);
//     struct EXT2DirectoryEntry *entry = get_directory_entry(&block, offset);
  
//     uint16_t space_needed = get_directory_record_length(request->name_len);
  
//     // need space for last item to be pointer to next directory table, so maximum space in block will be this
//     uint16_t space_total = BLOCK_SIZE - get_directory_record_length(0);
  
//     bool found = FALSE;
  
//     // search for space in directory
//     while (!found)
//     {
//       if (entry->file_type == EXT2_FT_NEXT)
//       {
//         // continue to next directory table list
//         block_num = entry->inode;
//         read_blocks(&block, block_num, 1);
//         offset = 0;
//         entry = get_directory_entry(&block, offset);
//         continue;
//       }
//       if (entry->inode != 0)
//       {
//         if (is_directory_entry_same(entry, *request, TRUE) || is_directory_entry_same(entry, *request, FALSE))
//         {
//           // folder / file already exist
//           return 1;
//         }
//         // get next linked list item
//         offset += entry->rec_len;
//         entry = get_directory_entry(&block, offset);
//         continue;
//       }
  
//       // directory entry is available
//       if (offset + space_needed <= space_total)
//       {
//         // can be used
//         found = TRUE;
//       }
//       else
//       {
//         // allocate new directory table
//         uint32_t next_block;
//         uint32_t found_count = 0;
//         search_blocks(bgd, &next_block, 1, &found_count);
  
//         if (found_count == 0)
//         {
//           // not found any block available
//           return -1;
//         }
  
//         entry->inode = next_block;
//         entry->name_len = 0;
//         entry->rec_len = get_directory_record_length(0);
//         entry->file_type = EXT2_FT_NEXT;
  
//         // update prev linked list directory
//         write_blocks(&block, block_num, 1);
  
//         // load new directory table
//         read_blocks(&block, next_block, 1);
//         found = TRUE;
//         block_num = next_block;
//         offset = 0;
//         entry = get_directory_entry(block.buf, 0);
//       }
//     }
  
//     // yey got em
//     struct EXT2INode new_node;
//     uint32_t new_inode = allocate_node();
//     entry->inode = new_inode;
//     // + 1 to also store null terminator if exist
//     memcpy(get_entry_name(entry), request->name, request->name_len + 1);
//     entry->name_len = request->name_len;
//     entry->rec_len = get_directory_record_length(entry->name_len);
  
//     // shift linked list terminator
//     get_next_directory_entry(entry)->inode = 0;
  
//     if (request->buffer_size == 0)
//     {
//       // create folder
//       entry->file_type = EXT2_FT_DIR;
//       init_directory_table(&new_node, new_inode, request->inode);
//       request->inode = new_inode;
//     }
//     else
//     {
//       request->inode = new_inode;
//       entry->file_type = EXT2_FT_REG_FILE;
//       new_node.mode = EXT2_S_IFREG;
//       new_node.size_low = request->buffer_size;
//       new_node.size_high = 0;
  
//       // CMOS
//       new_node.mtime = new_node.ctime = new_node.atime = get_timestamp();
//       new_node.dtime = 0;
  
//       new_node.blocks = divceil(request->buffer_size, BLOCK_SIZE);
  
//       allocate_node_blocks(request->buf, &new_node, inode_to_bgd(new_inode));
//       sync_node(&new_node, new_inode);
//     }
  
//     // update directory entry
//     write_blocks(&block, block_num, 1);
  
//     return 0;
// }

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

void deallocate_blocks(uint32_t *block_pointers, uint32_t blocks_count) {
    if (blocks_count == 0) {
        return;
    }
    
    uint8_t block_bitmap[BLOCK_SIZE];
    uint32_t last_bgd = UINT32_MAX;
    bool bitmap_dirty = false;
    uint32_t blocks_freed = 0;

    for (uint32_t i = 0; i < 12 && blocks_freed < blocks_count; i++) {
        if (block_pointers[i] == 0) continue;
        
        uint32_t bgd_index = block_pointers[i] / BLOCKS_PER_GROUP;
        uint32_t local_block = block_pointers[i] % BLOCKS_PER_GROUP;
        
        if (last_bgd != bgd_index || !bitmap_dirty) {
            if (last_bgd != UINT32_MAX && bitmap_dirty) {
                write_blocks(block_bitmap, bgd_table.table[last_bgd].bg_block_bitmap, 1);
            }
            
            read_blocks(block_bitmap, bgd_table.table[bgd_index].bg_block_bitmap, 1);
            last_bgd = bgd_index;
            bitmap_dirty = true;
        }
        
        block_bitmap[local_block/8] &= ~(1 << (local_block%8));
        
        bgd_table.table[bgd_index].bg_free_blocks_count++;
        superblock.s_free_blocks_count++;
        
        block_pointers[i] = 0;
        blocks_freed++;
    }
    
    if (blocks_freed < blocks_count && block_pointers[12] != 0) {
        uint32_t indirect_block = block_pointers[12];
        uint32_t indirect_entries[BLOCK_SIZE / sizeof(uint32_t)];
        
        read_blocks(indirect_entries, indirect_block, 1);
        
        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && blocks_freed < blocks_count; i++) {
            if (indirect_entries[i] == 0) continue;
            
            uint32_t bgd_index = indirect_entries[i] / BLOCKS_PER_GROUP;
            uint32_t local_block = indirect_entries[i] % BLOCKS_PER_GROUP;
            
            if (last_bgd != bgd_index || !bitmap_dirty) {
                if (last_bgd != UINT32_MAX && bitmap_dirty) {
                    write_blocks(block_bitmap, bgd_table.table[last_bgd].bg_block_bitmap, 1);
                }
                
                read_blocks(block_bitmap, bgd_table.table[bgd_index].bg_block_bitmap, 1);
                last_bgd = bgd_index;
                bitmap_dirty = true;
            }
            
            block_bitmap[local_block/8] &= ~(1 << (local_block%8));
            bgd_table.table[bgd_index].bg_free_blocks_count++;
            superblock.s_free_blocks_count++;
            
            indirect_entries[i] = 0;
            blocks_freed++;
        }
        
        uint32_t bgd_index = indirect_block / BLOCKS_PER_GROUP;
        uint32_t local_block = indirect_block % BLOCKS_PER_GROUP;
        
        if (last_bgd != bgd_index || !bitmap_dirty) {
            if (last_bgd != UINT32_MAX && bitmap_dirty) {
                write_blocks(block_bitmap, bgd_table.table[last_bgd].bg_block_bitmap, 1);
            }
            
            read_blocks(block_bitmap, bgd_table.table[bgd_index].bg_block_bitmap, 1);
            last_bgd = bgd_index;
            bitmap_dirty = true;
        }
        
        block_bitmap[local_block/8] &= ~(1 << (local_block%8));
        
        bgd_table.table[bgd_index].bg_free_blocks_count++;
        superblock.s_free_blocks_count++;
        
        block_pointers[12] = 0;
    }
    
    if (last_bgd != UINT32_MAX && bitmap_dirty) {
        write_blocks(block_bitmap, bgd_table.table[last_bgd].bg_block_bitmap, 1);
    }
    
    write_blocks(&bgd_table, 2, 1);
    write_blocks(&superblock, 1, 1);
}

uint32_t deallocate_block(uint32_t *locations, uint32_t blocks, struct BlockBuffer *bitmap, uint32_t depth, uint32_t *last_bgd, bool bgd_loaded) {
    for (uint32_t i = 0; i < blocks; i++) {
        if (locations[i] == 0) continue;
        uint32_t bgd_index = locations[i] / BLOCKS_PER_GROUP;
        uint32_t local_block = locations[i] % BLOCKS_PER_GROUP;
        
        if (bgd_index != *last_bgd || !bgd_loaded) {
            if (*last_bgd != UINT32_MAX && bgd_loaded) {
                write_blocks(bitmap, bgd_table.table[*last_bgd].bg_block_bitmap, 1);
            }            
            read_blocks(bitmap, bgd_table.table[bgd_index].bg_block_bitmap, 1);
            *last_bgd = bgd_index;
            bgd_loaded = true;
        }
        if (!(bitmap->buf[local_block/8] & (1 << (local_block%8)))) {
            continue;
        }
        
        bitmap->buf[local_block/8] &= ~(1 << (local_block%8));
        bgd_table.table[bgd_index].bg_free_blocks_count++;
        superblock.s_free_blocks_count++;
        
        if (depth > 0) {
            uint32_t child_blocks[BLOCK_SIZE / sizeof(uint32_t)];
            read_blocks(child_blocks, locations[i], 1);
            deallocate_block(child_blocks, BLOCK_SIZE / sizeof(uint32_t), bitmap, depth - 1, last_bgd, bgd_loaded);
        }
        locations[i] = 0;
    }
    
    if (*last_bgd != UINT32_MAX && bgd_loaded) {
        write_blocks(bitmap, bgd_table.table[*last_bgd].bg_block_bitmap, 1);
    }
    write_blocks(&bgd_table, 2, 1);
    write_blocks(&superblock, 1, 1);
    
    return *last_bgd;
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
