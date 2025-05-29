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


void set_bit_on(struct BlockBuffer *bitmap, uint32_t index) {
    bitmap->buf[index / 8] |= (1 << (index % 8));
}

void set_bit_off(struct BlockBuffer *bitmap, uint32_t index) {
    bitmap->buf[index / 8] &= ~(1 << (index % 8));
}

uint8_t get_bit(struct BlockBuffer *bitmap, uint32_t index) {
    return (bitmap->buf[index / 8] & (1 << (index % 8))) != 0;
}


static uint32_t allocate_block(uint32_t preferred_bgd) {
    struct BlockBuffer local_block_bitmap_buffer;

    // Try from preferred_bgd to GROUPS_COUNT-1
    for (uint32_t bgd_index = preferred_bgd; bgd_index < GROUPS_COUNT; bgd_index++) {
        if (bgd_table.table[bgd_index].bg_free_blocks_count == 0) continue;

        read_blocks(local_block_bitmap_buffer.buf, bgd_table.table[bgd_index].bg_block_bitmap, 1);

        for (uint32_t i = 0; i < BLOCKS_PER_GROUP; i++) {
            if (!get_bit(&local_block_bitmap_buffer, i)) {
                set_bit_on(&local_block_bitmap_buffer, i);
                write_blocks(local_block_bitmap_buffer.buf, bgd_table.table[bgd_index].bg_block_bitmap, 1);

                bgd_table.table[bgd_index].bg_free_blocks_count--;
                superblock.s_free_blocks_count--;
                write_blocks(&bgd_table, BGD_TABLE_SECTOR, 1);
                write_blocks(&superblock, SUPERBLOCK_SECTOR, 1);

                return bgd_index * BLOCKS_PER_GROUP + i;
            }
        }
    }

    // If not found, try from 0 to preferred_bgd-1
    if (preferred_bgd > 0) {
        for (uint32_t bgd_index = 0; bgd_index < preferred_bgd; bgd_index++) {
            if (bgd_table.table[bgd_index].bg_free_blocks_count == 0) continue;

            read_blocks(local_block_bitmap_buffer.buf, bgd_table.table[bgd_index].bg_block_bitmap, 1);

            for (uint32_t i = 0; i < BLOCKS_PER_GROUP; i++) {
                if (!get_bit(&local_block_bitmap_buffer, i)) {
                    set_bit_on(&local_block_bitmap_buffer, i);
                    write_blocks(local_block_bitmap_buffer.buf, bgd_table.table[bgd_index].bg_block_bitmap, 1);

                    bgd_table.table[bgd_index].bg_free_blocks_count--;
                    superblock.s_free_blocks_count--;
                    write_blocks(&bgd_table, BGD_TABLE_SECTOR, 1);
                    write_blocks(&superblock, SUPERBLOCK_SECTOR, 1);

                    return bgd_index * BLOCKS_PER_GROUP + i;
                }
            }
        }
    }
    return 0;
}

int read_inode(struct EXT2Inode *inode, uint32_t inode_num) {
    if (inode_num == 0) { // Inode 0 tidak valid
        return -1; // Atau kode error spesifik
    }
    uint32_t bgd_index = inode_to_bgd(inode_num);
    uint32_t local_index = inode_to_local(inode_num);

    // Pastikan bgd_index valid
    if (bgd_index >= GROUPS_COUNT) {
        return -1; // Error: bgd_index di luar batas
    }

    // Baca inode bitmap
    struct BlockBuffer inode_bitmap_buffer;
    read_blocks(inode_bitmap_buffer.buf, bgd_table.table[bgd_index].bg_inode_bitmap, 1);

    // Periksa apakah inode dialokasikan di bitmap
    if (!get_bit(&inode_bitmap_buffer, local_index)) {
        return -2; // Error: Inode tidak dialokasikan di bitmap
                   // (gunakan kode error yang berbeda untuk membedakan dari I/O error lainnya)
    }

    // Lanjutkan dengan membaca inode dari tabel jika bit di bitmap sudah di-set
    uint32_t inode_table_block = bgd_table.table[bgd_index].bg_inode_table;
    uint32_t block_offset = (local_index * sizeof(struct EXT2Inode)) / BLOCK_SIZE;
    uint32_t byte_offset = (local_index * sizeof(struct EXT2Inode)) % BLOCK_SIZE;
    
    uint8_t block_buffer_inode[BLOCK_SIZE]; // Gunakan nama variabel yang berbeda
    read_blocks(block_buffer_inode, inode_table_block + block_offset, 1);
    
    memcpy(inode, block_buffer_inode + byte_offset, sizeof(struct EXT2Inode));
    return 0; // Sukses
}

int read_inode_blocks(struct EXT2Inode *inode, void *buffer) {
    if (inode->i_blocks == 0) {
        return -1; // Inode tidak memiliki blok
    }

    memset(buffer, 0, BLOCK_SIZE * inode->i_blocks);

    for (uint32_t i = 0; i < 12 && i < inode->i_blocks; i++) {
        if (inode->i_block[i] == 0) continue; // Jika blok tidak dialokasikan, lewati
        read_blocks(buffer + (i * BLOCK_SIZE), inode->i_block[i], 1);
    }

    // Untuk blok tidak langsung, kita bisa tambahkan logika untuk membaca blok-blok tersebut
    if (inode->i_blocks > 12) {
        // Baca blok tidak langsung (indirect blocks)
        uint32_t indirect_block = inode->i_block[12];
        if (indirect_block != 0) {
            uint8_t indirect_buffer[BLOCK_SIZE];
            read_blocks(indirect_buffer, indirect_block, 1);
            uint32_t *block_ids = (uint32_t *)indirect_buffer;
            for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && i + 12 < inode->i_blocks; i++) {
                if (block_ids[i] == 0) continue; // Jika blok tidak dialokasikan, lewati
                read_blocks(buffer + ((i + 12) * BLOCK_SIZE), block_ids[i], 1);
            }
        }
    }
    
    // Baca blok tidak langsung ganda (doubly indirect blocks)
    if (inode->i_blocks > 12 + (BLOCK_SIZE / sizeof(uint32_t))) {
        uint32_t doubly_indirect_block = inode->i_block[13];
        if (doubly_indirect_block != 0) {
            uint8_t doubly_indirect_buffer[BLOCK_SIZE];
            read_blocks(doubly_indirect_buffer, doubly_indirect_block, 1);
            uint32_t *indirect_block_ids = (uint32_t *)doubly_indirect_buffer;
            
            uint32_t blocks_read = 12 + (BLOCK_SIZE / sizeof(uint32_t));
            for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && blocks_read < inode->i_blocks; i++) {
                if (indirect_block_ids[i] == 0) continue;
                
                uint8_t indirect_buffer[BLOCK_SIZE];
                read_blocks(indirect_buffer, indirect_block_ids[i], 1);
                uint32_t *block_ids = (uint32_t *)indirect_buffer;
                
                for (uint32_t j = 0; j < BLOCK_SIZE / sizeof(uint32_t) && blocks_read < inode->i_blocks; j++) {
                    if (block_ids[j] == 0) continue;
                    read_blocks(buffer + (blocks_read * BLOCK_SIZE), block_ids[j], 1);
                    blocks_read++;
                }
            }
        }
    }
    
    // Baca blok tidak langsung tiga kali lipat (triply indirect blocks)
    if (inode->i_blocks > 12 + (BLOCK_SIZE / sizeof(uint32_t)) + (BLOCK_SIZE / sizeof(uint32_t)) * (BLOCK_SIZE / sizeof(uint32_t))) {
        uint32_t triply_indirect_block = inode->i_block[14];
        if (triply_indirect_block != 0) {
            uint8_t triply_indirect_buffer[BLOCK_SIZE];
            read_blocks(triply_indirect_buffer, triply_indirect_block, 1);
            uint32_t *doubly_indirect_block_ids = (uint32_t *)triply_indirect_buffer;
            
            uint32_t blocks_read = 12 + (BLOCK_SIZE / sizeof(uint32_t)) + (BLOCK_SIZE / sizeof(uint32_t)) * (BLOCK_SIZE / sizeof(uint32_t));
            for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && blocks_read < inode->i_blocks; i++) {
                if (doubly_indirect_block_ids[i] == 0) continue;
                
                uint8_t doubly_indirect_buffer[BLOCK_SIZE];
                read_blocks(doubly_indirect_buffer, doubly_indirect_block_ids[i], 1);
                uint32_t *indirect_block_ids = (uint32_t *)doubly_indirect_buffer;
                
                for (uint32_t j = 0; j < BLOCK_SIZE / sizeof(uint32_t) && blocks_read < inode->i_blocks; j++) {
                    if (indirect_block_ids[j] == 0) continue;
                    
                    uint8_t indirect_buffer[BLOCK_SIZE];
                    read_blocks(indirect_buffer, indirect_block_ids[j], 1);
                    uint32_t *block_ids = (uint32_t *)indirect_buffer;
                    
                    for (uint32_t k = 0; k < BLOCK_SIZE / sizeof(uint32_t) && blocks_read < inode->i_blocks; k++) {
                        if (block_ids[k] == 0) continue;
                        read_blocks(buffer + (blocks_read * BLOCK_SIZE), block_ids[k], 1);
                        blocks_read++;
                    }
                }
            }
        }
    }
    
    return 0; // Sukses
}

