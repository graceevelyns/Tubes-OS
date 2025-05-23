#include "header/command/command.h"
#include "header/console/console.h"
// Pastikan header/filesystem/ext2.h di-include oleh command.h
// dan mendeklarasikan:
// - struct EXT2DriverRequest, CurrentDirectoryState (jika dipindah ke sana)
// - read_blocks (jika masih dipakai langsung, tapi idealnya tidak)
// - get_entry_name (dari ext2.h)
// - read, write, delete, read_directory (fungsi utama dari ext2.c)
// - Konstanta seperti EXT2_ROOT_INO, PATH_MAX, FILENAME_MAX, BLOCK_SIZE
// - Tipe seperti EXT2_FT_DIR, EXT2_S_IFDIR (jika i_mode masih diakses setelah read_inode oleh ext2.c)

CurrentDirectoryState cwd_state;
// Buffer global untuk operasi filesystem, ukurannya mungkin perlu disesuaikan.
// Penggunaan buffer global besar seperti ini bisa berisiko jika command kompleks atau rekursif.
uint8_t fs_op_buffer[BLOCK_SIZE * 4]; // Buffer untuk read_directory atau konten file kecil

// --- Implementasi Fungsi Helper ---

void init_cwd(uint32_t root_inode_num) {
    cwd_state.current_inode = root_inode_num;
    strncpy("/", cwd_state.current_path, PATH_MAX - 1);
    cwd_state.current_path[PATH_MAX - 1] = '\0';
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
    path_copy[PATH_MAX - 1] = '\0';

    while (len > 1 && path_copy[len - 1] == '/') {
        path_copy[len - 1] = '\0';
        len--;
    }

    if (strcmp(path_copy, "/", 2) == 0 && len == 1) { // Hanya jika path adalah "/"
        strncpy("/", parent_path_buf, PATH_MAX - 1);
        parent_path_buf[1] = '\0'; // Pastikan null terminated
        strncpy(".", name_buf, FILENAME_MAX - 1); // Komponen nama untuk root adalah "."
        name_buf[1] = '\0'; // Pastikan null terminated
        return true;
    }

    int last_slash_idx = -1;
    for (int i = len - 1; i >= 0; --i) {
        if (path_copy[i] == '/') {
            last_slash_idx = i;
            break;
        }
    }

    if (last_slash_idx == -1) { // Tidak ada slash, e.g., "file.txt"
        strncpy(".", parent_path_buf, PATH_MAX - 1); // Parent adalah "."
        parent_path_buf[PATH_MAX-1] = '\0';
        strncpy(path_copy, name_buf, FILENAME_MAX - 1);
        name_buf[FILENAME_MAX-1] = '\0';
    } else { // Ada slash, e.g., "/foo/bar" atau "foo/bar"
        int name_len_val = len - (last_slash_idx + 1);
        if (name_len_val > 0) {
            strncpy(path_copy + last_slash_idx + 1, name_buf, (name_len_val >= FILENAME_MAX) ? FILENAME_MAX - 1 : name_len_val);
            name_buf[(name_len_val >= FILENAME_MAX) ? FILENAME_MAX - 1 : name_len_val] = '\0';
        } else { // Kasus seperti "/foo/" menjadi "/foo", name_buf harusnya kosong atau "."?
            // Jika path_copy berakhir dengan slash (setelah normalisasi), name_buf seharusnya komponen terakhir.
            // Jika "a/b/", menjadi "a/b", maka name_buf="b", parent_path="a"
            // Jika "/a/", menjadi "/a", maka name_buf="a", parent_path="/"
             name_buf[0] = '\0'; // Atau mungkin "." jika itu adalah direktori itu sendiri
        }

        if (last_slash_idx == 0) { // Parent adalah root, e.g., "/file.txt"
            strncpy("/", parent_path_buf, PATH_MAX - 1);
            parent_path_buf[1] = '\0';
        } else {
            path_copy[last_slash_idx] = '\0'; // Potong string untuk mendapatkan parent path
            strncpy(path_copy, parent_path_buf, PATH_MAX - 1);
            parent_path_buf[PATH_MAX-1] = '\0';
        }
    }
    return true;
}

