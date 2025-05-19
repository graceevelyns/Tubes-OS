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
#include "header/command/command.h"

struct BlockBuffer block_buffer;
#define MAX_INPUT_TOKENS 10
#define MAX_TOKEN_LENGTH 128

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

// Helper untuk mencari inode berdasarkan nama dalam sebuah direktori
// Mengembalikan nomor inode jika ditemukan, atau 0 jika tidak ditemukan
static uint32_t find_inode_by_name(uint32_t parent_inode_num, const char* name, uint8_t name_len) {
    struct EXT2Inode parent_inode_info;
    if (read_inode(&parent_inode_info, parent_inode_num) != 0) {
        console_putstring("Error reading parent inode in find_inode_by_name\n");
        return 0; // Gagal membaca inode parent
    }

    if (!(parent_inode_info.i_mode & EXT2_S_IFDIR)) {
        console_putstring("Parent is not a directory in find_inode_by_name\n");
        return 0; // Parent bukan direktori
    }

    if (parent_inode_info.i_blocks == 0 || parent_inode_info.i_block[0] == 0) {
        console_putstring("Parent directory has no data blocks\n");
        return 0; // Direktori parent tidak punya blok data
    }

    uint8_t dir_buffer[BLOCK_SIZE];
    // Asumsi direktori kecil, hanya menggunakan blok pertama
    read_blocks(dir_buffer, parent_inode_info.i_block[0], 1);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    uint16_t offset = 0;

    while (offset < parent_inode_info.i_size && entry->inode != 0) {
        if (entry->rec_len == 0) { // Entri tidak valid / akhir dari entri yang padat
            console_putstring("Warning: zero rec_len encountered in directory\n");
            break;
        }
        char *entry_name_ptr = get_entry_name(entry); // Fungsi ini dari ext2.c
        if (entry->name_len == name_len && memcmp(entry_name_ptr, name, name_len) == 0) {
            return entry->inode; // Ditemukan
        }
        offset += entry->rec_len;
        if (offset >= parent_inode_info.i_size || offset >= BLOCK_SIZE) break; // Batas buffer atau ukuran direktori
        entry = (struct EXT2DirectoryEntry *) (dir_buffer + offset);
    }
    return 0; // Tidak ditemukan
}

