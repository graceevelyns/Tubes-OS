#include "header/command/command.h"
#include "header/stdlib/string.h"   
#include "header/filesystem/ext2.h" 

extern void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

#define SYSCALL_READ_FILE         0
#define SYSCALL_READ_DIRECTORY    1
#define SYSCALL_WRITE_FILE        2
#define SYSCALL_DELETE_ENTRY      3
#define SYSCALL_PUTS_CHAR         5
#define SYSCALL_PUTS              6

#define DEFAULT_FG_COLOR 0xF
#define DEFAULT_BG_COLOR 0x0
#define DEFAULT_COLOR_ATTR ((DEFAULT_BG_COLOR << 4) | DEFAULT_FG_COLOR)

static void _shell_console_putstring(const char *str) {
    syscall(SYSCALL_PUTS, (uint32_t)str, strlen(str), DEFAULT_COLOR_ATTR);
}

static void _shell_console_putchar(char c) {
    syscall(SYSCALL_PUTS_CHAR, (uint32_t)c, DEFAULT_COLOR_ATTR, 0);
}

CurrentDirectoryState cwd_state; 
uint8_t fs_op_buffer[BLOCK_SIZE * 4];

void init_cwd(uint32_t root_inode_num) {
    cwd_state.current_inode = root_inode_num;
    // Using project's strncpy(src, dest, size)
    strncpy("/", cwd_state.current_path, PATH_MAX - 1); 
    cwd_state.current_path[PATH_MAX -1] = '\0'; 
}

void hello_world() {
    _shell_console_putstring("Hello, World from user-space command!\n");
}

bool parse_path_basename(const char *full_path, char *parent_path_buf, char *name_buf) {
    if (!full_path || !parent_path_buf || !name_buf) return false;
    parent_path_buf[0] = '\0';
    name_buf[0] = '\0';

    int len = strlen(full_path);
    if (len == 0) return false;

    char path_copy[PATH_MAX];
    // Use project's strncpy(src, dest, size)
    strncpy(full_path, path_copy, PATH_MAX -1); 
    path_copy[PATH_MAX - 1] = '\0';

    while (len > 1 && path_copy[len - 1] == '/') {
        path_copy[len - 1] = '\0';
        len--;
    }

    if (strcmp(path_copy, "/", 2) == 0 && len == 1) {
        strncpy("/", parent_path_buf, PATH_MAX-1); 
        parent_path_buf[PATH_MAX-1] = '\0'; 
        strncpy(".", name_buf, FILENAME_MAX-1); 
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
        parent_path_buf[PATH_MAX-1] = '\0';
        strncpy(path_copy, name_buf, FILENAME_MAX-1);
        name_buf[FILENAME_MAX-1] = '\0';
    } else { 
        int name_len_val = len - (last_slash_idx + 1);
        if (name_len_val > 0) {
            strncpy(path_copy + last_slash_idx + 1, name_buf, (name_len_val >= FILENAME_MAX-1) ? FILENAME_MAX - 2 : name_len_val);
            name_buf[(name_len_val >= FILENAME_MAX-1) ? FILENAME_MAX - 2 : name_len_val] = '\0';
        } else {
            name_buf[0] = '\0'; 
        }

        if (last_slash_idx == 0) { 
            strncpy("/", parent_path_buf, PATH_MAX-1);
            parent_path_buf[PATH_MAX-1] = '\0';
        } else { 
            path_copy[last_slash_idx] = '\0'; 
            strncpy(path_copy, parent_path_buf, PATH_MAX-1);
            parent_path_buf[PATH_MAX-1] = '\0';
        }
    }
    return true;
}