uint8_t read_inode_block_at(struct EXT2Inode *inode, void *buffer, uint32_t block_index) {
    if (block_index >= inode->i_blocks) {
        return -1; // Error: Block index out of range
    }

    if (block_index < 12) {
        // Direct blocks
        read_blocks(buffer, inode->i_block[block_index], 1);
        if (inode->i_block[block_index] == 0) return -2; // Error: Block not allocated
    } else {
        if (block_index >= 12 && block_index < 12 + (BLOCK_SIZE / sizeof(uint32_t))) {
            // Indirect blocks
            uint32_t indirect_block = inode->i_block[12];
            if (indirect_block == 0) return -2; // Error: No indirect block allocated
            
            uint8_t indirect_buffer[BLOCK_SIZE];
            read_blocks(indirect_buffer, indirect_block, 1);
            uint32_t *block_ids = (uint32_t *)indirect_buffer;
            read_blocks(buffer, block_ids[block_index - 12], 1);
        } else if (block_index >= 12 + (BLOCK_SIZE / sizeof(uint32_t)) && 
                   block_index < 12 + (BLOCK_SIZE / sizeof(uint32_t)) + (BLOCK_SIZE / sizeof(uint32_t)) * (BLOCK_SIZE / sizeof(uint32_t))) {
            // Doubly indirect blocks
            uint32_t doubly_indirect_block = inode->i_block[13];
            if (doubly_indirect_block == 0) return -2; // Error: No doubly indirect block allocated
            
            uint8_t doubly_indirect_buffer[BLOCK_SIZE];
            read_blocks(doubly_indirect_buffer, doubly_indirect_block, 1);
            uint32_t *indirect_block_ids = (uint32_t *)doubly_indirect_buffer;
            
            uint32_t indirect_index = (block_index - 12 - (BLOCK_SIZE / sizeof(uint32_t))) / (BLOCK_SIZE / sizeof(uint32_t));
            if (indirect_index >= BLOCK_SIZE / sizeof(uint32_t)) return -5; // Error: Indirect index out of range
            
            uint8_t indirect_buffer[BLOCK_SIZE];
            read_blocks(indirect_buffer, indirect_block_ids[indirect_index], 1);
            uint32_t *block_ids = (uint32_t *)indirect_buffer;
            
            read_blocks(buffer, block_ids[(block_index - 12 - (BLOCK_SIZE / sizeof(uint32_t))) % (BLOCK_SIZE / sizeof(uint32_t))], 1);
        } else {
            // Triply indirect blocks
            uint32_t triply_indirect_block = inode->i_block[14];
            if (triply_indirect_block == 0) return -2; // Error: No triply indirect block allocated
            
            uint8_t triply_indirect_buffer[BLOCK_SIZE];
            read_blocks(triply_indirect_buffer, triply_indirect_block, 1);

            uint32_t *doubly_indirect_block_ids = (uint32_t *)triply_indirect_buffer;
            uint32_t doubly_indirect_index = (block_index - 12 - (BLOCK_SIZE / sizeof(uint32_t)) - (BLOCK_SIZE / sizeof(uint32_t)) * (BLOCK_SIZE / sizeof(uint32_t))) / (BLOCK_SIZE / sizeof(uint32_t));
            if (doubly_indirect_index >= BLOCK_SIZE / sizeof(uint32_t)) return -2; // Error: Doubly indirect index out of range
            uint8_t doubly_indirect_buffer[BLOCK_SIZE];
            read_blocks(doubly_indirect_buffer, doubly_indirect_block_ids[doubly_indirect_index], 1);
            uint32_t *indirect_block_ids = (uint32_t *)doubly_indirect_buffer;

            uint32_t indirect_index = (block_index - 12 - (BLOCK_SIZE / sizeof(uint32_t)) - (BLOCK_SIZE / sizeof(uint32_t)) * (BLOCK_SIZE / sizeof(uint32_t))) % (BLOCK_SIZE / sizeof(uint32_t));
            if (indirect_index >= BLOCK_SIZE / sizeof(uint32_t)) return -2; // Error: Indirect index out of range
            uint8_t indirect_buffer[BLOCK_SIZE];
            read_blocks(indirect_buffer, indirect_block_ids[indirect_index], 1);
            uint32_t *block_ids = (uint32_t *)indirect_buffer;
            read_blocks(buffer, block_ids[(block_index - 12 - (BLOCK_SIZE / sizeof(uint32_t)) - (BLOCK_SIZE / sizeof(uint32_t)) * (BLOCK_SIZE / sizeof(uint32_t))) % (BLOCK_SIZE / sizeof(uint32_t))], 1);
        }

    }
    return 0; // Sukses
}



/**
 *  REGULAR function
 */





