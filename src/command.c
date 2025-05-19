#include "header/command/command.h"
#include "header/console/console.h"


CurrentDirectoryState cwd_state;
uint8_t temp_block_buffer[BLOCK_SIZE];
struct EXT2Inode temp_inode_object;

// --- Implementasi Fungsi Helper ---

void init_cwd(uint32_t root_inode) {
    cwd_state.current_inode = root_inode;
    strncpy("/", cwd_state.current_path, PATH_MAX -1);
    cwd_state.current_path[PATH_MAX-1] = '\0';
}

void hello_world() {
    console_putstring("Hello, World!\n");
}

bool parse_path_basename(const char *full_path, char *parent_path_buf, char *name_buf) {
    if (!full_path || !parent_path_buf || !name_buf) return false;
    parent_path_buf[0] = '\0';
    name_buf[0] = '\0';

    int len = strlen(full_path);
    if (len == 0) return false;

    char path_copy[PATH_MAX];
    strncpy(full_path, path_copy, PATH_MAX - 1);
    path_copy[PATH_MAX-1] = '\0';

    while (len > 1 && path_copy[len - 1] == '/') {
        path_copy[len - 1] = '\0';
        len--;
    }

    if (strcmp(path_copy, "/", 2) == 0) {
        strncpy("/", parent_path_buf, PATH_MAX-1);
        strncpy(".", name_buf, FILENAME_MAX-1);
        parent_path_buf[PATH_MAX-1] = '\0';
        name_buf[FILENAME_MAX-1] = '\0';
        return true;
    }

    int last_slash_idx = -1;
    for (int i = len - 1; i >= 0; --i) {
        if (path_copy[i] == '/') {
            last_slash_idx = i;
            break;
        }
    }

    if (last_slash_idx == -1) {
        strncpy(".", parent_path_buf, PATH_MAX-1);
        strncpy(path_copy, name_buf, FILENAME_MAX-1);
    } else {
        int name_len_val = len - (last_slash_idx + 1);
        if (name_len_val > 0) {
             strncpy(path_copy + last_slash_idx + 1, name_buf, (name_len_val >= FILENAME_MAX) ? FILENAME_MAX-1 : name_len_val);
             name_buf[(name_len_val >= FILENAME_MAX) ? FILENAME_MAX-1 : name_len_val] = '\0';
        } else {
             name_buf[0] = '\0';
        }

        if (last_slash_idx == 0) {
            strncpy("/", parent_path_buf, PATH_MAX-1);
        } else {
            path_copy[last_slash_idx] = '\0';
            strncpy(path_copy, parent_path_buf, PATH_MAX-1);
        }
    }
    parent_path_buf[PATH_MAX-1] = '\0';
    name_buf[FILENAME_MAX-1] = '\0';
    return true;
}