int parse_input(char *input, char *tokens[], int max_tokens) {
    int count = 0;
    // char *current_token = input;
    bool in_token = false;

    while (*input != '\0' && count < max_tokens) {
        if (*input == ' ' || *input == '\t' || *input == '\n' || *input == '\r') {
            if (in_token) {
                *input = '\0'; // Akhiri token saat ini
                in_token = false;
            }
        } else {
            if (!in_token) {
                tokens[count++] = input;
                in_token = true;
            }
        }
        input++;
    }
    if (in_token && count < max_tokens) { // Untuk token terakhir jika tidak diakhiri spasi
         // tokens[count++] sudah diisi saat in_token jadi true
    }
    
    // Jika token terakhir tidak diakhiri oleh null karena akhir string
    // dan tidak ada spasi setelahnya, tokens[count-1] sudah menunjuk ke awal token terakhir.
    // pastikan loop di atas mengakhiri token terakhir dengan benar
    // atau string input sudah null-terminated.

    if (count > 0 && in_token && *(input-1) != '\0' && *(input-1) != ' ' && *(input-1) != '\t') {
        // Ini berarti token terakhir tidak diakhiri oleh spasi, dan loop berhenti karena *input == '\0'
        // Tidak perlu *input = '\0' karena sudah di akhir string.
    }


    return count;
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
    init_cwd(1);

    console_putstring("Welcome to the keOShanyalahmitOS\n");

    console_putstring("== File System Test Suite ==\n");

    // --- CREATE Operations ---
    console_putstring("\n-- CREATE Operations --\n");
    // 1. Buat file di root (inode 1): /readme.txt
    struct EXT2DriverRequest req_file_root;
    req_file_root.parent_inode = 1; 
    req_file_root.is_directory = false;
    req_file_root.name = "readme.txt";
    req_file_root.name_len = strlen(req_file_root.name); 
    char file_content_readme[] = "Ini adalah isi dari readme.txt";
    req_file_root.buffer_size = strlen(file_content_readme); 
    req_file_root.buf = file_content_readme;
    int8_t status_file_root = write(&req_file_root);
    (void)status_file_root; // Menghindari peringatan unused variable
    // print_status_helper("1. Create '/readme.txt': ", status_file_root);

    // 2. Buat direktori di root: /folderA
    struct EXT2DriverRequest req_mkdir_folderA;
    req_mkdir_folderA.parent_inode = 1; 
    req_mkdir_folderA.is_directory = true;
    req_mkdir_folderA.name = "foldera";
    req_mkdir_folderA.name_len = strlen(req_mkdir_folderA.name); 
    req_mkdir_folderA.buffer_size = 0; // Untuk direktori, buffer_size = 0
    req_mkdir_folderA.buf = NULL;
    int8_t status_mkdir_folderA = write(&req_mkdir_folderA);
    // print_status_helper("2. Create directory '/folderA': ", status_mkdir_folderA);
    
    uint32_t inode_folderA = 0;
    if (status_mkdir_folderA == 0) {
        inode_folderA = find_inode_by_name(1, "foldera", strlen("foldera"));
    }
    // print_status_helper("   Find inode for '/folderA': ", inode_folderA != 0 ? 0 : -1);


    // 3. Buat file di dalam /folderA: /folderA/file1.txt
    uint32_t inode_file1_in_folderA = 0;
    if (inode_folderA != 0) {
        struct EXT2DriverRequest req_file_in_folderA;
        req_file_in_folderA.parent_inode = inode_folderA; 
        req_file_in_folderA.is_directory = false;
        req_file_in_folderA.name = "file1.txt";
        req_file_in_folderA.name_len = strlen(req_file_in_folderA.name); 
        char file_content_file1[] = "Isi dari file1 di dalam folderA.";
        req_file_in_folderA.buffer_size = strlen(file_content_file1);
        req_file_in_folderA.buf = file_content_file1;
        int8_t status_file_in_folderA = write(&req_file_in_folderA);
        // print_status_helper("3. Create '/folderA/file1.txt': ", status_file_in_folderA);
        if (status_file_in_folderA == 0) {
            inode_file1_in_folderA = find_inode_by_name(inode_folderA, "file1.txt", strlen("file1.txt"));
        }
    } else {
        console_putstring("3. Skip create '/folderA/file1.txt' (folderA not found/created)\n");
    }
    // print_status_helper("   Find inode for '/folderA/file1.txt': ", inode_file1_in_folderA != 0 ? 0 : -1);

    // 4. Buat direktori di /folderA: /folderA/folderB
    uint32_t inode_folderB = 0; 
    if (inode_folderA != 0) {
        struct EXT2DriverRequest req_mkdir_folderB;
        req_mkdir_folderB.parent_inode = inode_folderA; 
        req_mkdir_folderB.is_directory = true;
        req_mkdir_folderB.name = "folderb";
        req_mkdir_folderB.name_len = strlen(req_mkdir_folderB.name); 
        req_mkdir_folderB.buffer_size = 0;
        req_mkdir_folderB.buf = NULL;
        int8_t status_mkdir_folderB = write(&req_mkdir_folderB);
        // print_status_helper("4. Create directory '/folderA/folderB': ", status_mkdir_folderB);
        if (status_mkdir_folderB == 0) {
            inode_folderB = find_inode_by_name(inode_folderA, "folderb", strlen("folderb"));
        }
    } else {
        console_putstring("4. Skip create '/folderA/folderB' (folderA not found/created)\n");
    }
    // print_status_helper("   Find inode for '/folderA/folderB': ", inode_folderB != 0 ? 0 : -1);
    
    // 5. Buat file di /folderA/folderB: /folderA/folderB/nested.dat
    uint32_t inode_nested_dat = 0;
    if (inode_folderB != 0) {
        struct EXT2DriverRequest req_file_in_folderB;
        req_file_in_folderB.parent_inode = inode_folderB; 
        req_file_in_folderB.is_directory = false;
        req_file_in_folderB.name = "nested.dat";
        req_file_in_folderB.name_len = strlen(req_file_in_folderB.name); 
        char file_content_nested[] = "Data di dalam nested.dat";
        req_file_in_folderB.buffer_size = strlen(file_content_nested);
        req_file_in_folderB.buf = file_content_nested;
        int8_t status_file_in_folderB = write(&req_file_in_folderB);
        // print_status_helper("5. Create '/folderA/folderB/nested.dat': ", status_file_in_folderB);
         if (status_file_in_folderB == 0) {
            inode_nested_dat = find_inode_by_name(inode_folderB, "nested.dat", strlen("nested.dat"));
        }
    } else {
        console_putstring("5. Skip create '/folderA/folderB/nested.dat' (folderB not found/created)\n");
    }
    // print_status_helper("   Find inode for '/folderA/folderB/nested.dat': ", inode_nested_dat != 0 ? 0 : -1);


    // --- READ Operations ---
    console_putstring("\n-- READ Operations --\n");
    // 6. Baca file /readme.txt
    uint32_t inode_readme_to_read = find_inode_by_name(1, "readme.txt", strlen("readme.txt"));
    if (inode_readme_to_read != 0) {
        struct EXT2DriverRequest req_read_readme;
        req_read_readme.parent_inode = 1; // Parent adalah root
        req_read_readme.name = "readme.txt";
        req_read_readme.name_len = strlen(req_read_readme.name);
        char readme_buffer[100]; // Pastikan buffer cukup besar
        memset(readme_buffer, 0, sizeof(readme_buffer));
        req_read_readme.buffer_size = sizeof(readme_buffer) - 1;
        req_read_readme.buf = readme_buffer;
        // req_read_readme.is_directory tidak digunakan oleh fungsi read file

        int8_t status_read_readme = read(req_read_readme);
        print_status_helper("6. Read '/readme.txt': ", status_read_readme);
        if (status_read_readme == 0) {
            console_putstring("   Content: \"");
            console_putstring(readme_buffer);
            console_putstring("\"\n");
            if (memcmp(readme_buffer, file_content_readme, strlen(file_content_readme)) == 0) {
                console_putstring("   Content VERIFIED\n");
            } else {
                console_putstring("   Content MISMATCH\n");
            }
        }
    } else {
        console_putstring("6. Skip read '/readme.txt' (not found)\n");
    }

    // 7. Baca file /folderA/file1.txt
    if (inode_file1_in_folderA != 0 && inode_folderA != 0) {
        struct EXT2DriverRequest req_read_file1;
        req_read_file1.parent_inode = inode_folderA;
        req_read_file1.name = "file1.txt";
        req_read_file1.name_len = strlen(req_read_file1.name);
        char file1_buffer[100];
        memset(file1_buffer, 0, sizeof(file1_buffer));
        req_read_file1.buffer_size = sizeof(file1_buffer) - 1;
        req_read_file1.buf = file1_buffer;

        int8_t status_read_file1 = read(req_read_file1);
        print_status_helper("7. Read '/folderA/file1.txt': ", status_read_file1);
        if (status_read_file1 == 0) {
            console_putstring("   Content: \"");
            console_putstring(file1_buffer);
            console_putstring("\"\n");
            // Verifikasi konten jika Anda menyimpan konten asli file1.txt
            char original_file1_content[] = "Isi dari file1 di dalam folderA.";
             if (memcmp(file1_buffer, original_file1_content, strlen(original_file1_content)) == 0) {
                console_putstring("   Content VERIFIED\n");
            } else {
                console_putstring("   Content MISMATCH\n");
            }
        }
    } else {
        console_putstring("7. Skip read '/folderA/file1.txt' (not found or parent not found)\n");
    }

    // --- EDIT (Overwrite) Operations ---
    console_putstring("\n-- EDIT (Overwrite) Operations --\n");
    // 8. Edit file /readme.txt (menulis ulang dengan konten baru)
    if (inode_readme_to_read != 0) { // Menggunakan inode_readme_to_read dari tes baca
        struct EXT2DriverRequest req_edit_readme;
        req_edit_readme.parent_inode = 1;
        req_edit_readme.is_directory = false; // Penting untuk operasi tulis file
        req_edit_readme.name = "readme.txt";
        req_edit_readme.name_len = strlen(req_edit_readme.name);
        // kurang lebih batas maksimum buffer di sini untuk compile, tapi udah bisa write file sebesar ini untuk alokasi beberapa block
        char new_readme_content[] = 
            "Konten readme.txt telah diubah. "
            // "Lorem ipsum dolor sit amet, consectetur adipiscing elit. "
            // "Sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. "
            // "Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. "
            // "Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. "
            // "Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum. "
            // "Vivamus sagittis lacus vel augue laoreet rutrum faucibus dolor auctor. "
            // "Integer posuere erat a ante venenatis dapibus posuere velit aliquet. "
            // "Morbi leo risus, porta ac consectetur ac, vestibulum at eros. "
            // "Maecenas sed diam eget risus varius blandit sit amet non magna. "
            // "Nullam quis risus eget urna mollis ornare vel eu leo. "
            // "Donec ullamcorper nulla non metus auctor fringilla. "
            // "Cras justo odio, dapibus ac facilisis in, egestas eget quam. "
            // "Curabitur blandit tempus porttitor. "
            // "Etiam porta sem malesuada magna mollis euismod. "
            // "Aenean lacinia bibendum nulla sed consectetur. "
            // "Praesent commodo cursus magna, vel scelerisque nisl consectetur et. "
            // "Sed posuere consectetur est at lobortis. "
            // "Morbi leo risus, porta ac consectetur ac, vestibulum at eros. "
            // "Vestibulum id ligula porta felis euismod semper. "
            // "Fusce dapibus, tellus ac cursus commodo, tortor mauris condimentum nibh, ut fermentum massa justo sit amet risus. "
            // "Aenean eu leo quam. m venenatis vestibulum. "
            // "Nulla vitae elit libero, a pharetra augue. "
            // "Integer posuere erat a ante venenatis dapibus posuere velit aliquet. "
            // "Maecenas faucibus mollis interdum. "
            // "Donec sed odio dui. "
            // "Morbi leo risus, porta ac consectetur ac, vestibulum at eros. "
            // "Vestibulum id ligula porta felis euismod semper. "
            // "Fusce dapibus, tellus ac cursus commodo, tortor mauris condimentum nibh, ut fermentum massa justo sit amet risus. "
            // "Aenean eu leo quam. Pellentesque ornare sem lacinia quam venenatis vestibulum. "
            // "Nulla vitae elit libero, a pharetra augue. "
            // "Integer posuere erat a ante venenatis dapibus posuere velit aliquet. "
            // "Maecenas faucibus mollis interdum. "
            // "Donec sed odio dui. "
            // "Morbi leo risus, porta ac consectetur ac, vestibulum at eros. "
            // "Vestibulum id ligula porta felis euismod semper. "
            "Fusce dapibus, tellus ac cursus commodo, tortor mauris condimentum nibh, ut fermentum massa justo sit amet risus. ";
        req_edit_readme.buffer_size = strlen(new_readme_content);
        req_edit_readme.buf = new_readme_content;

        int8_t status_edit_readme = write(&req_edit_readme);
        // print_status_helper("8. Edit (overwrite) '/readme.txt': ", status_edit_readme);

        // Verifikasi dengan membaca kembali
        if (status_edit_readme == 0) {
            char verify_readme_buffer[100];
            memset(verify_readme_buffer, 0, sizeof(verify_readme_buffer));
            req_edit_readme.buffer_size = sizeof(verify_readme_buffer) -1; // Gunakan ukuran buffer untuk baca
            req_edit_readme.buf = verify_readme_buffer; // Arahkan ke buffer baru
            
            int8_t status_verify_read = read(req_edit_readme); // Gunakan req_edit_readme karena field name, dll sama
            if (status_verify_read == 0) {
                console_putstring("   Read after edit: \"");
                console_putstring(verify_readme_buffer);
                console_putstring("\"\n");
                if (memcmp(verify_readme_buffer, new_readme_content, strlen(new_readme_content)) == 0) {
                    console_putstring("   Edit VERIFIED\n");
                } else {
                    console_putstring("   Edit FAILED verification\n");
                }
            } else {
                // print_status_helper("   Failed to read after edit: ", status_verify_read);
            }
        }
    } else {
        console_putstring("8. Skip edit '/readme.txt' (not found)\n");
    }

    // --- DELETE Operations ---
    console_putstring("\n-- DELETE Operations --\n");
    // 9. Hapus file /folderA/folderB/nested.dat
    if (inode_nested_dat != 0 && inode_folderB != 0) {
        struct EXT2DriverRequest req_delete_nested;
        req_delete_nested.parent_inode = inode_folderB;
        req_delete_nested.name = "nested.dat";
        req_delete_nested.name_len = strlen(req_delete_nested.name);
        req_delete_nested.is_directory = false; // Menghapus file

        int8_t status_delete_nested = delete(req_delete_nested);
        // print_status_helper("9. Delete file '/folderA/folderB/nested.dat': ", status_delete_nested);

        // Verifikasi: coba baca kembali, seharusnya gagal (not found)
        if (status_delete_nested == 0) {
            char dummy_buffer[10]; // Buffer kecil untuk tes baca
            req_delete_nested.buffer_size = sizeof(dummy_buffer) -1;
            req_delete_nested.buf = dummy_buffer;
            int8_t status_read_after_delete = read(req_delete_nested); // Coba baca file yg dihapus
            // Kode '3' dari fungsi 'read' adalah "not found"
            // print_status_helper("   Attempt to read deleted '/folderA/folderB/nested.dat': ", status_read_after_delete);
            if (status_read_after_delete != 0) {
                 console_putstring("   Delete VERIFIED (file not found after delete)\n");
            } else {
                 console_putstring("   Delete FAILED verification (file still readable or other error)\n");
            }
        }
    } else {
        console_putstring("9. Skip delete '/folderA/folderB/nested.dat' (not found or parent not found)\n");
    }

    // 10. Hapus direktori kosong /folderA/folderB
    if (inode_folderB != 0 && inode_folderA !=0) { // Pastikan folderB memang ada
        struct EXT2DriverRequest req_delete_folderB;
        req_delete_folderB.parent_inode = inode_folderA;
        req_delete_folderB.name = "folderb";
        req_delete_folderB.name_len = strlen(req_delete_folderB.name);
        req_delete_folderB.is_directory = true; // Menghapus direktori

        // Sebelumnya, nested.dat sudah dihapus, jadi folderB seharusnya kosong
        int8_t status_delete_folderB = delete(req_delete_folderB);
        // print_status_helper("10. Delete directory '/folderA/folderB': ", status_delete_folderB);
        
        // Verifikasi: coba cari inode folderB lagi, seharusnya tidak ada
        if (status_delete_folderB == 0) {
            uint32_t verify_inode_folderB = find_inode_by_name(inode_folderA, "folderb", strlen("folderb"));
            if (verify_inode_folderB == 0) {
            console_putstring("   Delete VERIFIED (directory not found after delete)\n");
            } else {
            console_putstring("   Delete FAILED verification (directory still exists)\n");
            }
        } else if (status_delete_folderB == 1) {
            console_putstring("   Delete FAILED: entry not found\n");
        } else if (status_delete_folderB == 2) {
            console_putstring("   Delete FAILED: folder not empty\n");
        } else if (status_delete_folderB == -1) {
            console_putstring("   Delete FAILED: other error\n");
        }
    } else {
         console_putstring("10. Skip delete '/foldera/folderb' (not found or parent not found)\n");
    }
    
    // 11. Coba Hapus direktori tidak kosong /folderA (seharusnya gagal karena masih ada file1.txt)
    if (inode_folderA != 0) {
        struct EXT2DriverRequest req_delete_folderA_nonempty;
        req_delete_folderA_nonempty.parent_inode = 1; // Parent adalah root
        req_delete_folderA_nonempty.name = "foldera";
        req_delete_folderA_nonempty.name_len = strlen(req_delete_folderA_nonempty.name);
        req_delete_folderA_nonempty.is_directory = true;

        int8_t status_delete_folderA_nonempty = delete(req_delete_folderA_nonempty);
        // Kode '2' dari fungsi 'delete' adalah "folder is not empty"
        // print_status_helper("11. Attempt to delete non-empty directory '/folderA': ", status_delete_folderA_nonempty);
        if (status_delete_folderA_nonempty == 2) {
             console_putstring("   Test VERIFIED (correctly failed to delete non-empty dir)\n");
        } else {
             console_putstring("   Test FAILED (unexpected status for non-empty dir delete)\n");
        }
    } else {
        console_putstring("11. Skip delete non-empty '/folderA' (not found)\n");
    }

    // --- Failure Tests (yang sudah ada sebelumnya) ---
    console_putstring("\n-- Original Failure Tests --\n");

    struct EXT2DriverRequest req_file_root_duplicate;
    req_file_root_duplicate.parent_inode = 1; 
    req_file_root_duplicate.is_directory = false;
    req_file_root_duplicate.name = "readme.txt"; 
    req_file_root_duplicate.name_len = strlen(req_file_root_duplicate.name);
    req_file_root_duplicate.buffer_size = 0; // Tidak ada konten untuk file duplikat ini
    req_file_root_duplicate.buf = NULL;
    int8_t status_file_root_dup = write(&req_file_root_duplicate);
    (void)status_file_root_dup; // Menghindari peringatan unused variable
    // print_status_helper("12. Create duplicate 'readme.txt' in /: ", status_file_root_dup);

    struct EXT2DriverRequest req_mkdir_folderA_dup;
    req_mkdir_folderA_dup.parent_inode = 1; 
    req_mkdir_folderA_dup.is_directory = true;
    req_mkdir_folderA_dup.name = "foldera"; 
    req_mkdir_folderA_dup.name_len = strlen(req_mkdir_folderA_dup.name);
    req_mkdir_folderA_dup.buffer_size = 0;
    req_mkdir_folderA_dup.buf = NULL;
    int8_t status_mkdir_folderA_dup = write(&req_mkdir_folderA_dup);
    (void)status_mkdir_folderA_dup; // Menghindari peringatan unused variable
    // print_status_helper("13. Create duplicate directory '/folderA': ", status_mkdir_folderA_dup);

    struct EXT2DriverRequest req_file_invalid_parent;
    req_file_invalid_parent.parent_inode = 999; // Inode yang tidak mungkin ada
    req_file_invalid_parent.is_directory = false;
    req_file_invalid_parent.name = "ghost.txt";
    req_file_invalid_parent.name_len = strlen(req_file_invalid_parent.name);
    req_file_invalid_parent.buffer_size = 0;
    req_file_invalid_parent.buf = NULL;
    int8_t status_file_invalid_parent = write(&req_file_invalid_parent);
    (void)status_file_invalid_parent; // Menghindari peringatan unused variable
    // print_status_helper("14. Create file in non-existent parent (inode 999): ", status_file_invalid_parent); 
    
    // Tes membuat file di dalam file lain (parent_is_file)
    uint32_t inode_readme_for_parent_test = find_inode_by_name(1, "readme.txt", strlen("readme.txt"));
    if (inode_readme_for_parent_test != 0) {
        struct EXT2DriverRequest req_file_parent_is_file; 
        req_file_parent_is_file.parent_inode = inode_readme_for_parent_test; 
        req_file_parent_is_file.is_directory = false;
        req_file_parent_is_file.name = "subfile.txt"; 
        req_file_parent_is_file.name_len = strlen(req_file_parent_is_file.name);        
        req_file_parent_is_file.buffer_size = 0;
        req_file_parent_is_file.buf = NULL;
        int8_t status_file_parent_is_file = write(&req_file_parent_is_file);
        (void)status_file_parent_is_file; // Menghindari peringatan unused variable
        // print_status_helper("15. Create file in file-parent ('readme.txt'): ", status_file_parent_is_file);
    } else {
        console_putstring("15. Skip test: could not find inode for 'readme.txt' to use as parent\n");
    }

    console_putstring("\n== Test Suite Finished ==\n");
   
    hello_world();
    
    keyboard_state_activate();
    char input_buffer[KEYBOARD_BUFFER_SIZE];
    char *tokens[MAX_INPUT_TOKENS];
    int token_count;
    
    console_putstring("\n/>");
    
    while (true) {
        if (get_keyboard_buffer(input_buffer, KEYBOARD_BUFFER_SIZE)) {
            // Hapus newline di akhir input_buffer jika ada (dari Enter)
            int len = strlen(input_buffer);
            if (len > 0 && (input_buffer[len-1] == '\n' || input_buffer[len-1] == '\r')) {
                input_buffer[len-1] = '\0';
                 if (len > 1 && (input_buffer[len-2] == '\r' || input_buffer[len-2] == '\n')) { // Handle CRLF
                    input_buffer[len-2] = '\0';
                }
            }
            
            if (strlen(input_buffer) == 0) { // Input kosong, tampilkan prompt lagi
                console_putstring(cwd_state.current_path);
                console_putstring("> ");
                continue;
            }

            token_count = parse_input(input_buffer, tokens, MAX_INPUT_TOKENS);

            if (token_count > 0) {
                const char *command = tokens[0];
                // console_putstring("Command: ["); console_putstring(command); console_putstring("]\n");
                // for(int i=1; i < token_count; i++) {
                //    console_putstring("Arg"); console_putchar(i+'0'); console_putstring(": ["); console_putstring(tokens[i]); console_putstring("]\n");
                // }


                if (strcmp(command, "cd", strlen("cd")) == 0 && strlen(command) == strlen("cd")) {
                    if (token_count > 1) {
                        cmd_cd(tokens[1]);
                    } else {
                        console_putstring("cd: missing operand\n");
                        // Atau implementasikan `cd` tanpa argumen ke home (jika ada konsep home)
                        // Untuk sekarang, anggap butuh argumen.
                    }
                } else if (strcmp(command, "ls", strlen("ls")) == 0 && strlen(command) == strlen("ls")) {
                    // `ls` bisa menerima path sebagai argumen, tapi implementasi `cmd_ls` saat ini
                    // hanya menampilkan isi CWD. Perlu modifikasi `cmd_ls` jika ingin `ls <path>`.
                    cmd_ls();
                } else if (strcmp(command, "mkdir", strlen("mkdir")) == 0 && strlen(command) == strlen("mkdir")) {
                    if (token_count > 1) {
                        cmd_mkdir(tokens[1]);
                    } else {
                        console_putstring("mkdir: missing operand\n");
                    }
                } else if (strcmp(command, "cat", strlen("cat")) == 0 && strlen(command) == strlen("cat")) {
                    if (token_count > 1) {
                        cmd_cat(tokens[1]);
                    } else {
                        console_putstring("cat: missing operand\n");
                    }
                } else if (strcmp(command, "cp", strlen("cp")) == 0 && strlen(command) == strlen("cp")) {
                    if (token_count > 2) {
                        cmd_cp(tokens[1], tokens[2]);
                    } else {
                        console_putstring("cp: missing file operand\n");
                    }
                } else if (strcmp(command, "rm", strlen("rm")) == 0 && strlen(command) == strlen("rm")) {
                    if (token_count > 1) {
                        cmd_rm(tokens[1]);
                    } else {
                        console_putstring("rm: missing operand\n");
                    }
                } else if (strcmp(command, "mv", strlen("mv")) == 0 && strlen(command) == strlen("mv")) {
                    if (token_count > 2) {
                        cmd_mv(tokens[1], tokens[2]);
                    } else {
                        console_putstring("mv: missing file operand\n");
                    }
                // } else if (strcmp(command, "find", strlen("find")) == 0 && strlen(command) == strlen("find")) {
                //     if (token_count > 1) {
                //         cmd_find(tokens[1]);
                //     } else {
                //         console_putstring("find: missing operand (filename)\n");
                //     }
                } else if (strcmp(command, "clear", strlen("clear")) == 0 || strcmp(command, "cls", strlen("cls")) == 0 ) {
                     if (strlen(command) == strlen("clear") || strlen(command) == strlen("cls")) {
                        console_clear();
                     } else {
                        console_putstring("Perintah tidak dikenal: ");
                        console_putstring(command);
                        console_putchar('\n');
                     }
                }
                // Tambahkan perintah lain di sini (misalnya, `hello` jika masih mau)
                // else if (strcmp(command, "hello", 5) == 0) {
                //    hello_world();
                // }
                else {
                    console_putstring("Perintah tidak dikenal: ");
                    console_putstring(command);
                    console_putchar('\n');
                }
            }
            
            console_putstring(cwd_state.current_path); // Tampilkan CWD di prompt
            console_putstring("> ");
        }
        // Tambahkan yield atau HLT di sini jika OS Anda mendukung multitasking/idle
        // __asm__("hlt"); 
    }
}