bool get_inode_from_path(const char *path_str, uint32_t base_inode_num,
                         uint32_t *result_inode_num, bool *is_dir_result, char *out_final_name_component) {
    if (!path_str || !result_inode_num || !is_dir_result) return false;
    if (out_final_name_component) out_final_name_component[0] = '\0';

    char path_to_process[PATH_MAX];
    // Use project's strncpy(src, dest, size)
    strncpy(path_str, path_to_process, PATH_MAX-1); 
    path_to_process[PATH_MAX - 1] = '\0';

    uint32_t current_inode_num;
    bool current_is_dir; 

    char *p_iterator = path_to_process;
    char *next_token = path_to_process;

    if (path_to_process[0] == '/') {
        current_inode_num = EXT2_ROOT_INO;
        current_is_dir = true; 
        next_token++;
        while(*next_token == '/') next_token++; 
    } else {
        current_inode_num = base_inode_num;
        current_is_dir = true; 
    }
    
    if (*next_token == '\0') { 
        if (strcmp(path_str, "/", 2) == 0 || strcmp(path_str, ".", 2) == 0 || strlen(path_str) == 0 ) {
            *result_inode_num = current_inode_num;
            *is_dir_result = current_is_dir; 
            if (out_final_name_component) strncpy(".", out_final_name_component, FILENAME_MAX-1);
            return true;
        }
    }

    char token_buffer[FILENAME_MAX];
    p_iterator = next_token;

    while (*p_iterator != '\0') {
        if (!current_is_dir) { 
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
        
        p_iterator = next_token;
        while(*p_iterator == '/') p_iterator++; 

        if (token_len == 0) continue; 
        if (strcmp(token_buffer, ".", 2) == 0 && token_len == 1) { 
            if (out_final_name_component && *p_iterator == '\0') strncpy(token_buffer, out_final_name_component, FILENAME_MAX-1);
            continue; 
        }

        struct EXT2DriverRequest dir_req;
        dir_req.parent_inode = current_inode_num; 
        dir_req.name = "."; 
        dir_req.name_len = 1;
        dir_req.buf = fs_op_buffer;
        dir_req.buffer_size = sizeof(fs_op_buffer);

        int8_t status_read_dir;
        syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&dir_req, (uint32_t)&status_read_dir, 0);

        if (status_read_dir != 0) {
            return false; 
        }

        struct EXT2DirectoryEntry *entry_iter = (struct EXT2DirectoryEntry *)dir_req.buf;
        uint16_t offset = 0;
        bool found_token = false;
        uint32_t dir_content_actual_size = BLOCK_SIZE; 

        while (offset < dir_content_actual_size) {
            if (entry_iter->inode == 0 && entry_iter->rec_len == 0) break; 
            if (entry_iter->rec_len == 0) break; 
            
            char *entry_name = (char*)((uint8_t*)entry_iter + sizeof(struct EXT2DirectoryEntry));

            if (entry_iter->inode != 0 && entry_iter->name_len == token_len && 
                memcmp(entry_name, token_buffer, token_len) == 0) {
                current_inode_num = entry_iter->inode;
                current_is_dir = (entry_iter->file_type == EXT2_FT_DIR);
                found_token = true;
                if (out_final_name_component && *p_iterator == '\0') strncpy(token_buffer, out_final_name_component, FILENAME_MAX-1);
                break;
            }
            
            offset += entry_iter->rec_len;
            if (offset >= dir_content_actual_size) break;
            entry_iter = (struct EXT2DirectoryEntry *)(dir_req.buf + offset);
        }

        if (!found_token) return false; 
    }

    *result_inode_num = current_inode_num;
    *is_dir_result = current_is_dir; 
    if (out_final_name_component && out_final_name_component[0] == '\0') {
         if ((strcmp(path_str, "/", 2) == 0 && strlen(path_str) == 1) || 
             (strcmp(path_str, ".", 2) == 0 && strlen(path_str) == 1) || 
             strlen(path_str) == 0) {
            strncpy(".", out_final_name_component, FILENAME_MAX-1);
        } else { 
            char temp_parent[PATH_MAX], temp_name[FILENAME_MAX];
            if (parse_path_basename(path_str, temp_parent, temp_name)) {
                strncpy(temp_name, out_final_name_component, FILENAME_MAX - 1);
            }
        }
    }
    return true;
}