bool get_inode_from_path(const char *path_str, uint32_t base_inode_for_relative,
                         uint32_t *result_inode, bool *is_dir, char *out_final_name_component) {
    if (!path_str || !result_inode || !is_dir) return false;
    if (out_final_name_component) out_final_name_component[0] = '\0';

    char path_to_process[PATH_MAX];
    strncpy(path_str, path_to_process, PATH_MAX - 1);
    path_to_process[PATH_MAX - 1] = '\0';

    uint32_t current_processing_inode;
    char *p_iterator = path_to_process;

    if (path_to_process[0] == '/') {
        current_processing_inode = EXT2_ROOT_INO;
        p_iterator++;
        if (*p_iterator == '\0') {
            if (read_inode(&temp_inode_object, current_processing_inode) != 0) return false;
            *result_inode = current_processing_inode;
            *is_dir = (temp_inode_object.i_mode & EXT2_S_IFDIR) != 0;
            if (out_final_name_component) strncpy(".", out_final_name_component, FILENAME_MAX-1);
            return true;
        }
    } else {
        current_processing_inode = base_inode_for_relative;
    }

    char token_buffer[FILENAME_MAX];
    char last_successfully_processed_token[FILENAME_MAX] = ".";

    while (*p_iterator != '\0') {
        while (*p_iterator == '/') {
            p_iterator++;
        }
        if (*p_iterator == '\0') break;

        int token_len = 0;
        while (*p_iterator != '\0' && *p_iterator != '/') {
            if (token_len < FILENAME_MAX - 1) {
                token_buffer[token_len++] = *p_iterator;
            }
            p_iterator++;
        }
        token_buffer[token_len] = '\0';

        if (token_len == 0) continue;

        strncpy(token_buffer, last_successfully_processed_token, FILENAME_MAX-1);
        last_successfully_processed_token[FILENAME_MAX-1] = '\0';

        if (read_inode(&temp_inode_object, current_processing_inode) != 0) return false;
        if (!(temp_inode_object.i_mode & EXT2_S_IFDIR)) return false;

        bool found_token_in_dir = false;
        if (strcmp(token_buffer, ".", 2) == 0) {
            found_token_in_dir = true;
        } else if (strcmp(token_buffer, "..", 3) == 0) {
            if ((temp_inode_object.i_blocks == 0 || temp_inode_object.i_block[0] == 0) && current_processing_inode != EXT2_ROOT_INO) {
                 return false;
            }
            if(temp_inode_object.i_blocks > 0 && temp_inode_object.i_block[0] != 0){
                read_blocks(temp_block_buffer, temp_inode_object.i_block[0], 1);
                struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)temp_block_buffer;
                uint16_t offset = 0;
                while (offset < temp_inode_object.i_size && entry->inode != 0) {
                    if (entry->rec_len == 0) break;
                    char *entry_name = get_entry_name(entry);
                    if (entry->name_len == 2 && entry_name[0] == '.' && entry_name[1] == '.') {
                        current_processing_inode = entry->inode;
                        found_token_in_dir = true;
                        break;
                    }
                    offset += entry->rec_len;
                    if (offset >= temp_inode_object.i_size || offset >= BLOCK_SIZE) break;
                    entry = (struct EXT2DirectoryEntry *)(temp_block_buffer + offset);
                }
            } else if (current_processing_inode == EXT2_ROOT_INO) {
                found_token_in_dir = true;
            }
        } else {
            if (temp_inode_object.i_blocks > 0 && temp_inode_object.i_block[0] != 0) {
                read_blocks(temp_block_buffer, temp_inode_object.i_block[0], 1);
                struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)temp_block_buffer;
                uint16_t offset = 0;
                while (offset < temp_inode_object.i_size && entry->inode != 0) {
                    if (entry->rec_len == 0) break;
                    char *entry_name = get_entry_name(entry);
                    if (entry->name_len == token_len && memcmp(entry_name, token_buffer, token_len) == 0) {
                        current_processing_inode = entry->inode;
                        found_token_in_dir = true;
                        break;
                    }
                    offset += entry->rec_len;
                    if (offset >= temp_inode_object.i_size || offset >= BLOCK_SIZE) break;
                    entry = (struct EXT2DirectoryEntry *)(temp_block_buffer + offset);
                }
            }
        }

        if (!found_token_in_dir) return false;
        if (*p_iterator == '\0') break;
    }

    if (read_inode(&temp_inode_object, current_processing_inode) != 0) return false;
    *result_inode = current_processing_inode;
    *is_dir = (temp_inode_object.i_mode & EXT2_S_IFDIR) != 0;
    
    if (out_final_name_component) {
        char temp_p[PATH_MAX], temp_n[FILENAME_MAX];
        if (parse_path_basename(path_str, temp_p, temp_n)) {
            strncpy(temp_n, out_final_name_component, FILENAME_MAX-1);
        } else {
             strncpy(last_successfully_processed_token, out_final_name_component, FILENAME_MAX-1);
        }
        out_final_name_component[FILENAME_MAX-1] = '\0';
    }
    return true;
}

static uint32_t find_entry_in_dir(uint32_t dir_inode_num, const char* name, uint8_t name_len, bool *out_is_entry_dir) {
    struct EXT2Inode dir_inode_info_local;
    if (out_is_entry_dir) *out_is_entry_dir = false;

    if (read_inode(&dir_inode_info_local, dir_inode_num) != 0) return 0;
    if (!(dir_inode_info_local.i_mode & EXT2_S_IFDIR)) return 0;
    if (dir_inode_info_local.i_blocks == 0 || dir_inode_info_local.i_block[0] == 0) return 0;

    read_blocks(temp_block_buffer, dir_inode_info_local.i_block[0], 1);
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)temp_block_buffer;
    uint16_t offset = 0;

    while (offset < dir_inode_info_local.i_size && entry->inode != 0) {
        if (entry->rec_len == 0) break;
        char *entry_name_ptr = get_entry_name(entry);
        if (entry->name_len == name_len && memcmp(entry_name_ptr, name, name_len) == 0) {
            if (out_is_entry_dir) {
                struct EXT2Inode entry_inode_details_local;
                if (read_inode(&entry_inode_details_local, entry->inode) == 0) {
                    *out_is_entry_dir = (entry_inode_details_local.i_mode & EXT2_S_IFDIR) != 0;
                }
            }
            return entry->inode;
        }
        offset += entry->rec_len;
        if (offset >= dir_inode_info_local.i_size || offset >= BLOCK_SIZE) break;
        entry = (struct EXT2DirectoryEntry *)(temp_block_buffer + offset);
    }
    return 0;
}

// --- Implementasi Command ---

