#include "header/command/command.h"
#include "header/console/console.h"

void hello_world() {
    console_putstring("Hello, World!\n");
}

// State direktori kerja saat ini
// Inisialisasi di fungsi yang mengatur shell Anda
CurrentDirectoryState cwd_state;

// --- Implementasi Fungsi Helper ---

void init_cwd(uint32_t root_inode) {
    cwd_state.current_inode = root_inode;
    strncpy("/", cwd_state.current_path, PATH_MAX -1);
    cwd_state.current_path[PATH_MAX-1] = '\0';
}


// Fungsi get_inode_from_path dan parse_path_basename akan sangat kompleks
// dan sangat bergantung pada implementasi sistem file Anda.
// Berikut adalah placeholder konseptual.

// Placeholder: Anda perlu mengimplementasikan logika parsing path yang canggih di sini.
// Ini harus bisa menangani '.', '..', path absolut, dan path relatif.
// Ini juga harus berinteraksi dengan fungsi read_inode dan read_directory dari ext2.c.
bool get_inode_from_path(const char *path, uint32_t base_inode, uint32_t *result_inode, bool *is_dir, char *filename_component) {
    // console_putstring("DEBUG: get_inode_from_path for '");
    console_putstring(path);
    console_putstring("'\n");

    if (path == NULL || result_inode == NULL || is_dir == NULL) {
        return false;
    }

    // Kasus sederhana: path adalah "."
    if (strcmp(path, ".", 1) == 0 && strlen(path) == 1) {
        *result_inode = base_inode;
        struct EXT2Inode current_inode_info;
        if (read_inode(&current_inode_info, base_inode) == 0) {
            *is_dir = (current_inode_info.i_mode & EXT2_S_IFDIR) != 0;
            if (filename_component) filename_component[0] = '\0'; // Tidak ada nama file spesifik
            return true;
        }
        return false;
    }
    
    // Kasus sederhana: path adalah ".." (perlu logika untuk mencari parent inode)
    if (strcmp(path, "..", 2) == 0 && strlen(path) == 2) {
        // Implementasi untuk mendapatkan parent inode.
        // Ini memerlukan pembacaan direktori "." dan ".." dari 'base_inode'.
        // Untuk ext2, entri ".." di direktori saat ini menunjuk ke inode parent.
        struct EXT2Inode current_dir_inode;
        if (read_inode(&current_dir_inode, base_inode) != 0) return false;
        if (!(current_dir_inode.i_mode & EXT2_S_IFDIR)) return false;

        uint8_t block_buffer[BLOCK_SIZE];
        if (current_dir_inode.i_blocks == 0 || current_dir_inode.i_block[0] == 0) return false;
        read_blocks(block_buffer, current_dir_inode.i_block[0], 1);

        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)block_buffer;
        uint16_t offset = 0;
        while(offset < current_dir_inode.i_size && entry->inode != 0) {
            char *name = get_entry_name(entry);
            if (entry->name_len == 2 && name[0] == '.' && name[1] == '.') {
                *result_inode = entry->inode;
                struct EXT2Inode parent_inode_info;
                 if (read_inode(&parent_inode_info, *result_inode) == 0) {
                    *is_dir = (parent_inode_info.i_mode & EXT2_S_IFDIR) != 0;
                    if (filename_component) filename_component[0] = '\0';
                    return true;
                }
                return false;
            }
            if (entry->rec_len == 0) break;
            offset += entry->rec_len;
            if (offset >= current_dir_inode.i_size || offset >= BLOCK_SIZE) break;
            entry = (struct EXT2DirectoryEntry *)(block_buffer + offset);
        }
        return false; // Seharusnya tidak sampai sini jika direktori valid
    }

    // Untuk path yang lebih kompleks, Anda perlu mem-parse token demi token.
    // Jika path dimulai dengan '/', mulai dari root_inode.
    // Jika tidak, mulai dari base_inode.
    // Untuk setiap token, cari di direktori saat ini.
    // Ini adalah versi yang sangat disederhanakan:
    struct EXT2Inode parent_inode_info;
    if (read_inode(&parent_inode_info, base_inode) != 0) return false;
    if (!(parent_inode_info.i_mode & EXT2_S_IFDIR)) return false;
    if (parent_inode_info.i_blocks == 0 || parent_inode_info.i_block[0] == 0) return false;
    
    uint8_t dir_buffer[BLOCK_SIZE];
    read_blocks(dir_buffer, parent_inode_info.i_block[0], 1);
    
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_buffer;
    uint16_t current_offset = 0;
    while (current_offset < parent_inode_info.i_size && entry->inode != 0) {
        if (entry->rec_len == 0) break;
        char *current_entry_name = get_entry_name(entry);
        if (entry->name_len == strlen(path) && memcmp(current_entry_name, path, entry->name_len) == 0) {
            *result_inode = entry->inode;
            struct EXT2Inode target_inode_info;
            if (read_inode(&target_inode_info, *result_inode) == 0) {
                *is_dir = (target_inode_info.i_mode & EXT2_S_IFDIR) != 0;
                 if (filename_component) strncpy(path, filename_component, entry->name_len);
                return true;
            }
            return false;
        }
        current_offset += entry->rec_len;
        if (current_offset >= parent_inode_info.i_size || current_offset >= BLOCK_SIZE) break;
        entry = (struct EXT2DirectoryEntry *)(dir_buffer + current_offset);
    }
    
    // console_putstring("Path not found directly in base_inode.\n");
    return false; // Path tidak ditemukan
}