void cmd_cd(const char *path) {
    // Handle special cases
    if (!path || strlen(path) == 0) {
        return; // No path specified, stay in current directory
    }

    // Simple case: absolute path starting with /
    if (path[0] == '/') {
        uint32_t target_inode_num;
        bool is_target_dir;
        
        if (get_inode_from_path(path, EXT2_ROOT_INO, &target_inode_num, &is_target_dir, NULL)) {
            if (is_target_dir) {
                cwd_state.current_inode = target_inode_num;
                strncpy(path, cwd_state.current_path, PATH_MAX - 1);
                cwd_state.current_path[PATH_MAX-1] = '\0';
                return;
            } else {
                _shell_console_putstring("cd: '"); _shell_console_putstring(path); _shell_console_putstring("' bukan direktori.\n");
                return;
            }
        } else {
            _shell_console_putstring("cd: Path '"); _shell_console_putstring(path); _shell_console_putstring("' tidak ditemukan.\n");
            return;
        }
    }

    // For relative paths, we need to read the current directory to find the target
    struct EXT2DriverRequest dir_req = {
        .buf = fs_op_buffer,
        .buffer_size = sizeof(fs_op_buffer),
        .is_directory = true,
        .name = (char*)path,
        .name_len = strlen(path),
        .parent_inode = cwd_state.current_inode
    };

    int8_t retcode;
    syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&dir_req, (uint32_t)&retcode, 0);

    if (retcode == 1) {
        _shell_console_putstring("cd: '"); _shell_console_putstring(path); _shell_console_putstring("' bukan direktori.\n");
        return;
    } else if (retcode == 2) {
        _shell_console_putstring("cd: direktori '"); _shell_console_putstring(path); _shell_console_putstring("' tidak ditemukan.\n");
        return;
    } else if (retcode == 3 || retcode == 4) {
        _shell_console_putstring("cd: parent folder invalid.\n");
        return;
    } else if (retcode == -1) {
        _shell_console_putstring("cd: directory table may be too large.\n");
        return;
    }

    // Parse the directory entries to find the current and parent inodes
    struct EXT2DirectoryEntry* entry = (struct EXT2DirectoryEntry*) fs_op_buffer;


    cwd_state.current_inode = entry->inode;
    // Update current working directory based on the path
    if (strcmp(path, ".", 2) == 0 && strlen(path) == 1) {
        // Stay in current directory
        return;
    } else if (strcmp(path, "..", 3) == 0 && strlen(path) == 2) {
        // Go to parent directory
        // Update path string - remove last component
        int len = strlen(cwd_state.current_path);
        if (len > 1) { // Not root directory
            // Find last slash and truncate there
            for (int i = len - 1; i >= 0; i--) {
                if (cwd_state.current_path[i] == '/') {
                    cwd_state.current_path[i == 0 ? 1 : i] = '\0'; 
                    break;
                }
            }
        }
    } else {
        // Regular directory name - change to subdirectory
        int current_len = strlen(cwd_state.current_path);
        
        // Add slash if needed (and not root)
        if (current_len > 0 && cwd_state.current_path[current_len - 1] != '/' && (current_len + 1 < PATH_MAX)) {
            cwd_state.current_path[current_len++] = '/';
            cwd_state.current_path[current_len] = '\0';
        }
        
        // Add directory name
        if (current_len + strlen(path) < PATH_MAX) {
            append(cwd_state.current_path, path, cwd_state.current_path);
            cwd_state.current_path[PATH_MAX-1] = '\0';
        } else {
            _shell_console_putstring("cd: Path too long.\n"); 
            return;
        }
    }
}