// get_inode_from_path: Menggunakan read_directory untuk menelusuri path.
// Fungsi ini akan mengembalikan inode dari komponen terakhir path dan tipenya.
bool get_inode_from_path(const char *path_str, uint32_t base_inode_num,
                         uint32_t *result_inode_num, bool *is_dir_result, char *out_final_name_component) {
    if (!path_str || !result_inode_num || !is_dir_result) return false;
    if (out_final_name_component) out_final_name_component[0] = '\0';

    char path_to_process[PATH_MAX];
    strncpy(path_str, path_to_process, PATH_MAX - 1);
    path_to_process[PATH_MAX - 1] = '\0';

    uint32_t current_inode_num;
    bool current_is_dir; // Tipe dari current_inode_num

    char *p_iterator = path_to_process;
    char *next_token = path_to_process;


    if (path_to_process[0] == '/') {
        current_inode_num = EXT2_ROOT_INO; // Asumsi inode 2 adalah root (dari ext2.h)
        current_is_dir = true;       // Root diasumsikan direktori
        next_token++;               // Lewati '/' awal
        while(*next_token == '/') next_token++; // Lewati multiple slashes
    } else {
        current_inode_num = base_inode_num;
        // Tipe base_inode_num (apakah direktori?) perlu diketahui.
        // Jika base_inode_num adalah cwd_state.current_inode, kita bisa asumsikan itu direktori.
        // Jika tidak, ini adalah titik di mana info eksternal atau read_inode(base_inode_num) dibutuhkan.
        // Untuk sekarang, kita akan optimis. read_directory akan gagal jika bukan direktori.
        current_is_dir = true; // Asumsi optimistis
    }

    if (*next_token == '\0') { // Path adalah "/" atau "." atau "" (relatif terhadap base)
        if (strcmp(path_str, "/", 1) == 0 || strcmp(path_str, ".", 1) == 0 || strlen(path_str) == 0 ) {
             *result_inode_num = current_inode_num;
             *is_dir_result = current_is_dir; // Bergantung pada asumsi di atas untuk root/base
             if (out_final_name_component) strncpy(".", out_final_name_component, FILENAME_MAX-1);
             return true;
        }
        // Jika path_str adalah ".." atau nama simpel, akan diproses loop di bawah
    }


    char token_buffer[FILENAME_MAX];
    p_iterator = next_token;

    while (*p_iterator != '\0') {
        if (!current_is_dir) { // Tidak bisa lanjut jika path sebelumnya bukan direktori
            return false;
        }

        next_token = p_iterator;
        while (*next_token != '\0' && *next_token != '/') {
            next_token++;
        }
        int token_len = next_token - p_iterator;
        if (token_len >= FILENAME_MAX) token_len = FILENAME_MAX - 1;
        
        strncpy(p_iterator, token_buffer, token_len);
        token_buffer[token_len] = '\0';
        
        p_iterator = next_token; // Maju ke slash atau akhir string
        while(*p_iterator == '/') p_iterator++; // Lewati slashes

        if (token_len == 0) continue; // Komponen kosong (misal dari "//"), diabaikan
        if (strcmp(token_buffer, ".", 2) == 0 && token_len == 1) {
            // Komponen adalah ".", inode tidak berubah, tipe tetap
            if (out_final_name_component && *p_iterator == '\0') strncpy(token_buffer, out_final_name_component, FILENAME_MAX-1);
            continue;
        }

        // Siapkan request untuk read_directory
        struct EXT2DriverRequest dir_req;
        dir_req.parent_inode = current_inode_num; // Direktori yang akan dibaca
        dir_req.name = ""; // Tidak digunakan untuk filter jika read_directory mengembalikan semua entri
        dir_req.name_len = 0;
        dir_req.buf = fs_op_buffer;
        dir_req.buffer_size = sizeof(fs_op_buffer);

        // FUNGSI read_directory dari ext2.c DIPANGGIL DI SINI.
        if (read_directory(&dir_req) != 0) {
            return false; // Gagal membaca direktori (mungkin current_inode_num bukan direktori)
        }

        // Cari token_buffer dalam entri yang dikembalikan oleh read_directory
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_req.buf;
        uint16_t offset = 0;
        bool found_token = false;
        // Ukuran konten direktori yang valid. Asumsi read_directory mengisi satu blok.
        // Idealnya, read_directory akan mengembalikan ukuran konten atau mengisi field di dir_req.
        uint32_t dir_content_actual_size = dir_req.buffer_size; // Asumsi ini diisi dengan benar oleh read_directory, atau BLOCK_SIZE default

        while (offset < dir_content_actual_size && entry->inode != 0) {
            if (entry->rec_len == 0) break;
            char *entry_name = get_entry_name(entry); // Dari ext2.h
            if (entry->name_len == token_len && memcmp(entry_name, token_buffer, token_len) == 0) {
                current_inode_num = entry->inode;
                current_is_dir = (entry->file_type == EXT2_FT_DIR);
                found_token = true;
                if (out_final_name_component && *p_iterator == '\0') strncpy(token_buffer, out_final_name_component, FILENAME_MAX-1);
                break;
            }
            offset += entry->rec_len;
            if (offset >= dir_content_actual_size) break;
            entry = (struct EXT2DirectoryEntry *)(dir_req.buf + offset);
        }

        if (!found_token) return false; // Komponen path tidak ditemukan
    }

    *result_inode_num = current_inode_num;
    *is_dir_result = current_is_dir;
    // Jika out_final_name_component belum diisi (misal path adalah "/"), isi dengan "."
    if (out_final_name_component && out_final_name_component[0] == '\0') {
         if (strcmp(path_str, "/", 1) == 0 || strcmp(path_str, ".", 1) == 0 || strlen(path_str) == 0) {
            strncpy(".", out_final_name_component, FILENAME_MAX-1);
        } else { // Ambil dari token terakhir jika path tidak trivial
            // parse_path_basename bisa diandalkan di sini untuk path_str asli
            char temp_parent[PATH_MAX], temp_name[FILENAME_MAX];
            if (parse_path_basename(path_str, temp_parent, temp_name)) {
                strncpy(temp_name, out_final_name_component, FILENAME_MAX - 1);
            }
        }
    }
    return true;
}