char *get_entry_name(void *entry_ptr) {
    return (char*)((uint8_t*)entry_ptr + sizeof(struct EXT2DirectoryEntry));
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

void init_directory_table(struct EXT2Inode *node, uint32_t inode_num, uint32_t parent_inode_num) {
    struct BlockBuffer dir_block_buffer;
    memset(dir_block_buffer.buf, 0, BLOCK_SIZE);
    struct EXT2DirectoryEntry *entry;
    char *name_ptr;

    // Entry "." (direktori saat ini)
    entry = get_directory_entry(dir_block_buffer.buf, 0); // Menggunakan helper
    entry->inode = inode_num;
    entry->name_len = 1;
    entry->file_type = EXT2_FT_DIR;
    entry->rec_len = get_entry_record_len(entry->name_len); // Hitung rec_len dengan alignment
    name_ptr = get_entry_name(entry);
    name_ptr[0] = '.'; 

    // Entry ".." (direktori parent)
    struct EXT2DirectoryEntry *next_entry = get_next_directory_entry(entry); // Menggunakan helper
    next_entry->inode = parent_inode_num;
    next_entry->name_len = 2;
    next_entry->file_type = EXT2_FT_DIR;
    
    // Hitung rec_len untuk mengisi sisa blok
    next_entry->rec_len = BLOCK_SIZE - entry->rec_len;
    
    // Validasi ukuran minimal (harus cukup untuk "..")
    uint16_t required_len = get_entry_record_len(next_entry->name_len);
    if (next_entry->rec_len < required_len) {
        // Jika tidak cukup (seharusnya tidak terjadi), perbaiki rec_len
        next_entry->rec_len = required_len;
    }

    name_ptr = get_entry_name(next_entry);
    name_ptr[0] = '.';
    name_ptr[1] = '.';

    // Konfigurasi inode sebagai direktori
    node->i_mode = EXT2_S_IFDIR; // Mode direktori
    node->i_size = BLOCK_SIZE; // Ukuran direktori = 1 blok
    node->i_blocks = 1; // Hanya 1 blok yang digunakan
    memset(node->i_block, 0, sizeof(node->i_block)); // Reset pointer blok

    // Alokasikan blok untuk direktori dan tulis data
    allocate_node_blocks(dir_block_buffer.buf, node, inode_to_bgd(inode_num));
    
    // Perbarui inode di disk
    sync_node(node, inode_num);
}

bool is_empty_storage(void) {
    read_blocks(&block_buffer, BOOT_SECTOR, 1);
    return memcmp(&block_buffer, fs_signature, BLOCK_SIZE);
}


/*
-- Role of this function --
First block group:
1. write fs_signature to boot sector
2. initialize superblock
3. initialize block group descriptor table
4. initialize block bitmap and inode bitmap
5. initialize inode table
6. initialize root directory
7. write all of the above to disk according to the ext2 filesystem specification:
    - superblock at block 2
    - block group descriptor table at block 3
    - block bitmap at block 4
    - inode bitmap at block 5
    - inode table at block 6
    - root directory at block 7

Rest of the block groups:
Because rest of block groups only contains block bitmap, inode bitmap, and inode table and 
are not yet used (all data are still 0), we can ignore them for now. But, their positions
must be initialized in the BGDT.
*/
void create_ext2(void) {
    
    memset(&superblock, 0, sizeof(struct EXT2Superblock));
    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;
    
    superblock.s_free_blocks_count = superblock.s_blocks_count;
    superblock.s_free_inodes_count = superblock.s_inodes_count;
    superblock.s_first_data_block = 2;
    superblock.s_first_ino = EXT2_ROOT_INO;
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;
    
    memset(&bgd_table, 0, sizeof(struct EXT2BlockGroupDescriptorTable));
    
    // Penetapan nomor blok untuk metadata BG 0
    // 0 -> BOOT_SECTOR (1 block)
    // 1 -> kosong (1 block)
    // 2 -> Superblock (1 block)
    // 3 -> BGD Table (1 block)
    // 4 -> Block Bitmap BG 0 (1 block)
    // 5 -> Inode Bitmap BG 0 (1 block)
    // 6 -> Inode Table BG 0 (16 blocks)
    // total 22 blocks used in BG 0
    
    for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
        if (i > 0) {
            bgd_table.table[i].bg_block_bitmap = i * BLOCKS_PER_GROUP;
            bgd_table.table[i].bg_inode_bitmap = i * BLOCKS_PER_GROUP + 1;
            bgd_table.table[i].bg_inode_table = i * BLOCKS_PER_GROUP + 2;
            bgd_table.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - 2 - INODES_TABLE_BLOCK_COUNT; // -2 untuk bitmap, -INODES_TABLE_BLOCK_COUNT untuk tabel inode
            bgd_table.table[i].bg_free_inodes_count = INODES_PER_GROUP;
            bgd_table.table[i].bg_used_dirs_count = 0; // No directories created yet
        } else {
            bgd_table.table[i].bg_block_bitmap = BGD_TABLE_SECTOR + 1;
            bgd_table.table[i].bg_inode_bitmap = BGD_TABLE_SECTOR + 2;
            bgd_table.table[i].bg_inode_table = BGD_TABLE_SECTOR + 3;
            // bgd_table.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - 22; // 22 blocks used in BG 0
            // Jumlah blok bebas di BG0 dikurangi blok untuk metadata (superblock, bgd table, bitmaps, inode table)
            // boot sector 1, kosong 1
            // Superblock (1), BGD Table (1), Block Bitmap (1), Inode Bitmap (1), Inode Table (INODES_TABLE_BLOCK_COUNT)
            // Boot sector tidak dihitung sebagai bagian dari blok bebas filesystem.
            bgd_table.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - (1 + 1 + 1 + 1 + 1 + INODES_TABLE_BLOCK_COUNT);
            bgd_table.table[i].bg_free_inodes_count = INODES_PER_GROUP; 
            bgd_table.table[i].bg_used_dirs_count = 0; // No directories created yet
        }
        bgd_table.table[i].bg_pad = 0; // Padding
        bgd_table.table[i].bg_reserved[0] = 0; // Reserved
        bgd_table.table[i].bg_reserved[1] = 0; // Reserved
        bgd_table.table[i].bg_reserved[2] = 0; // Reserved
    }
    
    
    // ============================================================================
    // Inisialisasi bitmap untuk block bitmap dan inode bitmap
    // ============================================================================
    // 22 bit pertama (0-21) pada block bitmap bernilai on (BOOT_SECTOR sampai Inode Table), sisanya off
    // bit pertama pada inode bitmap bernilai on (root inode), sisanya off
    
    superblock.s_free_blocks_count = 0;
    for (unsigned int i = 0; i < GROUPS_COUNT; i++) {
        superblock.s_free_blocks_count += bgd_table.table[i].bg_free_blocks_count;
    }
    
    // Inisialisasi block bitmap
    struct BlockBuffer block_bitmap_buffer;
    memset(block_bitmap_buffer.buf, 0, BLOCK_SIZE);
    for (uint32_t i = 0; i < 22; i++) {
        if (i < BLOCKS_PER_GROUP) {
            set_bit_on(&block_bitmap_buffer, i);
        }
    }
    
    
    // Inisialisasi inode bitmap
    // P.S. sebenarnya tidak perlu diinisialisasi, karena inode bitmap sudah diinisialisasi pada saat
    // mengalokasikan inode pertama (root inode) wkwkwk
    struct BlockBuffer inode_bitmap_buffer;
    memset(inode_bitmap_buffer.buf, 0, BLOCK_SIZE);
    for (uint32_t i = 0; i < INODES_PER_GROUP; i++) {
        set_bit_off(&inode_bitmap_buffer, i);
    }
    
    
    // ============================================================================
    // Tulis semua metadata ke disk
    // ============================================================================
    
    // boot sector (fs_signature) di byte 0 (0x0)
    write_blocks(fs_signature, BOOT_SECTOR, 1);
    // Superblock di byte 1024 (block group 0, block 2) (0x400)
    write_blocks(&superblock, SUPERBLOCK_SECTOR, 1);
    // block group descriptor table di byte 1536 (block group 0, block 3) (0x600)
    write_blocks(&bgd_table, BGD_TABLE_SECTOR, 1);
    // block bitmap di byte 2048 (block group 0, block 4) (0x800)
    write_blocks(block_bitmap_buffer.buf, bgd_table.table[0].bg_block_bitmap, 1);
    // inode bitmap di byte 2560 (block group 0, block 5) (0xA00)
    write_blocks(inode_bitmap_buffer.buf, bgd_table.table[0].bg_inode_bitmap, 1);
    
    
    
    // Inisialisasi inode table dengan inode pertama (root inode)
    // seharusnya root inode diinisialisasi sebagai inode 1 di inode table elemen pertama (BG 0 di posisi 0xC00)
    // data directory diinisialisasi dengan dua entri: '.' dan '..' di dalam block data pertama di 0x2C00
    struct EXT2Inode root_inode_struct;
    memset(&root_inode_struct, 0, sizeof(struct EXT2Inode));
    
    uint32_t root_inode_to_use = EXT2_ROOT_INO; // Seharusnya bernilai 2
    uint32_t bgd_idx_root = inode_to_bgd(root_inode_to_use);
    uint32_t local_idx_root = inode_to_local(root_inode_to_use);

    // Baca inode bitmap untuk Block Group Descriptor (BGD) root.
    // Perlu buffer terpisah jika inode_bitmap_buffer sebelumnya digunakan untuk tujuan lain.
    struct BlockBuffer current_inode_bitmap; 
    read_blocks(current_inode_bitmap.buf, bgd_table.table[bgd_idx_root].bg_inode_bitmap, 1);

    // Jika bit untuk EXT2_ROOT_INO belum di-set
    if (!get_bit(&current_inode_bitmap, local_idx_root)) { 
        set_bit_on(&current_inode_bitmap, local_idx_root);
        write_blocks(current_inode_bitmap.buf, bgd_table.table[bgd_idx_root].bg_inode_bitmap, 1);

        bgd_table.table[bgd_idx_root].bg_free_inodes_count--; 
        superblock.s_free_inodes_count--;
        
        // Tulis perubahan ke disk
        write_blocks(&bgd_table, BGD_TABLE_SECTOR, 1); 
        write_blocks(&superblock, SUPERBLOCK_SECTOR, 1);
    }
    
    init_directory_table(&root_inode_struct, root_inode_to_use, root_inode_to_use);
}

