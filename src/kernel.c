#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include <stdbool.h>
#include "header/driver/vga.h"
#include "header/console/console.h"
#include "header/interrupt/idt.h"
#include "header/driver/keyboard.h"
#include "header/driver/disk.h"
#include "header/filesystem/ext2.h"
#include "header/stdlib/string.h" 

struct BlockBuffer block_buffer;

static void print_status_helper(const char* operation, int8_t status_code) {
    char status_str[20]; 
    console_putstring(operation);
    if (status_code == 0) {
        console_putstring("Success\n");
    } else {
        console_putstring("Failed (code: ");
        int temp_status_code = status_code; 
        int i = 0;
        if (temp_status_code < 0) {
            status_str[i++] = '-';
            temp_status_code = -temp_status_code;
        }
        
        if (temp_status_code == 0) {
            status_str[i++] = '0';
        } else {
            char temp_num_str[11]; // Buffer untuk angka sementara
            int j = 0;
            while (temp_status_code > 0) {
                temp_num_str[j++] = (temp_status_code % 10) + '0';
                temp_status_code /= 10;
            }
            // Salin terbalik ke status_str
            while (j > 0) {
                status_str[i++] = temp_num_str[--j];
            }
        }
        status_str[i] = '\0';
        console_putstring(status_str);
        console_putstring(")\n");
    }
}