void cmd_cd(const char *path) {
    uint32_t target_inode;
    bool is_target_dir;

    uint32_t base_for_path = (path[0] == '/') ? 1 : cwd_state.current_inode;
    const char *path_to_resolve = (path[0] == '/') ? path + 1 : path;
    if (path[0] == '/' && strlen(path) == 1) {
        path_to_resolve = ".";
    }


    if (get_inode_from_path(path_to_resolve, base_for_path, &target_inode, &is_target_dir, NULL)) {
        if (is_target_dir) {
            cwd_state.current_inode = target_inode;
            if (path[0] == '/') {
                strncpy(path, cwd_state.current_path, PATH_MAX - 1);
            } else if (strcmp(path, "..", 2) == 0 && strlen(path) == 2) {
                int len = strlen(cwd_state.current_path);
                if (len > 1) {
                    for (int i = len - 2; i >= 0; --i) {
                        if (cwd_state.current_path[i] == '/') {
                            if (i == 0) cwd_state.current_path[1] = '\0';
                            else cwd_state.current_path[i] = '\0';
                            break;
                        }
                         if (i == 0) cwd_state.current_path[0] = '\0';
                    }
                     if (strlen(cwd_state.current_path) == 0) {
                        cwd_state.current_path[0] = '/';
                        cwd_state.current_path[1] = '\0';
                    }
                }
            } else if (strcmp(path, ".", 1) == 0 && strlen(path) == 1) {
                // Tidak ada perubahan path
            } else {
                int current_len = strlen(cwd_state.current_path);
                if (current_len > 1 && cwd_state.current_path[current_len -1] != '/') {
                    append(cwd_state.current_path, "/", cwd_state.current_path);
                } else if (current_len == 0 && cwd_state.current_path[0] != '/') { // Jika path saat ini kosong dan bukan root
                     cwd_state.current_path[0] = '/'; // Mulai dari root jika path saat ini tidak jelas
                     cwd_state.current_path[1] = '\0';
                }
                append(cwd_state.current_path, path, cwd_state.current_path);
            }
            // Normalisasi: Hapus trailing slash jika bukan root
            int final_len = strlen(cwd_state.current_path);
            if (final_len > 1 && cwd_state.current_path[final_len - 1] == '/') {
                cwd_state.current_path[final_len - 1] = '\0';
            }


            // console_putstring("Direktori diubah ke: ");
            console_putstring(cwd_state.current_path);
            console_putchar('\n');
        } else {
            console_putstring("Error: '");
            console_putstring(path);
            console_putstring("' not a directory.\n");
        }
    } else {
        console_putstring("Error: Path '");
        console_putstring(path);
        console_putstring("' not found.\n");
    }
}


void cmd_ls(void) {
    struct EXT2Inode current_dir_inode;
    if (read_inode(&current_dir_inode, cwd_state.current_inode) != 0) {
        console_putstring("Error: Tidak dapat membaca inode direktori saat ini.\n");
        return;
    }

    if (!(current_dir_inode.i_mode & EXT2_S_IFDIR)) {
        console_putstring("Error: Inode saat ini bukanlah direktori.\n");
        return;
    }

    if (current_dir_inode.i_blocks == 0 || current_dir_inode.i_block[0] == 0) {
        console_putstring("(Direktori kosong)\n");
        return;
    }

    uint8_t block_buffer[BLOCK_SIZE];
    // Asumsi direktori sederhana hanya menggunakan satu blok data pertama.
    // Implementasi 'ls' yang lebih lengkap akan mengiterasi semua i_block.
    read_blocks(block_buffer, current_dir_inode.i_block[0], 1);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)block_buffer;
    uint16_t offset = 0;
    int count = 0;

    console_putstring("Isi direktori ");
    console_putstring(cwd_state.current_path);
    console_putstring(":\n");

    while (offset < current_dir_inode.i_size && entry->inode != 0) {
        if (entry->rec_len == 0) { // Entri tidak valid / akhir dari entri yang padat
            console_putstring("Warning: rec_len nol ditemukan di direktori.\n");
            break;
        }
        
        char *name = get_entry_name(entry); // Fungsi ini dari ext2.c
        
        // Cetak nama file/direktori
        for (int i = 0; i < entry->name_len; ++i) {
            console_putchar(name[i]);
        }

        // Tambahkan penanda direktori jika itu direktori
        struct EXT2Inode entry_inode_info;
        if (read_inode(&entry_inode_info, entry->inode) == 0) {
            if (entry_inode_info.i_mode & EXT2_S_IFDIR) {
                console_putchar('/');
            }
        }
        
        console_putchar('\n');
        count++;
        
        offset += entry->rec_len;
        if (offset >= current_dir_inode.i_size || offset >= BLOCK_SIZE) break; // Batas buffer atau ukuran direktori
        entry = (struct EXT2DirectoryEntry *) (block_buffer + offset);
    }
    if (count == 0) {
         console_putstring("(Direktori kosong berdasarkan iterasi entri)\n");
    }
}