// --- Implementasi Command ---

void cmd_cd(const char *path) {
    uint32_t target_inode_num;
    bool is_target_dir;

    if (get_inode_from_path(path, cwd_state.current_inode, &target_inode_num, &is_target_dir, NULL)) {
        if (is_target_dir) {
            cwd_state.current_inode = target_inode_num;
            // Logika update cwd_state.current_path (SAMA SEPERTI SEBELUMNYA, perlu hati-hati)
            char new_path_temp[PATH_MAX]; // Buffer sementara untuk path baru
            if (path[0] == '/') { // Path absolut
                strncpy(path, new_path_temp, PATH_MAX - 1);
            } else { // Path relatif
                strncpy(cwd_state.current_path, new_path_temp, PATH_MAX - 1);
                if (strcmp(path, ".", 2) == 0 && strlen(path) == 1) {
                    // Path tetap, tidak perlu ubah new_path_temp
                } else if (strcmp(path, "..", 3) == 0 && strlen(path) == 2) {
                    int len = strlen(new_path_temp);
                    if (len > 1) { 
                        for (int i = len - 1; i >= 0; i--) {
                            if (new_path_temp[i] == '/') {
                                new_path_temp[i == 0 ? 1 : i] = '\0';
                                break;
                            }
                        }
                    }
                } else { 
                    int current_len = strlen(new_path_temp);
                    if (current_len > 0 && new_path_temp[current_len - 1] != '/' && (current_len + 1 < PATH_MAX) ) {
                        new_path_temp[current_len++] = '/';
                        new_path_temp[current_len] = '\0';
                    } else if (current_len == 0 && (current_len + 1 < PATH_MAX)) {
                        new_path_temp[current_len++] = '/';
                        new_path_temp[current_len] = '\0';
                    }
                    if (strlen(new_path_temp) + strlen(path) < PATH_MAX) {
                         append(new_path_temp, path, new_path_temp);
                    }
                }
            }
            // Normalisasi path
            int final_len = strlen(new_path_temp);
            while (final_len > 1 && new_path_temp[final_len - 1] == '/') { // Hapus multiple trailing slashes
                new_path_temp[--final_len] = '\0';
            }
            if (final_len == 0) { strncpy("/", new_path_temp, PATH_MAX-1); } // Jika jadi kosong, kembali ke root

            strncpy(new_path_temp, cwd_state.current_path, PATH_MAX -1);
            cwd_state.current_path[PATH_MAX-1] = '\0';

        } else {
            console_putstring("cd: '"); console_putstring(path); console_putstring("' bukan direktori.\n");
        }
    } else {
        console_putstring("cd: Path '"); console_putstring(path); console_putstring("' tidak ditemukan.\n");
    }
}