void cmd_ls(void) {
    struct EXT2DriverRequest req;
    req.parent_inode = cwd_state.current_inode;
    req.name = "."; 
    req.name_len = 1;
    req.buf = fs_op_buffer;
    req.buffer_size = sizeof(fs_op_buffer);

    int8_t status_ls;
    syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&req, (uint32_t)&status_ls, 0);

    if (status_ls != 0) {
        _shell_console_putstring("ls: Gagal membaca direktori.\n");
        return;
    }

    uint32_t dir_content_size = BLOCK_SIZE; 
    if (req.buffer_size > 0 && req.buffer_size <= sizeof(fs_op_buffer)) dir_content_size = req.buffer_size;

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)req.buf;
    uint16_t offset = 0;

    while (offset < dir_content_size) {
        if (entry->inode == 0 && entry->rec_len == 0) break; 
        if (entry->rec_len == 0) break; 

        if(entry->inode != 0) { 
            char *name = (char*)((uint8_t*)entry + sizeof(struct EXT2DirectoryEntry));
            for (int i = 0; i < entry->name_len; ++i) {
                _shell_console_putchar(name[i]);
            }

            if (entry->file_type == EXT2_FT_DIR) {
                _shell_console_putchar('/');
            }
            _shell_console_putchar('\n');
        }
        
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

    int8_t status_mkdir;
    syscall(SYSCALL_WRITE_FILE, (uint32_t)&req, (uint32_t)&status_mkdir, 0);

    if (status_mkdir != 0) {
        _shell_console_putstring("mkdir: Gagal membuat direktori '");
        _shell_console_putstring(dirname);
        _shell_console_putstring("'. Error: "); _shell_console_putchar(status_mkdir+'0');_shell_console_putchar('\n');
    }
}

void cmd_cat(const char *path_str) {
    if (!path_str || strlen(path_str) == 0) {
        _shell_console_putstring("cat: Invalid Argument\n");
        _shell_console_putstring("cat: cat <file_name>\n");
        return;
    }

    uint32_t arg_len = strlen(path_str);
    char entry_name[256];
    memcpy(entry_name, path_str, arg_len);
    entry_name[arg_len] = '\0';

    struct EXT2DriverRequest request = {
        .buf = fs_op_buffer,
        .buffer_size = sizeof(fs_op_buffer),
        .name = entry_name,
        .name_len = arg_len,
        .parent_inode = cwd_state.current_inode,
        .is_directory = false,
    };

    int8_t retcode;
    syscall(SYSCALL_READ_FILE, (uint32_t)&request, (uint32_t)&retcode, 0);

    if (retcode == 0) {
        char* content_ptr = (char*)fs_op_buffer;
        
        // Null-terminate the buffer to ensure safe string operations
        fs_op_buffer[sizeof(fs_op_buffer) - 1] = '\0';
        
        // Print the content as a string
        _shell_console_putstring(content_ptr);
        _shell_console_putchar('\n');
    } else if (retcode == 1) {
        _shell_console_putstring("cat: ");
        _shell_console_putstring(path_str);
        _shell_console_putstring(": is an invalid file type\n");
    } else if (retcode == 2) {
        _shell_console_putstring("cat: ");
        _shell_console_putstring(path_str);
        _shell_console_putstring(": file size too large\n");
    } else if (retcode == 3 || retcode == 4) {
        _shell_console_putstring("cat: ");
        _shell_console_putstring(path_str);
        _shell_console_putstring(": file not found\n");
    } else {
        _shell_console_putstring("cat: ");
        _shell_console_putstring(path_str);
        _shell_console_putstring(": unknown error\n");
    }
}