void cmd_mkdir(const char *dirname) {
    struct EXT2DriverRequest req;
    req.parent_inode = cwd_state.current_inode;
    req.name = (char*)dirname;
    req.name_len = strlen(dirname);
    req.is_directory = true;
    req.buffer_size = 0;
    req.buf = NULL;

    int8_t status = write(&req);

    if (status == 0) {
        console_putstring("Direktori '");
        console_putstring(dirname);
        console_putstring("' berhasil dibuat.\n");
    } else {
        console_putstring("Error membuat direktori '");
        console_putstring(dirname);
        console_putstring("'. Kode error: ");
        char err_code_str[5]; 
        if (status < 0) { console_putchar('-'); status = -status; }
        if (status == 0) { err_code_str[0] = '0'; err_code_str[1] = '\0'; }
        else {
            int i = 0; char temp[4]; int k=0;
            while(status > 0 && k < 3){ temp[k++] = (status % 10) + '0'; status /= 10;}
            while(k > 0) err_code_str[i++] = temp[--k];
            err_code_str[i] = '\0';
        }
        console_putstring(err_code_str);
        console_putchar('\n');
    }
}


void cmd_cat(const char *path_str) {
    char parent_path[PATH_MAX];
    char filename_to_cat[FILENAME_MAX];
    uint32_t file_inode_num, parent_inode_num;
    bool is_target_dir, is_parent_dir;

    // 1. Parse path untuk mendapatkan nama file dan path ke parentnya
    if (!parse_path_basename(path_str, parent_path, filename_to_cat)) {
        console_putstring("cat: Error parsing path '"); console_putstring(path_str); console_putstring("'\n");
        return;
    }
    
    // 2. Dapatkan inode dari direktori parent
    if (!get_inode_from_path(parent_path, cwd_state.current_inode, &parent_inode_num, &is_parent_dir, NULL)) {
        console_putstring("cat: Direktori '"); console_putstring(parent_path); console_putstring("' tidak ditemukan.\n");
        return;
    }
    if (!is_parent_dir) {
        console_putstring("cat: '"); console_putstring(parent_path); console_putstring("' bukan direktori.\n");
        return;
    }

    // 3. Dapatkan inode file yang akan di-cat (relatif terhadap parent_inode_num)
    //    Ini bisa disederhanakan dengan mencari nama `filename_to_cat` langsung di `parent_inode_num`
    //    tanpa memanggil get_inode_from_path lagi jika `filename_to_cat` sederhana.
    //    Untuk konsistensi, kita bisa panggil get_inode_from_path dengan parent_inode_num sebagai base.
    if (!get_inode_from_path(filename_to_cat, parent_inode_num, &file_inode_num, &is_target_dir, NULL)) {
        console_putstring("cat: File '"); console_putstring(filename_to_cat); 
        console_putstring("' tidak ditemukan di '"); console_putstring(parent_path); console_putstring("'\n");
        return;
    }

    if (is_target_dir) {
        console_putstring("cat: '"); console_putstring(path_str); console_putstring("' adalah direktori.\n");
        return;
    }

    struct EXT2Inode file_inode_info;
    if (read_inode(&file_inode_info, file_inode_num) != 0) {
        console_putstring("cat: Gagal membaca inode untuk '"); console_putstring(filename_to_cat); console_putstring("'\n");
        return;
    }
    
    if (file_inode_info.i_size == 0) return; // File kosong

    // Alokasi buffer yang cukup besar atau baca per blok.
    // Di sini kita pakai buffer statis untuk kesederhanaan.
    #define CAT_BUFFER_CHUNK_SIZE BLOCK_SIZE // Baca per blok filesystem
    char file_chunk_buffer[CAT_BUFFER_CHUNK_SIZE];
    
    struct EXT2DriverRequest read_req;
    (void) read_req;
    read_req.parent_inode = parent_inode_num; // Parent dari file yang akan dibaca
    read_req.name = filename_to_cat;          // Nama file simpel
    read_req.name_len = strlen(filename_to_cat);
    read_req.buf = file_chunk_buffer;
    // `read` dari ext2.c perlu dimodifikasi agar bisa menangani pembacaan konten file,
    // bukan hanya entri direktori. Jika `read` Anda sudah bisa, bagus.
    // Jika tidak, Anda perlu membaca `file_inode_info.i_block[]` secara manual.

    // Asumsi `read` dari `ext2.c` membaca seluruh konten file jika buffer cukup,
    // atau setidaknya bagian pertama. Atau, kita implementasi baca blok manual di sini:
    
    uint32_t bytes_remaining = file_inode_info.i_size;
    uint32_t blocks_to_read_total = (file_inode_info.i_size + BLOCK_SIZE - 1) / BLOCK_SIZE;

    console_putstring("DEBUG cat: File '"); console_putstring(filename_to_cat); 
    console_putstring("', Inode: (TODO), Size: (TODO)"); // Ganti (TODO) dengan nilai inode & size
    // (Anda perlu fungsi untuk print uint32_t)
    console_putchar('\n');


    // Iterasi melalui blok data inode (direct, indirect, dst.)
    // Ini adalah penyederhanaan besar, hanya membaca blok direct pertama
    if (blocks_to_read_total > 0 && file_inode_info.i_block[0] != 0) {
        uint32_t current_block_ptr_idx = 0;
        while(bytes_remaining > 0 && current_block_ptr_idx < 12 /* Hanya direct blocks untuk contoh ini */) {
            if (file_inode_info.i_block[current_block_ptr_idx] == 0) {
                console_putstring("\ncat: Peringatan, blok pointer nol ditemukan sebelum EOF.\n");
                break;
            }
            
            read_blocks(file_chunk_buffer, file_inode_info.i_block[current_block_ptr_idx], 1);
            
            uint32_t bytes_to_print_this_block = (bytes_remaining > BLOCK_SIZE) ? BLOCK_SIZE : bytes_remaining;
            
            for (uint32_t i = 0; i < bytes_to_print_this_block; ++i) {
                if (file_chunk_buffer[i] == '\r') { // Abaikan CR jika menggunakan LF sebagai newline
                    // Jika ada CRLF dan ingin LF, perlu penanganan lebih.
                    // Untuk sekarang, hanya abaikan CR.
                    continue; 
                }
                console_putchar(file_chunk_buffer[i]);
            }
            bytes_remaining -= bytes_to_print_this_block;
            current_block_ptr_idx++;
        }
    } else if (file_inode_info.i_size > 0) {
         console_putstring("\ncat: Tidak ada blok data yang dialokasikan untuk file yang tidak kosong.\n");
    }


    // Pastikan ada newline di akhir jika output terakhir bukan newline (perilaku `cat` standar)
    // Ini sulit dilakukan dengan benar tanpa mengetahui karakter terakhir yang dicetak.
    // Untuk sekarang, bisa diabaikan atau selalu tambahkan newline.
    // console_putchar('\n'); 
}