void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    
    vga_set();
    vga_set_palette_color();
    console_init();
    
    initialize_filesystem_ext2();

    console_putstring("Welcome to the keOShanyalahmitOS\n");

    console_putstring("== File System Test Suite ==\n");

    // 1. Buat file di root (inode 1)
    struct EXT2DriverRequest req_file_root;
    req_file_root.parent_inode = 1; 
    req_file_root.is_directory = false;
    req_file_root.name = "readme.txt";
    req_file_root.name_len = 10; 
    // char file_content_readme[] = "Ini adalah isi dari readme.txt";
    // req_file_root.buffer_size = strlen(file_content_readme); 
    // req_file_root.buf = file_content_readme;
    int8_t status_file_root = write(&req_file_root);
    print_status_helper("1. Create 'readme.txt' in /: ", status_file_root);

    // 2. Buat direktori di root: /folderA
    struct EXT2DriverRequest req_mkdir_folderA;
    req_mkdir_folderA.parent_inode = 1; 
    req_mkdir_folderA.is_directory = true;
    req_mkdir_folderA.name = "folderA";
    req_mkdir_folderA.name_len = 7; 
    req_mkdir_folderA.buffer_size = 0;
    req_mkdir_folderA.buf = NULL;
    int8_t status_mkdir_folderA = write(&req_mkdir_folderA);
    print_status_helper("2. Create directory '/folderA': ", status_mkdir_folderA);
    
    // uint32_t inode_folderA = 3;
    // struct EXT2Inode harusnya_folderA;
    // read_inode(&harusnya_folderA, inode_folderA);
    // char* folderA_name = get_entry_name(&harusnya_folderA.i_block[0]);
    // if (status_mkdir_folderA == 0) {
    //     console_putstring("2. FolderA created successfully\n");
    //     console_putstring("FolderA inode: ");
    //     console_putstring(folderA_name);
    //     console_putstring("\n");
    // } else {
    //     console_putstring("2. Failed to create folderA\n");
    // }
    uint32_t inode_folderA = 0;
    if (status_mkdir_folderA == 0) {
        uint8_t root_dir_buffer[BLOCK_SIZE];
        struct EXT2Inode root_inode_info;
        // Pastikan read_inode dideklarasikan di ext2.h dan diimplementasikan di ext2.c
        // Tipe return value read_inode (int pada catatan compiler) harus diperiksa
        if(read_inode(&root_inode_info, 1) == 0) { // Asumsi 0 berarti sukses
            if (root_inode_info.i_blocks > 0 && root_inode_info.i_block[0] != 0) {
                read_blocks(root_dir_buffer, root_inode_info.i_block[0], 1); 
                struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)root_dir_buffer;
                uint16_t offset = 0;
                // Gunakan i_size dari inode direktori sebagai batas iterasi
                while(offset < root_inode_info.i_size && entry->inode != 0) { 
                    if (entry->rec_len == 0) break; // Safety break
                    char *entry_name = get_entry_name(entry);
                    if (entry->name_len == 7 && memcmp(entry_name, "folderA", 7) == 0) {
                        inode_folderA = entry->inode;
                        // (opsional: print inode_folderA)
                        break;
                    }
                    offset += entry->rec_len;
                    // Hindari membaca di luar buffer yang dialokasikan untuk direktori
                    if (offset >= root_inode_info.i_size || offset >= BLOCK_SIZE) break; 
                    entry = (struct EXT2DirectoryEntry *) (root_dir_buffer + offset);
                }
            }
        }
    }
    print_status_helper("   Find inode for '/folderA': ", inode_folderA);

    // 3. Buat file di dalam /folderA: /folderA/file1.txt
    if (inode_folderA != 0) {
        struct EXT2DriverRequest req_file_in_folderA;
        req_file_in_folderA.parent_inode = inode_folderA; 
        req_file_in_folderA.is_directory = false;
        req_file_in_folderA.name = "file1.txt";
        req_file_in_folderA.name_len = 9; 
        // char file_content_file1[] = "Isi dari file1 di dalam folderA.";
        // req_file_in_folderA.buffer_size = strlen(file_content_file1);
        // req_file_in_folderA.buf = file_content_file1;
        int8_t status_file_in_folderA = write(&req_file_in_folderA);
        print_status_helper("3. Create '/folderA/file1.txt': ", status_file_in_folderA);
    } else {
        console_putstring("3. Skip create '/folderA/file1.txt' (folderA not found/created)\n");
    }

    // Contoh untuk tes 4 (pembuatan folderB):
    uint32_t inode_folderB = 0; 
    if (inode_folderA != 0) {
        struct EXT2DriverRequest req_mkdir_folderB;
        req_mkdir_folderB.parent_inode = inode_folderA; 
        req_mkdir_folderB.is_directory = true;
        req_mkdir_folderB.name = "folderB";
        req_mkdir_folderB.name_len = 7; 
        req_mkdir_folderB.buffer_size = 0;
        req_mkdir_folderB.buf = NULL;
        int8_t status_mkdir_folderB = write(&req_mkdir_folderB);
        print_status_helper("4. Create directory '/folderA/folderB': ", status_mkdir_folderB);
        
        if (status_mkdir_folderB == 0) {
            // (Logika untuk menemukan inode_folderB, serupa dengan pencarian inode_folderA)
            uint8_t folderA_dir_buffer[BLOCK_SIZE];
            struct EXT2Inode folderA_inode_info;
            if(read_inode(&folderA_inode_info, inode_folderA) == 0) {
                if(folderA_inode_info.i_blocks > 0 && folderA_inode_info.i_block[0] != 0) {
                    read_blocks(folderA_dir_buffer, folderA_inode_info.i_block[0], 1);
                    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)folderA_dir_buffer;
                    uint16_t offset = 0;
                    while(offset < folderA_inode_info.i_size && entry->inode != 0) {
                         if (entry->rec_len == 0) break;
                        char *entry_name = get_entry_name(entry);
                        if (entry->name_len == 7 && memcmp(entry_name, "folderB", 7) == 0) {
                            inode_folderB = entry->inode;
                            break;
                        }
                        offset += entry->rec_len;
                        if (offset >= folderA_inode_info.i_size || offset >= BLOCK_SIZE) break;
                        entry = (struct EXT2DirectoryEntry *) (folderA_dir_buffer + offset);
                    }
                }
            }
        }
    } else {
        console_putstring("4. Skip create '/folderA/folderB' (folderA not found/created)\n");
    }
    
    // 5. Buat file di /folderA/folderB: /folderA/folderB/nested.dat
     if (inode_folderB != 0) {
        struct EXT2DriverRequest req_file_in_folderB;
        req_file_in_folderB.parent_inode = inode_folderB; 
        req_file_in_folderB.is_directory = false;
        req_file_in_folderB.name = "nested.dat";
        req_file_in_folderB.name_len = 10; 
        // char file_content_nested[] = "Data di dalam nested.dat";
        // req_file_in_folderB.buffer_size = strlen(file_content_nested);
        // req_file_in_folderB.buf = file_content_nested;
        int8_t status_file_in_folderB = write(&req_file_in_folderB);
        print_status_helper("5. Create '/folderA/folderB/nested.dat': ", status_file_in_folderB);
    } else {
        console_putstring("5. Skip create '/folderA/folderB/nested.dat' (folderB not found/created)\n");
    }
    return;

    console_putstring("\n-- Failure Tests --\n");

    struct EXT2DriverRequest req_file_root_duplicate;
    req_file_root_duplicate.parent_inode = 1; 
    req_file_root_duplicate.is_directory = false;
    req_file_root_duplicate.name = "readme.txt"; 
    req_file_root_duplicate.name_len = 10;
    req_file_root_duplicate.buffer_size = 0;
    req_file_root_duplicate.buf = NULL;
    int8_t status_file_root_dup = write(&req_file_root_duplicate);
    print_status_helper("6. Create duplicate 'readme.txt' in /: ", status_file_root_dup);

    struct EXT2DriverRequest req_mkdir_folderA_dup;
    req_mkdir_folderA_dup.parent_inode = 1; 
    req_mkdir_folderA_dup.is_directory = true;
    req_mkdir_folderA_dup.name = "folderA"; 
    req_mkdir_folderA_dup.name_len = 7;
    req_mkdir_folderA_dup.buffer_size = 0;
    req_mkdir_folderA_dup.buf = NULL;
    int8_t status_mkdir_folderA_dup = write(&req_mkdir_folderA_dup);
    print_status_helper("7. Create duplicate directory '/folderA': ", status_mkdir_folderA_dup);

    struct EXT2DriverRequest req_file_invalid_parent;
    req_file_invalid_parent.parent_inode = 999; 
    req_file_invalid_parent.is_directory = false;
    req_file_invalid_parent.name = "ghost.txt";
    req_file_invalid_parent.name_len = 9;
    req_file_invalid_parent.buffer_size = 0;
    req_file_invalid_parent.buf = NULL;
    int8_t status_file_invalid_parent = write(&req_file_invalid_parent);
    print_status_helper("8. Create file in non-existent parent (inode 999): ", status_file_invalid_parent); 
    
    uint32_t inode_readme = 0;
    uint8_t root_dir_buffer_for_readme[BLOCK_SIZE];
    struct EXT2Inode root_inode_info_for_readme;
    if (read_inode(&root_inode_info_for_readme, 1) == 0) {
        if (root_inode_info_for_readme.i_blocks > 0 && root_inode_info_for_readme.i_block[0] != 0) {
            read_blocks(root_dir_buffer_for_readme, root_inode_info_for_readme.i_block[0], 1); 
            struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)root_dir_buffer_for_readme;
            uint16_t offset = 0;
            while(offset < root_inode_info_for_readme.i_size && entry->inode != 0) {
                if (entry->rec_len == 0) break;
                char *entry_name = get_entry_name(entry);
                if (entry->name_len == 10 && memcmp(entry_name, "readme.txt", 10) == 0) {
                    inode_readme = entry->inode;
                    break;
                }
                offset += entry->rec_len;
                if (offset >= root_inode_info_for_readme.i_size || offset >= BLOCK_SIZE) break;
                entry = (struct EXT2DirectoryEntry *) (root_dir_buffer_for_readme + offset);
            }
        }
    }
    
    if (inode_readme != 0) {
        struct EXT2DriverRequest req_file_parent_is_file; 
        req_file_parent_is_file.parent_inode = inode_readme; 
        req_file_parent_is_file.is_directory = false;
        req_file_parent_is_file.name = "subfile.txt"; 
        req_file_parent_is_file.name_len = 11;        
        req_file_parent_is_file.buffer_size = 0;
        req_file_parent_is_file.buf = NULL;
        int8_t status_file_parent_is_file = write(&req_file_parent_is_file);
        print_status_helper("9. Create file in file-parent ('readme.txt'): ", status_file_parent_is_file);
    } else {
        console_putstring("9. Skip test: could not find inode for 'readme.txt'\n");
    }


    console_putstring("\n== Test Suite Finished ==\n");

   
    keyboard_state_activate();
    char input_buffer[KEYBOARD_BUFFER_SIZE];
    
    console_putstring("\n>");
    
    while (true) {
        if (get_keyboard_buffer(input_buffer, KEYBOARD_BUFFER_SIZE)) {
            console_putstring(input_buffer);
            console_putchar('\n');
            console_putstring(">");
        }
    }
}