void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2();
    }
    else {
        read_blocks(&superblock, SUPERBLOCK_SECTOR, 1);
        read_blocks(&bgd_table, BGD_TABLE_SECTOR, 1);
    }
}

bool is_directory_empty(uint32_t inode) {
    struct EXT2Inode dir_inode;
    if (read_inode(&dir_inode, inode) != 0) {
        return false;
    }
    
    uint8_t buffer[BLOCK_SIZE];
    read_blocks(buffer, dir_inode.i_block[0], 1);
    
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)buffer;
    uint32_t offset = 0;
    
    while (offset < BLOCK_SIZE && offset < dir_inode.i_size) {
        if (entry->rec_len == 0) break;
        
        if (entry->inode != 0) {
            char *name = get_entry_name(entry);
            // Skip "." and ".." entries
            if (!((entry->name_len == 1 && name[0] == '.') ||
                  (entry->name_len == 2 && name[0] == '.' && name[1] == '.'))) {
                return false; // Found other entry
            }
        }
        
        offset += entry->rec_len;
        entry = get_next_directory_entry(entry);
    }
    
    return true; // Only contains "." and ".."
}





/* =============================== CRUD FUNC ======================================== */








int8_t read_directory(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent_inode;
    if (read_inode(&parent_inode, request->parent_inode) != 0) {
        return -1; // Error: parent inode not found
    }

    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 1; // Error: parent inode is not a directory
    }

    // uint8_t dir_buffer[BLOCK_SIZE];
    // read_blocks(dir_buffer, parent_inode.i_block[0], 1);

    // struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    
    // if (!(entry->file_type & EXT2_FT_DIR)) {
    //     return 1; // Error: entry is not a directory
    // }

    // while ((uint8_t *)entry < dir_buffer + BLOCK_SIZE) {
    //     if (entry->inode != 0 && 
    //         entry->name_len == request->name_len &&
    //         memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
            
    //         struct EXT2Inode dir_inode;
    //         read_inode(&dir_inode, entry->inode);
    //         read_blocks(request->buf, dir_inode.i_block[0], 1);
    //         return 0; // Success
    //     }
    //     entry = get_next_directory_entry(entry);
    // }
    
    // return 2; // Error: entry not found

    void *dir_buffer = request->buf;
    if (read_inode_blocks(&parent_inode, dir_buffer) != 0) {
        return -1; // Error: failed to read directory blocks
    }

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    while ((uint8_t *)entry < (uint8_t*)dir_buffer + parent_inode.i_size) {
        if (entry->inode != 0 && 
            entry->name_len == request->name_len &&
            memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
            
            struct EXT2Inode dir_inode;
            if (read_inode(&dir_inode, entry->inode) != 0) {
                return -1; // Error: failed to read inode
            }
            
            if (!(dir_inode.i_mode & EXT2_S_IFDIR)) {
                return 1; // Error: entry is not a directory
            }
            
            read_blocks(request->buf, dir_inode.i_block[0], 1);
            return 0; // Success
        }
        entry = get_next_directory_entry(entry);
    }
    return 2; // Error: entry not found
}