// Placeholder sederhana
bool parse_path_basename(const char *full_path, char *parent_path, char *name) {
    if (!full_path || !parent_path || !name) return false;

    int len = strlen(full_path);
    if (len == 0) return false;

    // Cari '/' terakhir
    int last_slash_idx = -1;
    for (int i = len - 1; i >= 0; --i) {
        if (full_path[i] == '/') {
            last_slash_idx = i;
            break;
        }
    }

    if (last_slash_idx == -1) { // Tidak ada '/', path adalah nama itu sendiri
        parent_path[0] = '.'; // Direktori saat ini
        parent_path[1] = '\0';
        strncpy(full_path, name, len);
        name[len] = '\0';
    } else {
        if (last_slash_idx == 0) { // Path seperti "/file"
             parent_path[0] = '/';
             parent_path[1] = '\0';
        } else {
            strncpy(full_path, parent_path, last_slash_idx);
            parent_path[last_slash_idx] = '\0';
        }
        strncpy(full_path + last_slash_idx + 1, name, len - (last_slash_idx + 1));
        name[len - (last_slash_idx + 1)] = '\0';
    }
    return true;
}


// --- Implementasi Fungsi Perintah ---

void cmd_cd(const char *path) {
    uint32_t target_inode;
    bool is_target_dir;
    // char new_path_full[PATH_MAX]; // Untuk menyimpan path absolut baru

    // Dapatkan inode dari root jika path absolut
    uint32_t base_for_path = (path[0] == '/') ? 1 /* Ganti dengan root inode OS Anda */ : cwd_state.current_inode;
    const char *path_to_resolve = (path[0] == '/') ? path + 1 : path;
    if (path[0] == '/' && strlen(path) == 1) { // cd /
         path_to_resolve = "."; // Perlakukan sebagai direktori saat ini dari root
    }


    if (get_inode_from_path(path_to_resolve, base_for_path, &target_inode, &is_target_dir, NULL)) {
        if (is_target_dir) {
            cwd_state.current_inode = target_inode;
            // Update cwd_state.current_path (ini bagian yang rumit)
            // Jika path absolut, salin saja.
            // Jika path relatif, gabungkan dengan cwd_state.current_path.
            // Perlu normalisasi path (menghilangkan ".." dan ".").
            if (path[0] == '/') {
                strncpy(path, cwd_state.current_path, PATH_MAX - 1);
            } else if (strcmp(path, "..", 2) == 0 && strlen(path) == 2) {
                // Mundur satu level di cwd_state.current_path
                int len = strlen(cwd_state.current_path);
                if (len > 1) { // Jangan hapus root "/"
                    for (int i = len - 2; i >= 0; --i) { // Mulai dari sebelum slash terakhir (jika ada)
                        if (cwd_state.current_path[i] == '/') {
                            if (i == 0) cwd_state.current_path[1] = '\0'; // Kembali ke root
                            else cwd_state.current_path[i] = '\0';
                            break;
                        }
                         if (i == 0) cwd_state.current_path[0] = '\0'; // Seharusnya tidak terjadi jika dimulai dari /
                    }
                     if (strlen(cwd_state.current_path) == 0) { // Jika menjadi string kosong, set ke root
                        cwd_state.current_path[0] = '/';
                        cwd_state.current_path[1] = '\0';
                    }
                }
            } else if (strcmp(path, ".", 1) == 0 && strlen(path) == 1) {
                // Tidak ada perubahan path
            } else {
                // Tambahkan path ke cwd_state.current_path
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
    req.name = (char*)dirname; // Perlu cast jika dirname adalah const char*
    req.name_len = strlen(dirname);
    req.is_directory = true;
    req.buffer_size = 0; // Tidak perlu buffer untuk membuat direktori
    req.buf = NULL;

    int8_t status = write(&req); // Fungsi write dari ext2.c

    if (status == 0) {
        console_putstring("Direktori '");
        console_putstring(dirname);
        console_putstring("' berhasil dibuat.\n");
    } else {
        console_putstring("Error membuat direktori '");
        console_putstring(dirname);
        console_putstring("'. Kode error: ");
        // Anda mungkin perlu fungsi untuk mengubah int8_t ke string
        char err_code_str[5]; 
        // Implementasi itoa sederhana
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


void cmd_cat(const char *filename) {
    uint32_t file_inode_num;
    bool is_dir;
    char actual_filename[FILENAME_MAX]; // Jika get_inode_from_path mengembalikan nama

    if (!get_inode_from_path(filename, cwd_state.current_inode, &file_inode_num, &is_dir, actual_filename)) {
        console_putstring("Error: File '");
        console_putstring(filename);
        console_putstring("' tidak ditemukan.\n");
        return;
    }

    if (is_dir) {
        console_putstring("Error: '");
        console_putstring(filename);
        console_putstring("' adalah direktori.\n");
        return;
    }

    struct EXT2DriverRequest req;
    req.parent_inode = cwd_state.current_inode; // Ini mungkin perlu disesuaikan jika path absolut
    req.name = (char*)filename; // atau actual_filename jika get_inode_from_path memodifikasinya
    req.name_len = strlen(filename);
    
    // Dapatkan ukuran file terlebih dahulu untuk alokasi buffer yang tepat
    struct EXT2Inode file_inode_info;
    if (read_inode(&file_inode_info, file_inode_num) != 0) {
        console_putstring("Error: Tidak dapat membaca inode file.\n");
        return;
    }
    
    if (file_inode_info.i_size == 0) {
        // File kosong, tidak ada yang ditampilkan
        return;
    }

    // Alokasi buffer. Dalam OS sungguhan, Anda mungkin punya malloc.
    // Di sini kita gunakan buffer statis yang cukup besar, atau baca per blok.
    // Untuk kesederhanaan, asumsikan file kecil dan muat di buffer statis.
    // Idealnya, baca per blok jika file besar.
    #define CAT_BUFFER_SIZE 1024 
    char file_buffer[CAT_BUFFER_SIZE + 1]; 
    
    req.buffer_size = (file_inode_info.i_size > CAT_BUFFER_SIZE) ? CAT_BUFFER_SIZE : file_inode_info.i_size;
    req.buf = file_buffer;

    // uint32_t total_bytes_read = 0;
    
    // Loop untuk membaca file per bagian jika lebih besar dari buffer
    // Untuk saat ini, kita asumsikan `read` bisa mengambil seluruh file jika muat,
    // atau bagian pertama jika tidak. Perlu penyesuaian berdasarkan ext2.c `read`.
    
    // Asumsi fungsi read() dari ext2.c akan diisi seperti ini:
    // Untuk mendapatkan konten file, Anda perlu mencari entri file di direktori parent
    // kemudian gunakan inode file tersebut untuk membaca blok datanya.
    // Fungsi `read` di `ext2.c` Anda sepertinya mengambil `parent_inode` dan `name`.

    int8_t status = read(req); // Fungsi read dari ext2.c

    if (status == 0) {
        // Pastikan null-terminated untuk console_putstring
        // file_buffer[req.buffer_size] = '\0'; // req.buffer_size harusnya diisi oleh read
        // Lebih aman, perhatikan berapa banyak byte yang benar-benar dibaca oleh `read`
        // Jika `read` tidak mengembalikan jumlah byte yang dibaca, kita pakai i_size
        
        for(uint32_t i=0; i < file_inode_info.i_size; ++i) {
            if (i < req.buffer_size) { // Hanya cetak yang ada di buffer
                 if (file_buffer[i] == '\r') continue; // Abaikan CR jika ada
                 console_putchar(file_buffer[i]);
                 if (file_buffer[i] == '\n' && i + 1 < file_inode_info.i_size && file_buffer[i+1] == '\r') {
                     i++; // Lewati CRLF jika LF adalah newline yang diinginkan
                 }
            } else {
                // Implementasi untuk membaca sisa blok jika file lebih besar dari CAT_BUFFER_SIZE
                break; 
            }
        }
        // Pastikan ada newline di akhir jika belum ada (perilaku cat standar)
        if (file_inode_info.i_size > 0 && file_buffer[file_inode_info.i_size -1 ] != '\n') {
             console_putchar('\n');
        }

    } else {
        console_putstring("Error membaca file '");
        console_putstring(filename);
        console_putstring("'. Kode error: ");
        // (kode konversi int8_t ke string seperti di mkdir)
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


void cmd_cp(const char *source_path_str, const char *dest_path_str) {
    uint32_t src_inode_num;
    // , dest_parent_inode_num;
    bool src_is_dir;
    // , dest_parent_is_dir;
    char src_filename[FILENAME_MAX];
    // char dest_parent_actual_path[PATH_MAX]; // Tidak digunakan di sini, tapi mungkin berguna
    // char dest_filename_component[FILENAME_MAX];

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
    // Dapatkan inode parent dan nama file/dir yang akan dihapus
    char parent_path[PATH_MAX];
    char name_to_delete[FILENAME_MAX];

    if (!parse_path_basename(path_str, parent_path, name_to_delete)) {
        console_putstring("Error: Path tidak valid '");
        console_putstring(path_str);
        console_putstring("'.\n");
        return;
    }

    uint32_t parent_inode_num;
    bool parent_is_dir;
    if (!get_inode_from_path(parent_path, cwd_state.current_inode, &parent_inode_num, &parent_is_dir, NULL)) {
        console_putstring("Error: Direktori parent dari '");
        console_putstring(path_str);
        console_putstring("' tidak ditemukan.\n");
        return;
    }
    if (!parent_is_dir) {
         console_putstring("Error: Parent dari '");
        console_putstring(path_str);
        console_putstring("' bukan direktori.\n");
        return;
    }

    // Periksa apakah target adalah file atau direktori
    uint32_t target_inode_num;
    bool target_is_dir;
    if (!get_inode_from_path(name_to_delete, parent_inode_num, &target_inode_num, &target_is_dir, NULL)) {
         console_putstring("Error: File/Direktori '");
        console_putstring(name_to_delete);
        console_putstring("' tidak ditemukan di '");
        console_putstring(parent_path);
        console_putstring("'.\n");
        return;
    }


    struct EXT2DriverRequest req;
    req.parent_inode = parent_inode_num;
    req.name = name_to_delete;
    req.name_len = strlen(name_to_delete);
    req.is_directory = target_is_dir; 
    // buf dan buffer_size tidak digunakan untuk delete

    int8_t status = delete(req); // Fungsi delete dari ext2.c

    if (status == 0) {
        console_putstring("File/Direktori '");
        console_putstring(path_str);
        console_putstring("' berhasil dihapus.\n");
    } else if (status == 2 && target_is_dir) {
        console_putstring("Error: Direktori '");
        console_putstring(path_str);
        console_putstring("' tidak kosong.\n");
    } else {
        console_putstring("Error menghapus '");
        console_putstring(path_str);
        console_putstring("'. Kode error: (implementasi konversi int ke string)\n");
    }
}


void cmd_mv(const char *source_path_str, const char *dest_path_str) {
    // Implementasi mv yang paling sederhana menggunakan rename() jika ada.
    // Jika ext2.c tidak menyediakan fungsi rename secara langsung,
    // mv akan menjadi operasi cp diikuti rm.
    // Asumsi sementara: ext2.c TIDAK punya fungsi rename() eksplisit, jadi kita simulasikan.
    // Ini akan lebih kompleks jika harus menangani pemindahan antar direktori
    // atau rename di direktori yang sama.

    // TODO: Cek apakah source dan dest berada di filesystem yang sama.
    // Di OS sederhana, ini mungkin selalu true.

    uint32_t src_inode_num;
    bool src_is_dir;
    char src_filename_component[FILENAME_MAX];

    if (!get_inode_from_path(source_path_str, cwd_state.current_inode, &src_inode_num, &src_is_dir, src_filename_component)){
        console_putstring("Error: Sumber '");
        console_putstring(source_path_str);
        console_putstring("' tidak ditemukan.\n");
        return;
    }

    // Coba implementasi dengan `rename` jika mungkin.
    // Untuk OS kustom ini, `rename` berarti menghapus entri direktori lama
    // dan membuat entri direktori baru yang menunjuk ke inode yang sama.
    // Ini adalah operasi yang cukup kompleks di level filesystem.

    // Jika `rename` tidak ada, fallback ke cp + rm:
    console_putstring("Simulasi mv sebagai cp + rm:\n");
    cmd_cp(source_path_str, dest_path_str);

    // Periksa apakah cp berhasil sebelum rm. Ini memerlukan cara untuk mengetahui status dari cmd_cp.
    // Untuk sekarang, asumsikan cp berhasil jika tidak ada error message eksplisit.
    // Ini adalah penyederhanaan besar.
    
    // Verifikasi apakah file tujuan ada setelah cp (opsional tapi bagus)
    uint32_t dest_check_inode;
    bool dest_check_isdir;
    if (get_inode_from_path(dest_path_str, cwd_state.current_inode, &dest_check_inode, &dest_check_isdir, NULL)) {
         cmd_rm(source_path_str);
         console_putstring("Operasi mv (simulasi) selesai untuk '");
         console_putstring(source_path_str);
         console_putstring("' ke '");
         console_putstring(dest_path_str);
         console_putstring("'.\n");
    } else {
         console_putstring("Error: Copy bagian dari mv gagal, penghapusan sumber dibatalkan.\n");
    }

    // Implementasi yang lebih baik akan menggunakan fungsi rename internal jika ada.
    // console_putstring("Fungsi mv belum diimplementasikan sepenuhnya.\n");
}


void cmd_find_recursive(const char *name_to_find, uint32_t current_dir_inode_num, const char *current_fs_path) {
    struct EXT2Inode current_dir_inode_obj;
    if (read_inode(&current_dir_inode_obj, current_dir_inode_num) != 0) {
        // Tidak bisa membaca inode, mungkin error atau bukan direktori
        return;
    }

    if (!(current_dir_inode_obj.i_mode & EXT2_S_IFDIR)) {
        // Bukan direktori, berhenti rekursi di path ini
        return;
    }
    
    if (current_dir_inode_obj.i_blocks == 0 || current_dir_inode_obj.i_block[0] == 0) {
        return; // Direktori kosong
    }

    uint8_t block_buffer[BLOCK_SIZE];
    // Hanya iterasi blok pertama untuk kesederhanaan. Find yang sebenarnya perlu iterasi semua blok.
    read_blocks(block_buffer, current_dir_inode_obj.i_block[0], 1);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)block_buffer;
    uint16_t offset = 0;

    while (offset < current_dir_inode_obj.i_size && entry->inode != 0) {
        if (entry->rec_len == 0) break;

        char *entry_name_ptr = get_entry_name(entry);

        // Periksa apakah nama entri cocok
        if (entry->name_len == strlen(name_to_find) && 
            memcmp(entry_name_ptr, name_to_find, entry->name_len) == 0) {
            
            console_putstring("Ditemukan: ");
            console_putstring(current_fs_path);
            if (strlen(current_fs_path) > 1 || (strlen(current_fs_path) == 1 && current_fs_path[0] != '/')) {
                 // Hanya tambahkan slash jika current_fs_path bukan "/" atau kosong
                 if (current_fs_path[strlen(current_fs_path)-1] != '/') console_putchar('/');
            } else if (strlen(current_fs_path) == 1 && current_fs_path[0] == '/' && entry->name_len > 0 && entry_name_ptr[0] == '.'){
                 // Jangan tambahkan slash jika path root dan nama adalah "." atau ".."
            } else if (strlen(current_fs_path) > 0 && current_fs_path[strlen(current_fs_path)-1] != '/') {
                 console_putchar('/');
            }


            for (int i = 0; i < entry->name_len; ++i) {
                console_putchar(entry_name_ptr[i]);
            }
            console_putchar('\n');
        }

        // Jika entri adalah direktori dan bukan "." atau "..", rekursi
        if (entry->inode != current_dir_inode_num && // Hindari rekursi tak terbatas pada "." di root jika parent adalah diri sendiri
            !(entry->name_len == 1 && entry_name_ptr[0] == '.') &&
            !(entry->name_len == 2 && entry_name_ptr[0] == '.' && entry_name_ptr[1] == '.')) {
            
            struct EXT2Inode sub_entry_inode;
            if (read_inode(&sub_entry_inode, entry->inode) == 0 && (sub_entry_inode.i_mode & EXT2_S_IFDIR)) {
                char next_path[PATH_MAX];
                strncpy(current_fs_path, next_path, PATH_MAX -1);
                
                int path_len = strlen(next_path);
                // Tambahkan slash jika perlu
                if (path_len > 0 && next_path[path_len-1] != '/' && path_len < PATH_MAX -1) {
                    next_path[path_len++] = '/';
                } else if (path_len == 0 && path_len < PATH_MAX -1 ) { // Jika path kosong (awal dari root)
                     next_path[path_len++] = '/';
                }


                // Tambahkan nama entri
                int name_idx = 0;
                while(name_idx < entry->name_len && path_len < PATH_MAX -1) {
                    next_path[path_len++] = entry_name_ptr[name_idx++];
                }
                next_path[path_len] = '\0';
                
                cmd_find_recursive(name_to_find, entry->inode, next_path);
            }
        }
        
        offset += entry->rec_len;
         if (offset >= current_dir_inode_obj.i_size || offset >= BLOCK_SIZE) break;
        entry = (struct EXT2DirectoryEntry *) (block_buffer + offset);
    }
}

// Wrapper untuk cmd_find_recursive untuk memulai dari root
void cmd_find(const char *name) {
    console_putstring("Mencari '");
    console_putstring(name);
    console_putstring("'...\n");
    // Asumsi inode 1 adalah root. Ganti jika berbeda di OS Anda.
    cmd_find_recursive(name, 1, "/"); 
}

// Anda perlu memanggil init_cwd() saat shell Anda dimulai.
// Contoh: init_cwd(1); // Jika inode 1 adalah root.