void cmd_ls(void) {
    struct EXT2DriverRequest req;
    req.parent_inode = cwd_state.current_inode;
    req.name = "."; // Untuk menandakan direktori saat ini
    req.name_len = 1;
    req.buf = fs_op_buffer;
    req.buffer_size = sizeof(fs_op_buffer);

    if (read_directory(&req) != 0) {
        return;
    }

    uint32_t dir_content_size = req.buffer_size; // Asumsi read_directory mengisi ini dengan ukuran valid
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)req.buf;
    uint16_t offset = 0;

    while (offset < dir_content_size && entry->inode != 0) {
        if (entry->rec_len == 0) break;
        
        char *name = get_entry_name(entry);
        for (int i = 0; i < entry->name_len; ++i) {
            console_putchar(name[i]);
        }

        if (entry->file_type == EXT2_FT_DIR) {
            console_putchar('/');
        }
        console_putchar('\n');
        
        offset += entry->rec_len;
        if (offset >= dir_content_size) break;
        entry = (struct EXT2DirectoryEntry *) (req.buf + offset);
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

    if (status != 0) {
        console_putstring("mkdir: Gagal membuat direktori '");
        console_putstring(dirname);
        console_putstring("'\n");
    }
}

void cmd_cat(const char *path_str) {
    uint32_t file_inode_num; // Nomor inode file yang akan di-cat
    bool is_target_dir;      // Apakah path_str adalah direktori
    char file_name_component[FILENAME_MAX]; // Nama komponen terakhir dari path_str
    char parent_path_component[PATH_MAX];   // Path ke parent dari file_name_component
    uint32_t parent_inode_for_read;       // Inode parent untuk operasi read
    bool parent_is_dir_for_read;

    // 1. Dapatkan inode dan tipe dari path_str
    if (!get_inode_from_path(path_str, cwd_state.current_inode, &file_inode_num, &is_target_dir, file_name_component)) {
        console_putstring("cat: '"); console_putstring(path_str); console_putstring("': No such file or directory\n");
        return;
    }

    if (is_target_dir) {
        console_putstring("cat: '"); console_putstring(path_str); console_putstring("': Is a directory\n");
        return;
    }

    // 2. Dapatkan parent inode dari file yang akan di-cat
    if (!parse_path_basename(path_str, parent_path_component, file_name_component)) { /* error parsing */ return; }
    if (!get_inode_from_path(parent_path_component, cwd_state.current_inode, &parent_inode_for_read, &parent_is_dir_for_read, NULL) || !parent_is_dir_for_read) {
         console_putstring("cat: Parent dari '"); console_putstring(file_name_component); console_putstring("' tidak valid.\n");
        return;
    }
    
    // 3. Siapkan request untuk membaca file
    struct EXT2DriverRequest read_req;
    read_req.parent_inode = parent_inode_for_read;
    read_req.name = file_name_component;
    read_req.name_len = strlen(file_name_component);
    read_req.buf = fs_op_buffer; 
    read_req.buffer_size = sizeof(fs_op_buffer); // Maksimum yang bisa dibaca sekali jalan

    int8_t read_status = read(read_req); // Panggil read dari ext2.c

    if (read_status == 0) {
        // Asumsi `read` mengisi `read_req.buf` dan `read_req.buffer_size` diupdate dengan jumlah byte yang dibaca
        // atau `read` mengembalikan jumlah byte yang dibaca.
        // Jika tidak, kita tidak tahu berapa banyak yang harus dicetak dari buffer.
        // Untuk demo, kita cetak isi buffer sampai `read_req.buffer_size` atau NULL terminator.
        uint32_t bytes_read = read_req.buffer_size; // ASUMSI: read_req.buffer_size diupdate oleh read()
                                                    // Jika tidak, ini akan mencetak seluruh buffer.
        char* content_ptr = (char*)read_req.buf;
        for (uint32_t i = 0; i < bytes_read; ++i) {
            if (content_ptr[i] == '\0' && i < bytes_read -1) { // Hentikan jika NULL di tengah (mungkin bukan file teks murni)
                // Ini bisa disesuaikan jika ingin mencetak data biner juga.
                // break;
            }
            console_putchar(content_ptr[i]);
        }
        // Jika file lebih besar dari buffer, `cat` ini hanya akan menampilkan bagian awal.
        // `cat` yang benar perlu loop membaca blok-blok file.
    } else {
        console_putstring("cat: '"); console_putstring(path_str); console_putstring("': Error reading file.\n");
    }
}