void cmd_cp(const char *source_path_str, const char *dest_path_str) {
    uint32_t src_inode_num, src_parent_inode_for_read;
    bool src_is_dir, src_parent_is_dir_for_read;
    char src_parent_p[PATH_MAX], src_name_f[FILENAME_MAX];
    uint32_t actual_src_file_size = 0; 

    if (!get_inode_from_path(source_path_str, cwd_state.current_inode, &src_inode_num, &src_is_dir, NULL)) {
        _shell_console_putstring("cp: sumber '"); _shell_console_putstring(source_path_str); _shell_console_putstring("' tidak ditemukan.\n"); return;
    }
    if (src_is_dir) {
        _shell_console_putstring("cp: Copy direktori belum didukung.\n"); return;
    }

    if (!parse_path_basename(source_path_str, src_parent_p, src_name_f)) { return; }
    if (!get_inode_from_path(src_parent_p, cwd_state.current_inode, &src_parent_inode_for_read, &src_parent_is_dir_for_read, NULL) || !src_parent_is_dir_for_read) {
         _shell_console_putstring("cp: Parent sumber tidak valid.\n"); return;
    }

    struct EXT2DriverRequest read_src_req;
    read_src_req.parent_inode = src_parent_inode_for_read;
    read_src_req.name = src_name_f;
    read_src_req.name_len = strlen(src_name_f);
    read_src_req.buf = fs_op_buffer; 
    read_src_req.buffer_size = sizeof(fs_op_buffer);

    int8_t status_read_src;
    syscall(SYSCALL_READ_FILE, (uint32_t)&read_src_req, (uint32_t)&status_read_src, 0);

    if (status_read_src != 0) {
        _shell_console_putstring("cp: Gagal membaca sumber '"); _shell_console_putstring(source_path_str); _shell_console_putstring("'.\n"); return;
    }
    actual_src_file_size = read_src_req.buffer_size; 

    char dest_parent_p[PATH_MAX], dest_name_f[FILENAME_MAX];
    uint32_t dest_parent_inode_num_for_write, dest_check_inode;
    bool dest_parent_is_dir_for_write, dest_check_is_dir;
    
    if (get_inode_from_path(dest_path_str, cwd_state.current_inode, &dest_check_inode, &dest_check_is_dir, NULL)) {
        if (dest_check_is_dir) { 
            dest_parent_inode_num_for_write = dest_check_inode;
            // Use project's strncpy(src, dest, size)
            strncpy(src_name_f, dest_name_f, FILENAME_MAX - 1); 
            dest_name_f[FILENAME_MAX - 1] = '\0';
        } else { 
            if (!parse_path_basename(dest_path_str, dest_parent_p, dest_name_f)) { return; }
            if (!get_inode_from_path(dest_parent_p, cwd_state.current_inode, &dest_parent_inode_num_for_write, &dest_parent_is_dir_for_write, NULL) || !dest_parent_is_dir_for_write) {
                _shell_console_putstring("cp: Parent tujuan tidak valid.\n"); return;
            }
        }
    } else { 
        if (!parse_path_basename(dest_path_str, dest_parent_p, dest_name_f)) { return; }
        if (!get_inode_from_path(dest_parent_p, cwd_state.current_inode, &dest_parent_inode_num_for_write, &dest_parent_is_dir_for_write, NULL) || !dest_parent_is_dir_for_write) {
            _shell_console_putstring("cp: Parent tujuan tidak ditemukan/valid.\n"); return;
        }
    }
     if (strlen(dest_name_f) == 0 && dest_check_is_dir) { 
        strncpy(src_name_f, dest_name_f, FILENAME_MAX -1); 
        dest_name_f[FILENAME_MAX - 1] = '\0';
    }

    struct EXT2DriverRequest write_dest_req;
    write_dest_req.parent_inode = dest_parent_inode_num_for_write;
    write_dest_req.name = dest_name_f;
    write_dest_req.name_len = strlen(dest_name_f);
    write_dest_req.is_directory = false; 
    write_dest_req.buf = read_src_req.buf; 
    write_dest_req.buffer_size = actual_src_file_size; 

    int8_t status_write_dest;
    syscall(SYSCALL_WRITE_FILE, (uint32_t)&write_dest_req, (uint32_t)&status_write_dest, 0);

    if (status_write_dest != 0) {
        _shell_console_putstring("cp: Gagal menulis ke tujuan '"); _shell_console_putstring(dest_path_str); 
        _shell_console_putstring("'. Error: "); _shell_console_putchar(status_write_dest+'0'); _shell_console_putchar('\n');
    }
}