void cmd_cp(const char *source_path_str, const char *dest_path_str) {
    uint32_t src_inode_num;
    bool src_is_dir;
    char src_filename[FILENAME_MAX];

    // 1. Dapatkan inode sumber
    if (!get_inode_from_path(source_path_str, cwd_state.current_inode, &src_inode_num, &src_is_dir, src_filename)) {
        console_putstring("Error: Sumber '");
        console_putstring(source_path_str);
        console_putstring("' tidak ditemukan.\n");
        return;
    }

    if (src_is_dir) {
        console_putstring("Error: Copy direktori belum diimplementasikan (bonus).\n");
        return;
    }

    // 2. Baca konten file sumber
    struct EXT2Inode src_inode_info;
    if (read_inode(&src_inode_info, src_inode_num) != 0) {
        console_putstring("Error: Gagal membaca inode sumber.\n");
        return;
    }

    // Asumsi file kecil, jika besar perlu alokasi dinamis atau chunking
    char file_content_buffer[src_inode_info.i_size + 1]; 
    
    // Fungsi `read` dari ext2.c memerlukan parent inode dan nama file.
    // Kita perlu mem-parse source_path_str untuk mendapatkan parent dan nama filenya.
    char src_parent_path[PATH_MAX];
    char src_name_only[FILENAME_MAX];
    if (!parse_path_basename(source_path_str, src_parent_path, src_name_only)) {
         console_putstring("Error: Gagal mem-parse path sumber.\n");
         return;
    }
    uint32_t src_parent_inode;
    bool src_parent_isdir;
    if (!get_inode_from_path(src_parent_path, cwd_state.current_inode, &src_parent_inode, &src_parent_isdir, NULL)) {
        console_putstring("Error: Gagal menemukan parent dari sumber.\n");
        return;
    }


    struct EXT2DriverRequest read_req;
    read_req.parent_inode = src_parent_inode; 
    read_req.name = src_name_only;
    read_req.name_len = strlen(src_name_only);
    read_req.buffer_size = src_inode_info.i_size;
    read_req.buf = file_content_buffer;

    if (read(read_req) != 0) {
        console_putstring("Error: Gagal membaca konten file sumber.\n");
        return;
    }
    file_content_buffer[src_inode_info.i_size] = '\0'; // Pastikan null-terminated


    // 3. Tentukan inode parent tujuan dan nama file tujuan
    char dest_parent_path_parsed[PATH_MAX];
    char dest_name_parsed[FILENAME_MAX];
    if (!parse_path_basename(dest_path_str, dest_parent_path_parsed, dest_name_parsed)) {
         console_putstring("Error: Gagal mem-parse path tujuan.\n");
         return;
    }
    
    uint32_t dest_target_parent_inode;
    bool dest_target_parent_isdir;
    if (!get_inode_from_path(dest_parent_path_parsed, cwd_state.current_inode, &dest_target_parent_inode, &dest_target_parent_isdir, NULL)) {
        console_putstring("Error: Direktori tujuan '");
        console_putstring(dest_parent_path_parsed);
        console_putstring("' tidak ditemukan.\n");
        return;
    }
    if (!dest_target_parent_isdir) {
        console_putstring("Error: Path tujuan '");
        console_putstring(dest_parent_path_parsed);
        console_putstring("' bukan direktori.\n");
        return;
    }

    // 4. Tulis konten ke file tujuan
    struct EXT2DriverRequest write_req;
    write_req.parent_inode = dest_target_parent_inode;
    write_req.name = dest_name_parsed;
    write_req.name_len = strlen(dest_name_parsed);
    write_req.is_directory = false; // Membuat file
    write_req.buffer_size = src_inode_info.i_size;
    write_req.buf = file_content_buffer;

    if (write(&write_req) == 0) {
        console_putstring("File '");
        console_putstring(source_path_str);
        console_putstring("' berhasil dicopy ke '");
        console_putstring(dest_path_str);
        console_putstring("'.\n");
    } else {
        console_putstring("Error: Gagal menulis file tujuan.\n");
    }
}