int8_t read(struct EXT2DriverRequest *request, uint32_t *bytes_actually_read_output) {
    struct EXT2Inode parent_inode;
    *bytes_actually_read_output = 0; // Initialize to 0

    if (read_inode(&parent_inode, request->parent_inode) != 0) {
        return -1; // Error: parent inode not found
    }

    if (!(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 4; // Error: parent inode is not a directory
    }

    uint8_t dir_buffer[BLOCK_SIZE];
    read_blocks(dir_buffer, parent_inode.i_block[0], 1);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    while ((uint8_t *)entry < dir_buffer + BLOCK_SIZE) {
        if (entry->inode != 0 && 
            entry->name_len == request->name_len &&
            memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
            
            struct EXT2Inode file_inode;
            read_inode(&file_inode, entry->inode);
            
            if (!(file_inode.i_mode & EXT2_S_IFREG)) {
                return 1; // Error: not a regular file
            }
            
            if (file_inode.i_size > request->buffer_size) {
                return 2; // Error: buffer size too small
            }
            
            uint32_t blocks_to_read = (file_inode.i_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
            uint32_t blocks_read = 0;
            
            // Read direct blocks (i_block[0] to i_block[11])
            for (uint32_t i = 0; i < 12 && blocks_read < blocks_to_read; i++) {
                if (file_inode.i_block[i] != 0) {
                    read_blocks((uint8_t *)request->buf + blocks_read * BLOCK_SIZE, file_inode.i_block[i], 1);
                    blocks_read++;
                }
            }
            
            // Read indirect blocks (i_block[12])
            if (blocks_read < blocks_to_read && file_inode.i_block[12] != 0) {
                uint32_t indirect[BLOCK_SIZE/sizeof(uint32_t)];
                read_blocks(indirect, file_inode.i_block[12], 1);
                
                for (uint32_t i = 0; i < BLOCK_SIZE/sizeof(uint32_t) && blocks_read < blocks_to_read; i++) {
                    if (indirect[i] != 0) {
                        read_blocks((uint8_t *)request->buf + blocks_read * BLOCK_SIZE, indirect[i], 1);
                        blocks_read++;
                    }
                }
            }
            
            // Read doubly indirect blocks (i_block[13])
            if (blocks_read < blocks_to_read && file_inode.i_block[13] != 0) {
                uint32_t doubly_indirect[BLOCK_SIZE/sizeof(uint32_t)];
                read_blocks(doubly_indirect, file_inode.i_block[13], 1);
                
                for (uint32_t i = 0; i < BLOCK_SIZE/sizeof(uint32_t) && blocks_read < blocks_to_read; i++) {
                    if (doubly_indirect[i] != 0) {
                        uint32_t indirect[BLOCK_SIZE/sizeof(uint32_t)];
                        read_blocks(indirect, doubly_indirect[i], 1);
                        
                        for (uint32_t j = 0; j < BLOCK_SIZE/sizeof(uint32_t) && blocks_read < blocks_to_read; j++) {
                            if (indirect[j] != 0) {
                                read_blocks((uint8_t *)request->buf + blocks_read * BLOCK_SIZE, indirect[j], 1);
                                blocks_read++;
                            }
                        }
                    }
                }
            }
            
            // Read triply indirect blocks (i_block[14])
            if (blocks_read < blocks_to_read && file_inode.i_block[14] != 0) {
                uint32_t triply_indirect[BLOCK_SIZE/sizeof(uint32_t)];
                read_blocks(triply_indirect, file_inode.i_block[14], 1);
                
                for (uint32_t i = 0; i < BLOCK_SIZE/sizeof(uint32_t) && blocks_read < blocks_to_read; i++) {
                    if (triply_indirect[i] != 0) {
                        uint32_t doubly_indirect[BLOCK_SIZE/sizeof(uint32_t)];
                        read_blocks(doubly_indirect, triply_indirect[i], 1);
                        
                        for (uint32_t j = 0; j < BLOCK_SIZE/sizeof(uint32_t) && blocks_read < blocks_to_read; j++) {
                            if (doubly_indirect[j] != 0) {
                                uint32_t indirect[BLOCK_SIZE/sizeof(uint32_t)];
                                read_blocks(indirect, doubly_indirect[j], 1);
                                
                                for (uint32_t k = 0; k < BLOCK_SIZE/sizeof(uint32_t) && blocks_read < blocks_to_read; k++) {
                                    if (indirect[k] != 0) {
                                        read_blocks((uint8_t *)request->buf + blocks_read * BLOCK_SIZE, indirect[k], 1);
                                        blocks_read++;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            
            *bytes_actually_read_output = file_inode.i_size; 

            return 0; // Success
        }
        entry = get_next_directory_entry(entry);
    }
    
    return 3; // Error: entry not found
}

// // Fungsi ini akan memeriksa apakah entri dengan nama yang diberikan sudah ada di direktori dan jika ada, return_inode akan diisi dengan inode yang sesuai.
// bool check_entry_exists(struct EXT2DriverRequest *request, struct EXT2Inode *return_inode) {
//     struct EXT2Inode parent_inode_struct;
//     if (read_inode(&parent_inode_struct, request->parent_inode) != 0) {
//         return false; // Parent inode not found
//     }
//     if (!(parent_inode_struct.i_mode & EXT2_S_IFDIR)) {
//         return false; // Parent inode is not a directory
//     }

//     uint8_t dir_buffer[BLOCK_SIZE];
//     read_blocks(dir_buffer, parent_inode_struct.i_block[0], 1);

//     struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
//     uint16_t current_processing_offset = 0;

//     while (current_processing_offset < BLOCK_SIZE && current_processing_offset < parent_inode_struct.i_size) {
//         if (entry->inode == 0 && entry->rec_len == 0) break; // End of block or invalid entry
//         if (entry->rec_len == 0) break; // Invalid entry

//         if (entry->inode != 0 && entry->name_len == request->name_len &&
//             memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
//             if (return_inode != NULL) {
//                 read_inode(return_inode, entry->inode);
//             }
//             return true; // Entry exists
//         }

//         if (entry->rec_len < sizeof(struct EXT2DirectoryEntry)) break; // Invalid rec_len
//         current_processing_offset += entry->rec_len;
//         if (current_processing_offset >= BLOCK_SIZE) break;
//         entry = get_next_directory_entry(entry); // Move to next entry
//     }
    
//     return false; // Entry does not exist
// }


int8_t write(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent_inode_struct;
    uint32_t target_inode_num = 0;
    struct EXT2Inode target_inode_struct;
    bool entry_exists = false;
    // uint8_t *dir_buffer;
    struct EXT2DirectoryEntry *entry = NULL;
    struct EXT2DirectoryEntry *prev_entry_in_dir = NULL;
    struct EXT2DirectoryEntry *iter_entry_in_dir = NULL;
    struct EXT2DirectoryEntry *new_entry_spot_in_dir = NULL;
    uint16_t current_processing_offset = 0;

    if (read_inode(&parent_inode_struct, request->parent_inode) != 0) {
        return -1; // Parent inode not found
    }
    if (!(parent_inode_struct.i_mode == EXT2_S_IFDIR)) {
        return 2; // Parent inode is not a directory
    }


    uint8_t dir_buffer[BLOCK_SIZE];
    uint32_t current_inode_block_index = 0;
    if (parent_inode_struct.i_blocks > 0 && parent_inode_struct.i_block[0] != 0) {
        read_blocks(dir_buffer, parent_inode_struct.i_block[current_inode_block_index], 1);
    } else {
        memset(dir_buffer, 0, BLOCK_SIZE);
    }

    // Baca blok direktori induk ke dalam dir_buffer menggunakan read_inode_blocks
    // uint8_t dir_buffer[parent_inode_struct.i_size];

    // uint32_t dir_buffer_size = parent_inode_struct.i_size;

    // // align dir_buffer_size to 4*BLOCK_SIZE
    // if (dir_buffer_size % (4*BLOCK_SIZE) != 0) {
    //     // dir_buffer_size = ((dir_buffer_size / BLOCK_SIZE) + 1) * BLOCK_SIZE;
    //     dir_buffer_size = ((dir_buffer_size + (4*BLOCK_SIZE - 1)) / (4*BLOCK_SIZE)) * (4*BLOCK_SIZE);
    // }
    // uint8_t dir_buffer[dir_buffer_size];
    // memset(dir_buffer, 0, dir_buffer_size); // Inisialisasi buffer dengan nol

    // if (read_inode_blocks(&parent_inode_struct, dir_buffer) != 0) {
    //     return -1; // Gagal baca blok direktori induk
    // }


    entry = (struct EXT2DirectoryEntry *)dir_buffer;
    current_processing_offset = 0;
    // Cari apakah entri sudah ada
    // Iterasi selama masih dalam batas blok dan ukuran inode parent (jika > BLOCK_SIZE, perlu penanganan multi-blok)
    // ini belum multiblock, hanya satu blok yang dibaca
    // TODO: handle multiblock directory entries
    while (current_processing_offset < BLOCK_SIZE && current_processing_offset < parent_inode_struct.i_size) {
        if (entry->inode == 0 && entry->rec_len == 0) break; // Penanda akhir blok (jika ada) atau entri tidak valid
        if (entry->rec_len == 0) break; // Entri tidak valid

        if (entry->inode != 0 && entry->name_len == request->name_len &&
            memcmp(get_entry_name(entry), request->name, request->name_len) == 0) {
            entry_exists = true;
            target_inode_num = entry->inode;
            if(read_inode(&target_inode_struct, target_inode_num) !=0) return -1; // Gagal baca inode yang ada
            break;
        }
        
        if (entry->rec_len < sizeof(struct EXT2DirectoryEntry)) break; // rec_len tidak masuk akal
        current_processing_offset += entry->rec_len;
        if (current_processing_offset >= BLOCK_SIZE) {
            // pindah ke block berikutnya jika sudah mencapai akhir blok
            current_inode_block_index++;
            if (current_inode_block_index < parent_inode_struct.i_blocks && parent_inode_struct.i_block[current_inode_block_index] != 0) {
                uint8_t ret = read_inode_block_at(&parent_inode_struct, dir_buffer, current_inode_block_index);
                if (ret != 0) {
                    return -1; // Gagal baca blok direktori berikutnya
                }
                entry = (struct EXT2DirectoryEntry *)dir_buffer; // Reset entry ke awal blok baru
                current_processing_offset = 0; // Reset offset untuk blok baru
            } else {
                current_inode_block_index--;
                break; // Tidak ada blok berikutnya, keluar dari loop
            }
        }
        entry = get_next_directory_entry(entry); // pergi ke entri berikutnya
    }


    if (entry_exists) {
        if (request->is_directory) {
            if (!(target_inode_struct.i_mode & EXT2_S_IFDIR)) {
                return 1; // Konflik: ingin buat direktori, tapi ada berkas dengan nama sama
            }
            return 1; // Direktori sudah ada
        } else { // Menulis ke berkas yang ada
            if (target_inode_struct.i_mode & EXT2_S_IFDIR) {
                return 1; // Konflik: ingin tulis berkas, tapi ada direktori dengan nama sama
            }
            // Hapus blok lama jika ada
            if (target_inode_struct.i_blocks > 0) {
                deallocate_blocks(target_inode_struct.i_block, target_inode_struct.i_blocks);
                memset(target_inode_struct.i_block, 0, sizeof(target_inode_struct.i_block));
            }
            // Alokasikan blok baru jika ada data
            if (request->buffer_size > 0) {
                target_inode_struct.i_size = request->buffer_size;
                target_inode_struct.i_blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
                allocate_node_blocks(request->buf, &target_inode_struct, inode_to_bgd(target_inode_num));
            } else { // Truncate atau buat berkas kosong
                target_inode_struct.i_size = 0;
                target_inode_struct.i_blocks = 0;
            }
            sync_node(&target_inode_struct, target_inode_num);
            return 0; // Sukses menimpa/truncate
        }
    } else { // Entri belum ada, buat baru
        target_inode_num = allocate_node();
        if (target_inode_num == 0) {
            return -1; // Tidak ada inode bebas
        }
        memset(&target_inode_struct, 0, sizeof(struct EXT2Inode));

        if (request->is_directory) {
            init_directory_table(&target_inode_struct, target_inode_num, request->parent_inode);
            // init_directory_table sudah menangani i_mode, i_size, i_blocks, alloc_blocks, sync_node
        } else { // Membuat berkas baru
            target_inode_struct.i_mode = EXT2_S_IFREG | 0644;
            if (request->buffer_size > 0) {
                target_inode_struct.i_size = request->buffer_size;
                target_inode_struct.i_blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
                allocate_node_blocks(request->buf, &target_inode_struct, inode_to_bgd(target_inode_num));
            } else {
                target_inode_struct.i_size = 0;
                target_inode_struct.i_blocks = 0;
            }
            sync_node(&target_inode_struct, target_inode_num);
        }

        // Tambahkan entri baru ke direktori induk (dir_buffer)
        current_processing_offset = 0;
        // read_inode_block_at(&parent_inode_struct, dir_buffer, current_inode_block_index);
        iter_entry_in_dir = (struct EXT2DirectoryEntry *)dir_buffer;
        prev_entry_in_dir = NULL;
        new_entry_spot_in_dir = NULL;

        while(current_processing_offset < sizeof(dir_buffer)) {
            uint16_t required_len_new = get_entry_record_len(request->name_len);
            uint16_t current_entry_actual_len = 0;

            if (iter_entry_in_dir->rec_len == 0) { // Akhir dari entri yang valid, sisa blok bisa dipakai
                if (BLOCK_SIZE - current_processing_offset >= required_len_new) {
                    new_entry_spot_in_dir = iter_entry_in_dir;
                }
                break; // Keluar loop, sudah menemukan akhir atau tempat potensial
            }
            
            if (iter_entry_in_dir->inode == 0) { // Entri kosong (dihapus sebelumnya)
                 current_entry_actual_len = 0; // Tidak ada nama yang perlu dipertahankan
                if (iter_entry_in_dir->rec_len >= required_len_new) {
                    new_entry_spot_in_dir = iter_entry_in_dir;
                    break;
                }
            } else { // Entri terisi
                current_entry_actual_len = get_entry_record_len(iter_entry_in_dir->name_len);
                if (iter_entry_in_dir->rec_len >= current_entry_actual_len + required_len_new) {
                    // Bisa memecah entri ini
                    new_entry_spot_in_dir = (struct EXT2DirectoryEntry *)((uint8_t *)iter_entry_in_dir + current_entry_actual_len);
                    // Simpan iter_entry_in_dir sebagai prev_entry_in_dir karena akan dipecah
                    prev_entry_in_dir = iter_entry_in_dir;
                    break;
                }
            }
            
            if (iter_entry_in_dir->rec_len < sizeof(struct EXT2DirectoryEntry)) break; // rec_len korup

            prev_entry_in_dir = iter_entry_in_dir;
            current_processing_offset += iter_entry_in_dir->rec_len;

            if (current_processing_offset >= BLOCK_SIZE) {
                // block yang teralokasi untuk direktori ini sudah penuh, tidak ada tempat untuk entri baru. Maka, alokasi block baru pada inode
                if (parent_inode_struct.i_blocks >= 12) {
                    return -1; // Tidak bisa alokasikan blok baru, sudah mencapai batas
                }
                // Alokasikan blok baru untuk direktori ini
                uint32_t new_block = allocate_block(inode_to_bgd(request->parent_inode));

                if (new_block == 0) {
                    deallocate_node(target_inode_num); // Rollback alokasi inode
                    return -1; // Gagal alokasikan blok baru untuk direktori
                }
                parent_inode_struct.i_block[parent_inode_struct.i_blocks] = new_block; // Tambahkan blok baru ke inode direktori induk 
                parent_inode_struct.i_blocks++;
                parent_inode_struct.i_size += BLOCK_SIZE; // Tambah ukuran direktori induk
                memset(dir_buffer, 0, BLOCK_SIZE); // Kosongkan buffer untuk blok baru
                write_blocks(dir_buffer, new_block, 1); // Tulis blok baru yang kosong
                sync_node(&parent_inode_struct, request->parent_inode);
                current_processing_offset = 0; // Reset offset untuk blok baru
                read_inode_block_at(&parent_inode_struct, dir_buffer, parent_inode_struct.i_blocks - 1); // Baca blok baru ke dir_buffer
                // block baru sudah dialokasikan dan pasti kosong, jadi new_entry_spot_in_dir bisa langsung diisi dan langsung keluar dari loop
                new_entry_spot_in_dir = (struct EXT2DirectoryEntry *)dir_buffer; // Mulai dari awal blok baru
                prev_entry_in_dir = NULL; // Tidak ada entri sebelumnya di blok baru

                iter_entry_in_dir = new_entry_spot_in_dir; // Reset iterasi ke awal blok baru
                break;
            }
            iter_entry_in_dir = (struct EXT2DirectoryEntry *)(dir_buffer + current_processing_offset);
        }


        if (new_entry_spot_in_dir) {
            new_entry_spot_in_dir->inode = target_inode_num; // Gunakan inode baru yang dialokasikan
            new_entry_spot_in_dir->name_len = request->name_len;
            new_entry_spot_in_dir->file_type = request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE; // Set file_type dengan benar
            
            char *name_write_ptr = get_entry_name(new_entry_spot_in_dir);
            memcpy(name_write_ptr, request->name, request->name_len); // Salin nama

            // Atur rec_len
            if (prev_entry_in_dir != NULL && prev_entry_in_dir != new_entry_spot_in_dir &&
                new_entry_spot_in_dir == (struct EXT2DirectoryEntry *)((uint8_t *)prev_entry_in_dir + get_entry_record_len(prev_entry_in_dir->name_len))) {
                // Entri baru dibuat dengan memecah prev_entry_in_dir (iter_entry_in_dir sebelumnya)
                 uint16_t old_prev_rec_len = prev_entry_in_dir->rec_len;
                 prev_entry_in_dir->rec_len = get_entry_record_len(prev_entry_in_dir->name_len);
                 new_entry_spot_in_dir->rec_len = old_prev_rec_len - prev_entry_in_dir->rec_len;
            } else { // Entri baru menggunakan entri yang sudah kosong atau sisa blok di akhir
                 new_entry_spot_in_dir->rec_len = BLOCK_SIZE - (uint16_t)((uint8_t *)new_entry_spot_in_dir - dir_buffer);
            }

            // Jika direktori induk belum punya blok data (kasus root baru dibuat), alokasikan
            if (parent_inode_struct.i_blocks == 0) {
                parent_inode_struct.i_blocks = 1;
                parent_inode_struct.i_block[0] = allocate_block(inode_to_bgd(request->parent_inode));
                if (parent_inode_struct.i_block[0] == 0) {
                    deallocate_node(target_inode_num); // Rollback
                    return -1; // Gagal alokasi blok untuk parent
                }
                parent_inode_struct.i_size = BLOCK_SIZE; // Set ukuran direktori induk
            }

            write_blocks(dir_buffer, parent_inode_struct.i_block[parent_inode_struct.i_blocks-1], 1);
            sync_node(&parent_inode_struct, request->parent_inode);


            if (request->is_directory) {
                uint32_t dir_bgd_idx = inode_to_bgd(target_inode_num);
                if(dir_bgd_idx < GROUPS_COUNT) {
                    struct EXT2BlockGroupDescriptorTable temp_bgd_table; // Baca, modifikasi, tulis
                    read_blocks(&temp_bgd_table, BGD_TABLE_SECTOR, 1);
                    temp_bgd_table.table[dir_bgd_idx].bg_used_dirs_count++;
                    write_blocks(&temp_bgd_table, BGD_TABLE_SECTOR, 1);
                    bgd_table.table[dir_bgd_idx].bg_used_dirs_count = temp_bgd_table.table[dir_bgd_idx].bg_used_dirs_count; // Update cache global
                }
            }

        } else { // Tidak ada tempat untuk entri baru
            deallocate_node(target_inode_num); // Rollback alokasi inode
            return -1; // Direktori Penuh
        }
    }
    return 0; // Sukses
}

int8_t delete(struct EXT2DriverRequest request) {
    struct EXT2Inode parent_inode;
    if (read_inode(&parent_inode, request.parent_inode) != 0 || 
        !(parent_inode.i_mode & EXT2_S_IFDIR)) {
        return 3; // Parent inode tidak valid atau bukan direktori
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

    if (!found) return 1; // Entri tidak ditemukan

    struct EXT2Inode target_inode;
    read_inode(&target_inode, entry->inode);
    
    if (request.is_directory) {
        if (!(target_inode.i_mode & EXT2_S_IFDIR)) {
            return -1; // Konflik: ingin hapus direktori, tapi ada berkas dengan nama sama
        }
        
        if (!is_directory_empty(entry->inode)) {
            return 2; // Direktori tidak kosong
        }
    }

    deallocate_node(entry->inode);

    if (prev_entry != NULL) {
        prev_entry->rec_len += entry->rec_len;
    } else {
        entry->inode = 0;
    }

    write_blocks(dir_buffer, parent_inode.i_block[0], 1);
    return 0; // Sukses
}






/* =============================== MEMORY ==========================================*/







uint32_t allocate_node(void) {
    // cari inode bitmap yang free
    for (uint32_t bgd_index = 0; bgd_index < GROUPS_COUNT; bgd_index++) {
        // jika tidak ada inode yang free, lanjut ke grup berikutnya
        if (bgd_table.table[bgd_index].bg_free_inodes_count == 0) {
            continue;
        }
        
        // baca inode bitmap
        struct BlockBuffer inode_bitmap;
        read_blocks(inode_bitmap.buf, bgd_table.table[bgd_index].bg_inode_bitmap, 1);
        
        for (uint32_t i = 0; i < INODES_PER_GROUP; i++) {
            if (!get_bit(&inode_bitmap, i)) {
                set_bit_on(&inode_bitmap, i);
                write_blocks(&inode_bitmap, bgd_table.table[bgd_index].bg_inode_bitmap, 1);
                
                bgd_table.table[bgd_index].bg_free_inodes_count--;
                superblock.s_free_inodes_count--;
                write_blocks(&bgd_table, BGD_TABLE_SECTOR, 1);
                write_blocks(&superblock, SUPERBLOCK_SECTOR, 1);
                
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
    
    struct BlockBuffer inode_bitmap;
    read_blocks(inode_bitmap.buf, bgd_table.table[bgd_index].bg_inode_bitmap, 1);
    set_bit_off(&inode_bitmap, local_index);
    write_blocks(inode_bitmap.buf, bgd_table.table[bgd_index].bg_inode_bitmap, 1);
    
    bgd_table.table[bgd_index].bg_free_inodes_count++;
    superblock.s_free_inodes_count++;
    write_blocks(&bgd_table, BGD_TABLE_SECTOR, 1);
    write_blocks(&superblock, SUPERBLOCK_SECTOR, 1);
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
        deallocated = deallocate_block(locations + i, blocks, &block, i - 11, &last_bgd, true);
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
    if (!bgd_loaded || bgd != *last_bgd) {
        if (bgd_loaded) {
            // update previous bgd_bitmap
            write_blocks(bitmap, bgd_table.table[*last_bgd].bg_block_bitmap, 1);
        }
        // load a new one
        read_blocks(bitmap, bgd_table.table[bgd].bg_block_bitmap, 1);
        *last_bgd = bgd;
    }
    uint32_t local_idx = *locations % BLOCKS_PER_GROUP;
    set_bit_off(bitmap, local_idx);
    bgd_table.table[*last_bgd].bg_free_blocks_count++;

    if (depth == 0) {
        return 1;
    }

    struct BlockBuffer child_buf;
    read_blocks(child_buf.buf, *locations, 1);
    uint32_t *child_loc = (uint32_t *)child_buf.buf;
    uint32_t deallocated = 0;
    for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t); i++) {
        uint32_t new_deallocated = deallocate_block(child_loc + i, blocks, bitmap, depth - 1, last_bgd, true);
        deallocated += new_deallocated;
        blocks -= new_deallocated;
        if (blocks == 0) {
            return deallocated;
        }
    }
    return deallocated;
}

void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t preferred_bgd) {
    uint32_t blocks_needed = node->i_blocks;
    uint32_t blocks_allocated = 0;
    
    // direct blocks (i_block[0] to i_block[11])
    for (uint32_t i = 0; i < 12 && blocks_allocated < blocks_needed; i++) {
        node->i_block[i] = allocate_block(preferred_bgd);
        write_blocks((uint8_t *)ptr + blocks_allocated * BLOCK_SIZE, node->i_block[i], 1);
        blocks_allocated++;
    }
    
    // indirect blocks (i_block[12])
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
    
    // doubly indirect blocks (i_block[13])
    if (blocks_allocated < blocks_needed) {
        uint32_t doubly_indirect[BLOCK_SIZE/sizeof(uint32_t)] = {0};
        node->i_block[13] = allocate_block(preferred_bgd);
        
        for (uint32_t i = 0; i < BLOCK_SIZE/sizeof(uint32_t) && blocks_allocated < blocks_needed; i++) {
            uint32_t indirect[BLOCK_SIZE/sizeof(uint32_t)] = {0};
            doubly_indirect[i] = allocate_block(preferred_bgd);
            
            for (uint32_t j = 0; j < BLOCK_SIZE/sizeof(uint32_t) && blocks_allocated < blocks_needed; j++) {
                indirect[j] = allocate_block(preferred_bgd);
                write_blocks((uint8_t *)ptr + blocks_allocated * BLOCK_SIZE, indirect[j], 1);
                blocks_allocated++;
            }
            
            write_blocks(indirect, doubly_indirect[i], 1);
        }
        
        write_blocks(doubly_indirect, node->i_block[13], 1);
    }
    
    // triply indirect blocks (i_block[14])
    if (blocks_allocated < blocks_needed) {
        uint32_t triply_indirect[BLOCK_SIZE/sizeof(uint32_t)] = {0};
        node->i_block[14] = allocate_block(preferred_bgd);
        
        for (uint32_t i = 0; i < BLOCK_SIZE/sizeof(uint32_t) && blocks_allocated < blocks_needed; i++) {
            uint32_t doubly_indirect[BLOCK_SIZE/sizeof(uint32_t)] = {0};
            triply_indirect[i] = allocate_block(preferred_bgd);
            
            for (uint32_t j = 0; j < BLOCK_SIZE/sizeof(uint32_t) && blocks_allocated < blocks_needed; j++) {
                uint32_t indirect[BLOCK_SIZE/sizeof(uint32_t)] = {0};
                doubly_indirect[j] = allocate_block(preferred_bgd);
                
                for (uint32_t k = 0; k < BLOCK_SIZE/sizeof(uint32_t) && blocks_allocated < blocks_needed; k++) {
                    indirect[k] = allocate_block(preferred_bgd);
                    write_blocks((uint8_t *)ptr + blocks_allocated * BLOCK_SIZE, indirect[k], 1);
                    blocks_allocated++;
                }
                
                write_blocks(indirect, doubly_indirect[j], 1);
            }
            
            write_blocks(doubly_indirect, triply_indirect[i], 1);
        }
        
        write_blocks(triply_indirect, node->i_block[14], 1);
    }
}

void sync_node(struct EXT2Inode *node_to_sync, uint32_t inode_num) {
    if (inode_num == 0) {
        return;
    }

    uint32_t bgd_index = inode_to_bgd(inode_num);
    uint32_t local_index = inode_to_local(inode_num); // Indeks 0-based dalam grup

    if (bgd_index >= GROUPS_COUNT) {
        return;
    }

    uint32_t inode_table_start_block = bgd_table.table[bgd_index].bg_inode_table;


    uint8_t inode_table_buffer[BLOCK_SIZE * INODES_TABLE_BLOCK_COUNT];

    read_blocks(inode_table_buffer, inode_table_start_block, INODES_TABLE_BLOCK_COUNT);

    uint32_t offset_in_table = local_index * sizeof(struct EXT2Inode);

    memcpy(inode_table_buffer + offset_in_table, node_to_sync, sizeof(struct EXT2Inode));

    write_blocks(inode_table_buffer, inode_table_start_block, INODES_TABLE_BLOCK_COUNT);
}




// Additional utility functions




uint32_t count_direct_blocks(uint32_t inode) {
    struct EXT2Inode node;
    read_inode(&node, inode);
    uint32_t direct_blocks = 0;

    // Count direct blocks (0-11)
    for (int i = 0; i < 12; i++) {
        if (node.i_block[i] != 0) {
            direct_blocks++;
        }
    }

    return direct_blocks;
}

uint32_t count_indirect_blocks(uint32_t inode) {
    struct EXT2Inode node;
    read_inode(&node, inode);
    uint32_t indirect_blocks = 0;

    // Count indirect block (12th entry)
    if (node.i_block[12] != 0) {
        indirect_blocks++; // Count the indirect block itself
        uint32_t indirect_block[BLOCK_SIZE / sizeof(uint32_t)];
        read_blocks(indirect_block, node.i_block[12], 1);
        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t); i++) {
            if (indirect_block[i] != 0) {
                indirect_blocks++;
            }
        }
    }

    return indirect_blocks;
}

uint32_t count_doubly_indirect_blocks(uint32_t inode) {
    struct EXT2Inode node;
    read_inode(&node, inode);
    uint32_t doubly_indirect_blocks = 0;

    // Count doubly indirect block (13th entry)
    if (node.i_block[13] != 0) {
        doubly_indirect_blocks++; // Count the doubly indirect block itself
        uint32_t doubly_indirect_block[BLOCK_SIZE / sizeof(uint32_t)];
        read_blocks(doubly_indirect_block, node.i_block[13], 1);
        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t); i++) {
            if (doubly_indirect_block[i] != 0) {
                doubly_indirect_blocks++; // Count the indirect block
                uint32_t indirect_block[BLOCK_SIZE / sizeof(uint32_t)];
                read_blocks(indirect_block, doubly_indirect_block[i], 1);
                for (uint32_t j = 0; j < BLOCK_SIZE / sizeof(uint32_t); j++) {
                    if (indirect_block[j] != 0) {
                        doubly_indirect_blocks++;
                    }
                }
            }
        }
    }

    return doubly_indirect_blocks;
}

uint32_t count_triply_indirect_blocks(uint32_t inode) {
    struct EXT2Inode node;
    read_inode(&node, inode);
    uint32_t triply_indirect_blocks = 0;

    // Count triply indirect block (14th entry)
    if (node.i_block[14] != 0) {
        triply_indirect_blocks++; // Count the triply indirect block itself
        uint32_t triply_indirect_block[BLOCK_SIZE / sizeof(uint32_t)];
        read_blocks(triply_indirect_block, node.i_block[14], 1);
        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t); i++) {
            if (triply_indirect_block[i] != 0) {
                triply_indirect_blocks++; // Count the doubly indirect block
                uint32_t doubly_indirect_block[BLOCK_SIZE / sizeof(uint32_t)];
                read_blocks(doubly_indirect_block, triply_indirect_block[i], 1);
                for (uint32_t j = 0; j < BLOCK_SIZE / sizeof(uint32_t); j++) {
                    if (doubly_indirect_block[j] != 0) {
                        triply_indirect_blocks++; // Count the indirect block
                        uint32_t indirect_block[BLOCK_SIZE / sizeof(uint32_t)];
                        read_blocks(indirect_block, doubly_indirect_block[j], 1);
                        for (uint32_t k = 0; k < BLOCK_SIZE / sizeof(uint32_t); k++) {
                            if (indirect_block[k] != 0) {
                                triply_indirect_blocks++;
                            }
                        }
                    }
                }
            }
        }
    }

    return triply_indirect_blocks;
}

uint32_t count_total_inode_blocks_iterative(uint32_t inode) {
    uint32_t blocks_written = 0;
    blocks_written += count_direct_blocks(inode);
    blocks_written += count_indirect_blocks(inode);
    blocks_written += count_doubly_indirect_blocks(inode);
    blocks_written += count_triply_indirect_blocks(inode);
    return blocks_written;
}

uint32_t get_target_inode(uint32_t parent_inode, const char *name, uint16_t name_len) {
    struct EXT2Inode parent_node;
    read_inode(&parent_node, parent_inode);
    
    uint8_t dir_buffer[BLOCK_SIZE];
    read_blocks(dir_buffer, parent_node.i_block[0], 1);
    
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    while ((uint8_t *)entry < dir_buffer + BLOCK_SIZE) {
        if (entry->inode != 0 && 
            entry->name_len == name_len &&
            memcmp(get_entry_name(entry), name, name_len) == 0) {
            
            return entry->inode; // Found the inode
        }
        entry = get_next_directory_entry(entry);
    }
    
    return 0; // Not found
}

void inode_list_pop_front(struct EXT2InodeList *list) {
    if (list->head == NULL) return;

    struct EXT2InodeListNode *temp = list->head;
    list->head = temp->next;
    
    if (list->head == NULL) {
        list->tail = NULL;
    }
}

struct EXT2Inode* inode_list_front(struct EXT2InodeList *list) {
    if (list->head == NULL) return NULL;
    return list->head->inode;
}

void inode_list_push_back(struct EXT2InodeList *list, struct EXT2Inode *inode) {
    struct EXT2InodeListNode *new_node;
    memset(&new_node, 0, sizeof(struct EXT2InodeListNode));
    new_node->inode = inode;
    new_node->next = NULL;
    if (list->tail == NULL) {
        list->head = new_node;
        list->tail = new_node;
    } else {
        list->tail->next = new_node;
        list->tail = new_node;
    }
}