void cmd_rm(const char *path_str) {
    char parent_p[PATH_MAX], name_f[FILENAME_MAX];
    uint32_t parent_inode_num, target_inode_num; 
    bool parent_is_dir, target_is_dir;

    if (!parse_path_basename(path_str, parent_p, name_f)) { return; }
    if (strcmp(name_f, ".", 2) == 0 || strcmp(name_f, "..", 3) == 0) {
        _shell_console_putstring("rm: tidak dapat menghapus '.' atau '..'\n"); return;
    }

    if (!get_inode_from_path(parent_p, cwd_state.current_inode, &parent_inode_num, &parent_is_dir, NULL) || !parent_is_dir) {
        _shell_console_putstring("rm: Direktori induk dari '"); _shell_console_putstring(path_str); _shell_console_putstring("' tidak valid.\n"); return;
    }
    
    if (!get_inode_from_path(path_str, cwd_state.current_inode, &target_inode_num, &target_is_dir, NULL)) {
        _shell_console_putstring("rm: '"); _shell_console_putstring(path_str); _shell_console_putstring("': No such file or directory.\n"); return;
    }

    struct EXT2DriverRequest del_req;
    del_req.parent_inode = parent_inode_num; 
    del_req.name = name_f;                   
    del_req.name_len = strlen(name_f);
    del_req.is_directory = target_is_dir;    

    int8_t del_status;
    syscall(SYSCALL_DELETE_ENTRY, (uint32_t)&del_req, (uint32_t)&del_status, 0);

    if (del_status != 0) {
        _shell_console_putstring("rm: Gagal menghapus '"); _shell_console_putstring(path_str);
        if (del_status == 2 && target_is_dir) _shell_console_putstring("': Directory not empty.\n");
        else if (del_status == 1 ) _shell_console_putstring("': Not found or parent invalid.\n");
        else { _shell_console_putstring("'. Error: "); _shell_console_putchar(del_status+'0'); _shell_console_putchar('\n');}
    }
}

void cmd_mv(const char *source_path_str, const char *dest_path_str) {
    _shell_console_putstring("mv: (mensimulasikan sebagai cp lalu rm)\n");
    
    cmd_cp(source_path_str, dest_path_str);

    uint32_t dest_check_inode;
    bool dest_check_is_dir;
    char actual_dest_created_path[PATH_MAX];
    
    uint32_t temp_dest_inode;
    bool temp_dest_is_dir;
    if (get_inode_from_path(dest_path_str, cwd_state.current_inode, &temp_dest_inode, &temp_dest_is_dir, NULL) && temp_dest_is_dir) {
        char src_name_only[FILENAME_MAX];
        char temp_parent[PATH_MAX];
        parse_path_basename(source_path_str, temp_parent, src_name_only);
        
        strncpy(dest_path_str, actual_dest_created_path, PATH_MAX - 1);
        actual_dest_created_path[PATH_MAX - 1] = '\0';
        int len = strlen(actual_dest_created_path);
        if (len > 0 && actual_dest_created_path[len-1] != '/' && (len + 1 < PATH_MAX) ) {
            actual_dest_created_path[len++] = '/';
        }
        actual_dest_created_path[len] = '\0';
        if(strlen(actual_dest_created_path) + strlen(src_name_only) < PATH_MAX) {
            append(actual_dest_created_path, src_name_only, actual_dest_created_path);
        } else {
             _shell_console_putstring("mv: path tujuan terlalu panjang.\n"); return;
        }
    } else {
        strncpy(dest_path_str, actual_dest_created_path, PATH_MAX - 1);
        actual_dest_created_path[PATH_MAX - 1] = '\0';
    }

    if (get_inode_from_path(actual_dest_created_path, cwd_state.current_inode, &dest_check_inode, &dest_check_is_dir, NULL)) {
        cmd_rm(source_path_str); 
    } else {
        _shell_console_putstring("mv: Operasi copy sepertinya gagal (tujuan '");
        _shell_console_putstring(actual_dest_created_path);
        _shell_console_putstring("' tidak ditemukan). Sumber tidak dihapus.\n");
    }
}