void cmd_rm(const char *path_str) {
    char parent_path_buf[PATH_MAX];
    char name_to_delete_buf[FILENAME_MAX];
    uint32_t target_inode_num;
    uint32_t parent_inode_num;
    bool is_target_dir = false;
    bool is_parent_dir;

    if (!parse_path_basename(path_str, parent_path_buf, name_to_delete_buf)) {
        console_putstring("rm: Error parsing path '"); console_putstring(path_str); console_putstring("'.\n");
        return;
    }

    // Periksa nama yang tidak valid untuk dihapus
    if (strlen(name_to_delete_buf) == 0 || 
        (strlen(name_to_delete_buf) == 1 && name_to_delete_buf[0] == '.') ||
        (strlen(name_to_delete_buf) == 2 && name_to_delete_buf[0] == '.' && name_to_delete_buf[1] == '.')) {
        console_putstring("rm: Nama '"); console_putstring(name_to_delete_buf); console_putstring("' tidak valid untuk dihapus.\n");
        return;
    }

    // Dapatkan inode dari direktori parent
    if (!get_inode_from_path(parent_path_buf, cwd_state.current_inode, &parent_inode_num, &is_parent_dir, NULL) || !is_parent_dir) {
        console_putstring("rm: Direktori induk '"); console_putstring(parent_path_buf); console_putstring("' tidak valid atau tidak ditemukan.\n");
        return;
    }

    // Cari entri yang akan dihapus di dalam direktori parent
    target_inode_num = find_entry_in_dir(parent_inode_num, name_to_delete_buf, strlen(name_to_delete_buf), &is_target_dir);

    if (target_inode_num == 0) {
        console_putstring("rm: File/Direktori '"); console_putstring(name_to_delete_buf);
        console_putstring("' tidak ditemukan di '"); console_putstring(parent_path_buf); console_putstring("'.\n");
        return;
    }

    // Persiapkan request untuk fungsi delete dari ext2.c
    struct EXT2DriverRequest req;
    req.parent_inode = parent_inode_num;
    req.name = name_to_delete_buf; // Ini adalah nama simpel, bukan path_str
    req.name_len = strlen(name_to_delete_buf);
    req.is_directory = is_target_dir;

    // DEBUG output sebelum memanggil delete
    // console_putstring("DEBUG rm: parent_inode="); // (perlu print uint32_t)
    // console_putstring(", name='"); console_putstring(req.name);
    // console_putstring("', name_len="); // (perlu print uint8_t)
    // console_putstring(", is_dir="); console_putstring(req.is_directory ? "true" : "false");
    // console_putchar('\n');

    int8_t status = delete(req);

    if (status == 0) {
        // Operasi berhasil, biasanya rm tidak memberi output jika sukses
        // console_putstring("Berhasil dihapus: "); console_putstring(path_str); console_putchar('\n');
    } else if (status == 2 && is_target_dir) { // Kode 2 dari ext2.c:delete adalah "folder is not empty"
        console_putstring("rm: Gagal menghapus '"); console_putstring(path_str); console_putstring("': Direktori tidak kosong.\n");
    } else if (status == 1) { // Kode 1 dari ext2.c:delete adalah "not found" (seharusnya sudah dicek) atau "parent folder invalid"
        console_putstring("rm: Gagal menghapus '"); console_putstring(path_str); console_putstring("': Entri tidak ditemukan oleh fungsi delete atau parent tidak valid.\n");
    } else if (status == 3 && is_parent_dir == false) { // Kode 3 baru ditambahkan untuk "parent folder invalid"
         console_putstring("rm: Gagal menghapus '"); console_putstring(path_str); console_putstring("': Parent folder invalid menurut fungsi delete.\n");
    }
     else {
        console_putstring("rm: Gagal menghapus '"); console_putstring(path_str);
        // Anda perlu fungsi untuk print angka (status)
        console_putstring("'. Kode error internal: (TODO: print status)\n");
    }
}