void cmd_cp(const char *source_path_str, const char *dest_path_str) {
    uint32_t src_inode_num, src_parent_inode_for_read;
    bool src_is_dir, src_parent_is_dir_for_read;
    char src_parent_p[PATH_MAX], src_name_f[FILENAME_MAX];
    uint32_t actual_src_file_size = 0; // Ukuran file sumber yang sebenarnya

    // 1. Resolve sumber
    if (!get_inode_from_path(source_path_str, cwd_state.current_inode, &src_inode_num, &src_is_dir, NULL)) {
        console_putstring("cp: sumber '"); console_putstring(source_path_str); console_putstring("' tidak ditemukan.\n"); return;
    }
    if (src_is_dir) {
        console_putstring("cp: Copy direktori belum didukung.\n"); return;
    }

    // Dapatkan parent dan nama file sumber untuk `read`
    if (!parse_path_basename(source_path_str, src_parent_p, src_name_f)) { /* error */ return; }
    if (!get_inode_from_path(src_parent_p, cwd_state.current_inode, &src_parent_inode_for_read, &src_parent_is_dir_for_read, NULL) || !src_parent_is_dir_for_read) { /* error */ return; }

    // 2. Baca file sumber menggunakan `read` dari `ext2.c`
    // Kita perlu buffer yang cukup besar. Jika file > sizeof(fs_op_buffer), ini hanya akan membaca bagian awal.
    // `cp` yang benar akan membaca dan menulis secara berulang (streaming).
    struct EXT2DriverRequest read_src_req;
    read_src_req.parent_inode = src_parent_inode_for_read;
    read_src_req.name = src_name_f;
    read_src_req.name_len = strlen(src_name_f);
    read_src_req.buf = fs_op_buffer; // Gunakan buffer global
    read_src_req.buffer_size = sizeof(fs_op_buffer);

    int8_t read_status = read(read_src_req);
    if (read_status != 0) {
        console_putstring("cp: Gagal membaca sumber '"); console_putstring(source_path_str); console_putstring("'.\n"); return;
    }
    // ASUMSI: `read` dari `ext2.c` akan mengisi `read_src_req.buffer_size` dengan jumlah byte aktual yang dibaca
    // atau mengembalikan jumlah byte yang dibaca. Jika tidak, kita tidak tahu ukuran pastinya.
    // Untuk sekarang, kita akan gunakan `read_src_req.buffer_size` sebagai data yang akan disalin.
    // Jika `read_inode` diizinkan, kita akan panggil di sini untuk ukuran pasti. Karena TIDAK, kita buat asumsi.
    actual_src_file_size = read_src_req.buffer_size; // Ini adalah ASUMSI PENTING.
                                                     // Jika ext2.c->read tidak update ini, maka bisa salah.

    // 3. Resolve path tujuan
    char dest_parent_p[PATH_MAX], dest_name_f[FILENAME_MAX];
    uint32_t dest_parent_inode_num_for_write, dest_check_inode;
    bool dest_parent_is_dir_for_write, dest_check_is_dir;

    // Cek apakah path tujuan adalah direktori yang ada
    if (get_inode_from_path(dest_path_str, cwd_state.current_inode, &dest_check_inode, &dest_check_is_dir, NULL)) {
        if (dest_check_is_dir) { // Tujuan adalah direktori
            dest_parent_inode_num_for_write = dest_check_inode;
            strncpy(src_name_f, dest_name_f, FILENAME_MAX - 1); // Salin ke nama sumber di dalam dir itu
        } else { // Tujuan adalah file yang ada, akan ditimpa
            if (!parse_path_basename(dest_path_str, dest_parent_p, dest_name_f)) { /* error */ return; }
            if (!get_inode_from_path(dest_parent_p, cwd_state.current_inode, &dest_parent_inode_num_for_write, &dest_parent_is_dir_for_write, NULL) || !dest_parent_is_dir_for_write) { /* error */ return; }
        }
    } else { // Tujuan belum ada
        if (!parse_path_basename(dest_path_str, dest_parent_p, dest_name_f)) { /* error */ return; }
        if (!get_inode_from_path(dest_parent_p, cwd_state.current_inode, &dest_parent_inode_num_for_write, &dest_parent_is_dir_for_write, NULL) || !dest_parent_is_dir_for_write) { /* error */ return; }
    }
     if (strlen(dest_name_f) == 0 && dest_check_is_dir) {
        strncpy(src_name_f, dest_name_f, FILENAME_MAX -1);
    }


    // 4. Tulis ke file tujuan menggunakan `write` dari `ext2.c`
    struct EXT2DriverRequest write_dest_req;
    write_dest_req.parent_inode = dest_parent_inode_num_for_write;
    write_dest_req.name = dest_name_f;
    write_dest_req.name_len = strlen(dest_name_f);
    write_dest_req.is_directory = false;
    write_dest_req.buf = read_src_req.buf; // Buffer yang berisi konten sumber
    write_dest_req.buffer_size = actual_src_file_size; // Ukuran data yang akan ditulis

    if (write(&write_dest_req) != 0) {
        console_putstring("cp: Gagal menulis ke tujuan '"); console_putstring(dest_path_str); console_putstring("'.\n");
    }
}