void cmd_print_directory_contents(uint32_t dir_inode_num, const char *dir_path, int depth) {
    struct EXT2DriverRequest dir_req;
    dir_req.parent_inode = dir_inode_num;
    dir_req.name = "."; 
    dir_req.name_len = 1;
    dir_req.buf = fs_op_buffer;
    dir_req.buffer_size = sizeof(fs_op_buffer);

    int8_t status_print_dir;
    syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&dir_req, (uint32_t)&status_print_dir, 0);

    if (status_print_dir != 0) {
        return; 
    }

    uint32_t dir_content_size = BLOCK_SIZE; 
    if(dir_req.buffer_size > 0 && dir_req.buffer_size <= sizeof(fs_op_buffer)) dir_content_size = dir_req.buffer_size;
    
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_req.buf;
    uint16_t offset = 0;

    while (offset < dir_content_size) {
        if (entry->inode == 0 && entry->rec_len == 0) break;
        if (entry->rec_len == 0) break;
        
        if (entry->inode != 0) { 
            char *entry_name = (char*)((uint8_t*)entry + sizeof(struct EXT2DirectoryEntry));

            // Skip . and .. entries
            if (!(entry_name[0] == '.' && (entry->name_len == 1 || (entry->name_len == 2 && entry_name[1] == '.')))) {
                // Print indentation based on depth
                for (int i = 0; i < depth; i++) {
                    _shell_console_putstring("  ");
                }

                _shell_console_putstring(dir_path);
                if (strlen(dir_path) > 1 && dir_path[strlen(dir_path) - 1] != '/') {
                    _shell_console_putstring("/");
                }

                char temp_entry_name[FILENAME_MAX];
                strncpy(entry_name, temp_entry_name, entry->name_len);
                temp_entry_name[entry->name_len] = '\0';
                _shell_console_putstring(temp_entry_name);

                if (entry->file_type == EXT2_FT_DIR) {
                    _shell_console_putstring("/");
                }
                _shell_console_putstring("\n");

                // Recursively print subdirectory contents
                if (entry->file_type == EXT2_FT_DIR) {
                    char sub_path[PATH_MAX];
                    strncpy(dir_path, sub_path, PATH_MAX - 1);
                    sub_path[PATH_MAX-1] = '\0';
                    int sub_path_len = strlen(sub_path);

                    if (sub_path_len == 1 && sub_path[0] == '/') {
                    } else if (sub_path_len > 0 && sub_path[sub_path_len - 1] != '/') {
                        if (sub_path_len < PATH_MAX -1) sub_path[sub_path_len++] = '/';
                    } else if (sub_path_len == 0) {
                        if (sub_path_len < PATH_MAX -1) sub_path[sub_path_len++] = '/';
                    }
                    sub_path[sub_path_len] = '\0';

                    if (strlen(sub_path) + entry->name_len < PATH_MAX) {
                        append(sub_path, temp_entry_name, sub_path);
                        cmd_print_directory_contents(entry->inode, sub_path, depth + 1);
                    }
                }
            }
        }
        offset += entry->rec_len;
        if (offset >= dir_content_size ) break;
        entry = (struct EXT2DirectoryEntry *)(dir_req.buf + offset);
    }
}