void cmd_mv(const char *source_path_str, const char *dest_path_str) {
    // Implementasi mv yang sesungguhnya (rename dalam filesystem yang sama) sangat kompleks:
    // 1. Resolve source_path_str ke src_inode dan src_parent_inode + src_name.
    // 2. Resolve dest_path_str ke dest_parent_inode + dest_name.
    // 3. Pastikan src ada dan bisa diakses.
    // 4. Pastikan dest_parent_inode adalah direktori yang valid.
    // 5. Jika dest_name sudah ada:
    //    a. Jika dest adalah direktori dan src bukan, error.
    //    b. Jika dest adalah file dan src direktori, error.
    //    c. Jika keduanya file, hapus dest dulu (atau timpa jika diizinkan).
    //    d. Jika keduanya direktori, src harus kosong dan dest harus kosong agar bisa ditimpa (atau src dipindah ke dalam dest).
    // 6. Hapus entri direktori src_name dari src_parent_inode.
    // 7. Buat entri direktori dest_name di dest_parent_inode yang menunjuk ke src_inode.
    // 8. Update link count (jika berlaku).
    // Ini tidak bisa dilakukan hanya dengan fungsi `write` dan `delete` yang ada di `ext2.c`
    // tanpa modifikasi signifikan pada `ext2.c` untuk mendukung operasi rename level rendah.

    // Untuk sekarang, kita akan tetap dengan simulasi cp + rm, dengan perbaikan path.
    console_putstring("mv: Mensimulasikan sebagai cp + rm.\n");

    char src_parent_p[PATH_MAX], src_name[FILENAME_MAX];
    uint32_t src_inode_num;
    bool src_is_dir;

    // Periksa sumber dulu
    if (!parse_path_basename(source_path_str, src_parent_p, src_name)) {
        console_putstring("mv: Error parsing path sumber.\n"); return;
    }
    uint32_t temp_parent_inode; bool temp_parent_isdir;
    if(!get_inode_from_path(src_parent_p, cwd_state.current_inode, &temp_parent_inode, &temp_parent_isdir, NULL) || !temp_parent_isdir) {
        console_putstring("mv: Parent sumber tidak valid.\n"); return;
    }
    if (!get_inode_from_path(src_name, temp_parent_inode, &src_inode_num, &src_is_dir, NULL)) {
        console_putstring("mv: Sumber '"); console_putstring(source_path_str); console_putstring("' tidak ditemukan.\n");
        return;
    }

    // Panggil cp
    cmd_cp(source_path_str, dest_path_str);

    // Idealnya, cmd_cp akan mengembalikan status. Kita asumsikan berhasil jika tidak ada error fatal.
    // Verifikasi sederhana: apakah tujuan sekarang ada?
    uint32_t dest_inode_check; bool dest_is_dir_check;
    char dest_final_name_component[FILENAME_MAX]; // Untuk mengambil nama komponen terakhir dari dest_path_str
    
    // Jika dest_path_str adalah direktori, nama file akan sama dengan source
    char actual_dest_path_to_check[PATH_MAX];
    (void) actual_dest_path_to_check;
    bool dest_was_dir = false;
    (void) dest_was_dir;
    if(get_inode_from_path(dest_path_str, cwd_state.current_inode, &dest_inode_check, &dest_is_dir_check, NULL) && dest_is_dir_check) {
        strncpy(dest_path_str, actual_dest_path_to_check, PATH_MAX-1);
        int len = strlen(actual_dest_path_to_check);
        if (len > 0 && actual_dest_path_to_check[len-1] != '/') {
            actual_dest_path_to_check[len++] = '/';
        }
        strncpy(src_name, actual_dest_path_to_check + len, PATH_MAX - 1 - len);
        dest_was_dir = true;
    } else {
        strncpy(dest_path_str, actual_dest_path_to_check, PATH_MAX-1);
    }


    if (get_inode_from_path(actual_dest_path_to_check, cwd_state.current_inode, &dest_inode_check, &dest_is_dir_check, dest_final_name_component)) {
        // Periksa apakah inode sumber dan tujuan sama (jika cp membuat inode baru)
        // atau jika inode sama (jika cp menimpa)
        // Untuk mv yang benar, inode harusnya tetap sama (src_inode_num)
        // Jika cp membuat inode baru, maka kita harus verifikasi kontennya.
        // Ini rumit tanpa status yang jelas dari cmd_cp.
        
        // Anggap cp berhasil, lalu rm sumber.
        console_putstring("mv: Sumber dicopy, mencoba menghapus sumber asli...\n");
        cmd_rm(source_path_str); 
        // Periksa lagi apakah sumber sudah hilang untuk konfirmasi rm.
    } else {
        console_putstring("mv: Operasi copy (bagian dari mv) sepertinya gagal. Penghapusan sumber dibatalkan.\n");
    }
}