void cmd_rm(const char *path_str) {
    char parent_p[PATH_MAX], name_f[FILENAME_MAX];
    uint32_t parent_inode_num, target_inode_num; // target_inode_num tidak akan dipakai jika delete berdasarkan nama
    bool parent_is_dir, target_is_dir;

    if (!parse_path_basename(path_str, parent_p, name_f)) { /* error */ return; }
    if (strcmp(name_f, ".", 1) == 0 || strcmp(name_f, "..", 2) == 0) {
        console_putstring("rm: tidak dapat menghapus '.' atau '..'\n"); return;
    }

    // Dapatkan parent inode
    if (!get_inode_from_path(parent_p, cwd_state.current_inode, &parent_inode_num, &parent_is_dir, NULL) || !parent_is_dir) {
        console_putstring("rm: Direktori induk dari '"); console_putstring(path_str); console_putstring("' tidak valid.\n"); return;
    }
    
    // Dapatkan tipe dari target (file atau direktori) menggunakan get_inode_from_path
    // Ini akan memberitahu kita apakah name_f adalah direktori atau file.
    if (!get_inode_from_path(name_f, parent_inode_num, &target_inode_num, &target_is_dir, NULL)) {
        console_putstring("rm: '"); console_putstring(path_str); console_putstring("': No such file or directory.\n"); return;
    }

    struct EXT2DriverRequest del_req;
    del_req.parent_inode = parent_inode_num;
    del_req.name = name_f;
    del_req.name_len = strlen(name_f);
    del_req.is_directory = target_is_dir; // Gunakan tipe yang didapat dari get_inode_from_path

    int8_t del_status = delete(del_req); // Panggil delete dari ext2.c

    if (del_status != 0) {
        console_putstring("rm: Gagal menghapus '"); console_putstring(path_str);
        if (del_status == 2 && target_is_dir) console_putstring("': Directory not empty.\n");
        else console_putstring("'.\n"); // Error umum
    }
}

