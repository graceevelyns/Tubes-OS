#ifndef COMMAND_H
#define COMMAND_H

#include <stdbool.h>
#include "../filesystem/ext2.h"
#include "../console/console.h"
#include "../stdlib/string.h"

// Definisi path maksimum jika belum ada
#ifndef PATH_MAX
#define PATH_MAX 256
#endif

#ifndef FILENAME_MAX
#define FILENAME_MAX 255 // Batas umum untuk ext2
#endif

#ifndef EXT2_ROOT_INO
#define EXT2_ROOT_INO 1 // Asumsi inode 1 adalah root, sesuaikan jika perlu
#endif

// Struktur untuk menyimpan informasi direktori kerja saat ini
// Anda mungkin perlu menyesuaikan ini berdasarkan bagaimana OS Anda melacak CWD
typedef struct {
    uint32_t current_inode;
    char current_path[PATH_MAX];
} CurrentDirectoryState;

extern CurrentDirectoryState cwd_state; // Deklarasi global untuk CWD

// --- Deklarasi Fungsi Perintah ---

void hello_world();

/**
 * @brief Mengganti current working directory.
 * @param path Path tujuan (bisa absolut atau relatif, termasuk "..").
 */
void cmd_cd(const char *path);

/**
 * @brief Menuliskan isi current working directory ke layar.
 */
void cmd_ls(void);

/**
 * @brief Membuat sebuah folder kosong baru pada current working directory.
 * @param dirname Nama direktori yang akan dibuat.
 */
void cmd_mkdir(const char *dirname);

/**
 * @brief Menuliskan sebuah file sebagai text file ke layar (format LF newline).
 * @param filename Nama file yang akan ditampilkan.
 */
void cmd_cat(const char *filename);

/**
 * @brief Meng-copy suatu file. (Bonus: Folder).
 * @param source_path Path file/folder sumber.
 * @param dest_path Path file/folder tujuan.
 */
void cmd_cp(const char *source_path, const char *dest_path);

/**
 * @brief Menghapus suatu file. (Bonus: Folder).
 * @param path Path file/folder yang akan dihapus.
 */
void cmd_rm(const char *path);

/**
 * @brief Memindah dan merename lokasi file/folder.
 * @param source_path Path file/folder sumber.
 * @param dest_path Path file/folder tujuan (bisa termasuk nama baru).
 */
void cmd_mv(const char *source_path, const char *dest_path);

/**
 * @brief Mencari file/folder dengan nama yang sama di seluruh file system.
 * @param name Nama file/folder yang dicari.
 * @param start_inode Inode awal untuk memulai pencarian (misalnya, root inode).
 * @param current_search_path Path saat ini dalam rekursi pencarian.
 */
void cmd_find_recursive(const char *name, uint32_t start_inode, const char *current_search_path);

/**
 * @brief Mencari file/folder dengan nama yang sama di seluruh file system.
 * @param name Nama file/folder yang dicari.
 */
void cmd_find(const char *name);

// Fungsi helper yang mungkin dibutuhkan
/**
 * @brief Menginisialisasi state direktori kerja saat ini.
 * Biasanya dipanggil saat shell dimulai.
 * @param root_inode Inode dari direktori root.
 */
void init_cwd(uint32_t root_inode);

/**
 * @brief Mendapatkan inode dari path relatif terhadap direktori saat ini atau path absolut.
 * Ini adalah fungsi kompleks yang perlu Anda implementasikan berdasarkan logika parsing path Anda.
 * @param path Path yang akan dicari.
 * @param base_inode Inode basis untuk path relatif (biasanya cwd_state.current_inode).
 * @param result_inode Pointer untuk menyimpan inode yang ditemukan.
 * @param is_dir Pointer untuk menandakan apakah path tersebut adalah direktori.
 * @return true jika path valid dan ditemukan, false sebaliknya.
 */
bool get_inode_from_path(const char *path, uint32_t base_inode, uint32_t *result_inode, bool *is_dir, char *filename_component);

/**
 * @brief Helper untuk mem-parse path, memisahkan komponen terakhir (nama file/dir)
 * dan path menuju parent-nya.
 * @param full_path Path lengkap.
 * @param parent_path Buffer untuk menyimpan path parent.
 * @param name Buffer untuk menyimpan nama file/direktori.
 * @return true jika parsing berhasil.
 */
bool parse_path_basename(const char *full_path, char *parent_path, char *name);


#endif