void cmd_find_recursive(const char *name_to_find, uint32_t current_dir_inode_num, const char *current_fs_path) {
    struct EXT2Inode dir_inode_obj;
    if (read_inode(&dir_inode_obj, current_dir_inode_num) != 0 || !(dir_inode_obj.i_mode & EXT2_S_IFDIR)) {
        return; // Bukan direktori atau error baca
    }
    if (dir_inode_obj.i_blocks == 0 || dir_inode_obj.i_block[0] == 0) {
        return; // Direktori kosong
    }

    // TODO: find perlu iterasi semua blok data direktori, tidak hanya blok pertama.
    read_blocks(temp_block_buffer, dir_inode_obj.i_block[0], 1);
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)temp_block_buffer;
    uint16_t offset = 0;

    while (offset < dir_inode_obj.i_size && entry->inode != 0) {
        if (entry->rec_len == 0) break;
        char *entry_name = get_entry_name(entry);

        // Cetak path lengkap jika nama cocok
        if (entry->name_len == strlen(name_to_find) && memcmp(entry_name, name_to_find, strlen(name_to_find)) == 0) {
            console_putstring(current_fs_path); // Path ke direktori saat ini
            // Tambahkan nama file/direktori yang ditemukan
            if (strlen(current_fs_path) > 1 || (strlen(current_fs_path) == 1 && current_fs_path[0] != '/')) {
                 // Hanya tambahkan slash jika current_fs_path bukan hanya "/" dan tidak diakhiri slash
                 if (current_fs_path[strlen(current_fs_path)-1] != '/') console_putchar('/');
            } else if (strlen(current_fs_path) == 0) { // Untuk kasus root dipanggil dengan path kosong
                console_putchar('/');
            }
            // else: current_fs_path adalah "/"

            for(uint16_t i=0; i < entry->name_len; ++i) console_putchar(entry_name[i]);
            console_putchar('\n');
        }

        // Rekursi untuk subdirektori, hindari "." dan ".."
        if ((entry->file_type == EXT2_FT_DIR || (entry->file_type == EXT2_FT_UNKNOWN)) && // Cek tipe, atau periksa inode
            !(entry->name_len == 1 && entry_name[0] == '.') &&
            !(entry->name_len == 2 && entry_name[0] == '.' && entry_name[1] == '.')) {
            
            // Periksa inode untuk memastikan itu direktori jika file_type tidak pasti
            bool should_recurse = (entry->file_type == EXT2_FT_DIR);
            if (entry->file_type == EXT2_FT_UNKNOWN) {
                struct EXT2Inode sub_inode_check;
                if(read_inode(&sub_inode_check, entry->inode) == 0 && (sub_inode_check.i_mode & EXT2_S_IFDIR)) {
                    should_recurse = true;
                }
            }

            if (should_recurse) {
                char next_path[PATH_MAX];
                strncpy(current_fs_path, next_path, PATH_MAX-1);
                int len_next_path = strlen(next_path);

                // Tambah slash jika perlu
                if (len_next_path > 0 && next_path[len_next_path - 1] != '/' && len_next_path < PATH_MAX -1 ) {
                    next_path[len_next_path++] = '/';
                } else if (len_next_path == 0 && len_next_path < PATH_MAX -1) { // current_fs_path adalah "" (awal, root)
                     next_path[len_next_path++] = '/'; // Path dimulai dengan "/"
                }
                
                // Tambah nama subdirektori
                if (len_next_path + entry->name_len < PATH_MAX) {
                    strncpy(next_path + len_next_path, entry_name, entry->name_len);
                    next_path[len_next_path + entry->name_len] = '\0';
                    cmd_find_recursive(name_to_find, entry->inode, next_path);
                }
            }
        }
        offset += entry->rec_len;
        if (offset >= dir_inode_obj.i_size || offset >= BLOCK_SIZE) break;
        entry = (struct EXT2DirectoryEntry *)(temp_block_buffer + offset);
    }
}

// Wrapper untuk cmd_find_recursive untuk memulai dari root
void cmd_find(const char *name) {
    console_putstring("Mencari '");
    console_putstring(name);
    console_putstring("'...\n");
    cmd_find_recursive(name, EXT2_ROOT_INO, "/"); 
}