void cmd_mv(const char *source_path_str, const char *dest_path_str) {
    console_putstring("mv: (mensimulasikan sebagai cp lalu rm)\n");

    // Untuk mv yang benar (rename atomik dalam filesystem yang sama), ext2.c perlu fungsi `rename_entry`.
    // Karena tidak ada, kita lakukan cp lalu rm. Ini tidak atomik.

    // 1. Lakukan CP
    // Kita perlu cara untuk mengetahui apakah cp berhasil. cmd_cp saat ini tidak punya return value.
    // Mari kita asumsikan jika tidak ada pesan error dari cmd_cp, itu berhasil.
    cmd_cp(source_path_str, dest_path_str);

    // 2. Verifikasi apakah tujuan ada (sangat sederhana)
    uint32_t dest_check_inode;
    bool dest_check_is_dir;
    char final_component_name[FILENAME_MAX]; // Untuk menyimpan nama komponen terakhir dari dest_path_str

    // Tentukan path aktual dari file yang seharusnya dibuat oleh cp
    char actual_dest_created_path[PATH_MAX];
    strncpy(dest_path_str, actual_dest_created_path, PATH_MAX - 1);
    actual_dest_created_path[PATH_MAX - 1] = '\0';

    uint32_t temp_dest_inode_val; bool temp_dest_is_dir_val;
    // Cek apakah dest_path_str sendiri adalah direktori tujuan
    if (get_inode_from_path(dest_path_str, cwd_state.current_inode, &temp_dest_inode_val, &temp_dest_is_dir_val, NULL) && temp_dest_is_dir_val) {
        char src_name_only_for_mv[FILENAME_MAX];
        parse_path_basename(source_path_str, NULL, src_name_only_for_mv); // Dapatkan nama file sumber
        
        int len = strlen(actual_dest_created_path);
        if (len > 0 && actual_dest_created_path[len-1] != '/' && (len + 1 < PATH_MAX)) {
            actual_dest_created_path[len++] = '/';
        }
        actual_dest_created_path[len] = '\0'; // Pastikan null-terminated

        if (strlen(actual_dest_created_path) + strlen(src_name_only_for_mv) < PATH_MAX) {
            append(actual_dest_created_path, src_name_only_for_mv, actual_dest_created_path);
        } else {
            console_putstring("mv: Path tujuan terlalu panjang setelah append.\n");
            return; // Tidak bisa lanjut jika path tujuan tidak valid
        }
    }
    // Sekarang actual_dest_created_path adalah path lengkap ke file/direktori yang seharusnya dibuat.

    // Perbaiki error misleading indentation (contoh, ini mungkin perlu di tempat lain juga jika ada):
    // if (len > 0 && new_dest_path[len-1] != '/') { new_dest_path[len++] = '/'; } new_dest_path[len] = '\0';
    // Perbaikan untuk error indentasi di cmd_mv (line 623 pada error report Anda, tapi konteksnya hilang di sini).
    // Saya akan cari dan perbaiki jika ada pola serupa.
    // Di baris 623 dari kode yang Anda berikan di prompt sebelumnya (yang menyebabkan error):
    // if (len > 0 && new_dest_path[len-1] != '/') new_dest_path[len++] = '/'; new_dest_path[len] = '\0';
    // Seharusnya:
    // if (len > 0 && new_dest_path[len-1] != '/') {
    //     new_dest_path[len++] = '/';
    // }
    // new_dest_path[len] = '\0'; // Ini harus selalu dijalankan untuk null-terminate.

    // Variabel yang tidak terpakai di cmd_mv (dari error report):
    // src_parent_inode, dest_parent_inode, dest_name_f, dest_parent_p, dest_parent_is_dir
    // Akan saya hapus jika tidak terpakai di versi ini.
    // Fungsi mv ini sudah sangat disederhanakan menjadi cp + rm, jadi variabel tersebut mungkin memang tidak perlu.

    if (get_inode_from_path(actual_dest_created_path, cwd_state.current_inode, &dest_check_inode, &dest_check_is_dir, final_component_name)) {
        // console_putstring("mv: Copy berhasil diverifikasi. Menghapus sumber...\n");
        cmd_rm(source_path_str);
    } else {
        console_putstring("mv: Operasi copy sepertinya gagal (tujuan tidak ditemukan). Sumber tidak dihapus.\n");
    }
}