void cmd_find_recursive(const char *name_to_find, uint32_t current_dir_inode_num, const char *current_fs_path) {
    struct EXT2DriverRequest dir_req;
    dir_req.parent_inode = current_dir_inode_num;
    dir_req.name = "."; 
    dir_req.name_len = 1;
    dir_req.buf = fs_op_buffer;
    dir_req.buffer_size = sizeof(fs_op_buffer);

    int8_t status_find_rec_read_dir;
    syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&dir_req, (uint32_t)&status_find_rec_read_dir, 0);

    if (status_find_rec_read_dir != 0) {
        return; 
    }

    uint32_t dir_content_size = BLOCK_SIZE; 
    if(dir_req.buffer_size > 0 && dir_req.buffer_size <= sizeof(fs_op_buffer)) dir_content_size = dir_req.buffer_size;
    
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_req.buf;
    uint16_t offset = 0;

    while (offset < dir_content_size) {
        if (entry->inode == 0 && entry->rec_len == 0) break;
        if (entry->rec_len == 0) break;
        
        if (entry->inode != 0) { 
            char *entry_name = (char*)((uint8_t*)entry + sizeof(struct EXT2DirectoryEntry));

            if (entry->name_len == strlen(name_to_find) && memcmp(entry_name, name_to_find, strlen(name_to_find)) == 0) {
                _shell_console_putstring(current_fs_path);
                int path_len = strlen(current_fs_path);
                if (path_len > 0 && current_fs_path[path_len - 1] != '/') {
                    _shell_console_putstring("/");
                } else if (path_len == 1 && current_fs_path[0] == '/'){ 
                } else if (path_len == 0) { 
                     _shell_console_putstring("/");
                }

                char temp_entry_name[FILENAME_MAX];
                strncpy(entry_name, temp_entry_name, entry->name_len);
                temp_entry_name[entry->name_len] = '\0';
                _shell_console_putstring(temp_entry_name);
                _shell_console_putstring("\n");

                // If found item is a directory, print all its contents using DFS
                if (entry->file_type == EXT2_FT_DIR) {
                    char found_path[PATH_MAX];
                    strncpy(current_fs_path, found_path, PATH_MAX - 1);
                    found_path[PATH_MAX-1] = '\0';
                    int found_path_len = strlen(found_path);

                    if (found_path_len == 1 && found_path[0] == '/') {
                    } else if (found_path_len > 0 && found_path[found_path_len - 1] != '/') {
                        if (found_path_len < PATH_MAX -1) found_path[found_path_len++] = '/';
                    } else if (found_path_len == 0) {
                        if (found_path_len < PATH_MAX -1) found_path[found_path_len++] = '/';
                    }
                    found_path[found_path_len] = '\0';

                    if (strlen(found_path) + entry->name_len < PATH_MAX) {
                        append(found_path, temp_entry_name, found_path);
                        cmd_print_directory_contents(entry->inode, found_path, 1);
                    }
                }
            }

            if (entry->file_type == EXT2_FT_DIR &&
                !(entry_name[0] == '.' && (entry->name_len == 1 || (entry->name_len == 2 && entry_name[1] == '.')))) {
                
                char next_path[PATH_MAX];
                strncpy(current_fs_path, next_path, PATH_MAX - 1);
                next_path[PATH_MAX-1] = '\0';
                int len_next_path = strlen(next_path);

                if (len_next_path == 1 && next_path[0] == '/') {
                } else if (len_next_path > 0 && next_path[len_next_path - 1] != '/') {
                    if (len_next_path < PATH_MAX -1) next_path[len_next_path++] = '/';
                } else if (len_next_path == 0) {
                    if (len_next_path < PATH_MAX -1) next_path[len_next_path++] = '/';
                }
                next_path[len_next_path] = '\0'; 
            
                if (strlen(next_path) + entry->name_len < PATH_MAX) {
                    char temp_entry_name_find[FILENAME_MAX];
                    strncpy(entry_name, temp_entry_name_find, entry->name_len); 
                    temp_entry_name_find[entry->name_len] = '\0';
                    append(next_path, temp_entry_name_find, next_path); 
                    cmd_find_recursive(name_to_find, entry->inode, next_path);
                }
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