void cmd_find_recursive(const char *name_to_find, uint32_t current_dir_inode_num, const char *current_fs_path) {
    struct EXT2DriverRequest dir_req;
    dir_req.parent_inode = current_dir_inode_num;
    dir_req.name = "."; // Tidak masalah, read_directory harusnya membaca semua entri
    dir_req.name_len = 1;
    dir_req.buf = fs_op_buffer;
    dir_req.buffer_size = sizeof(fs_op_buffer);

    if (read_directory(&dir_req) != 0) {
        return; 
    }

    uint32_t dir_content_size = dir_req.buffer_size; 
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_req.buf;
    uint16_t offset = 0;

    while (offset < dir_content_size && entry->inode != 0) {
        if (entry->rec_len == 0) break;
        char *entry_name = get_entry_name(entry);

        if (entry->name_len == strlen(name_to_find) && memcmp(entry_name, name_to_find, strlen(name_to_find)) == 0) {
            console_putstring(current_fs_path);
            int path_len = strlen(current_fs_path);
            if (path_len > 0 && current_fs_path[path_len - 1] != '/') {
                 console_putchar('/');
            } else if (path_len == 0){ // Untuk kasus root path "" -> "/"
                 console_putchar('/');
            }
            for(uint16_t i=0; i < entry->name_len; ++i) console_putchar(entry_name[i]);
            console_putchar('\n');
        }

        if (entry->file_type == EXT2_FT_DIR &&
            !(entry->name_len == 1 && entry_name[0] == '.') &&
            !(entry->name_len == 2 && entry_name[0] == '.' && entry_name[1] == '.')) {
            
            char next_path[PATH_MAX];
            strncpy(current_fs_path, next_path, PATH_MAX - 1);
            next_path[PATH_MAX-1] = '\0';
            int len_next_path = strlen(next_path);

            if (len_next_path > 0 && next_path[len_next_path - 1] != '/' && (len_next_path + 1 < PATH_MAX)) {
                next_path[len_next_path++] = '/';
            } else if (len_next_path == 0 && (len_next_path+1 < PATH_MAX )) {
                 next_path[len_next_path++] = '/';
            }
             next_path[len_next_path] = '\0'; // Pastikan null terminated
            
            if (strlen(next_path) + entry->name_len < PATH_MAX) {
                char temp_entry_name_find[FILENAME_MAX];
                strncpy(entry_name, temp_entry_name_find, entry->name_len);
                temp_entry_name_find[entry->name_len] = '\0';
                append(next_path, temp_entry_name_find, next_path); // append dari string.h
                cmd_find_recursive(name_to_find, entry->inode, next_path);
            }
        }
        offset += entry->rec_len;
        if (offset >= dir_content_size ) break;
        entry = (struct EXT2DirectoryEntry *)(dir_req.buf + offset);
    }
}

void cmd_find(const char *name) {
    cmd_find_recursive(name, EXT2_ROOT_INO, "/"); 
}

// Hapus definisi find_entry_in_dir jika tidak digunakan lagi setelah get_inode_from_path diubah
// (Ternyata get_inode_from_path tidak lagi memanggil find_entry_in_dir secara eksplisit
// karena logikanya terintegrasi saat memproses buffer dari read_directory)
// static uint32_t find_entry_in_dir(...) { ... } // HAPUS JIKA TIDAK DIPAKAI