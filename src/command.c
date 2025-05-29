#include "header/command/command.h"
#include "header/stdlib/string.h"   
#include "header/filesystem/ext2.h" 
#include "header/common.h"

extern void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

static void _shell_console_putstring(const char *str) {
    syscall(SYSCALL_PUTS, (uint32_t)str, strlen(str), DEFAULT_COLOR_ATTR);
}

static void _shell_console_putchar(char c) {
    syscall(SYSCALL_PUTS_CHAR, (uint32_t)c, DEFAULT_COLOR_ATTR, 0);
}

void shell_putint(int num) {
    char buffer[12]; // Enough for 32-bit int
    int len = 0;
    if (num < 0) {
        // shell_putchar('-');
        _shell_console_putchar('-');
        num = -num;
    }
    do {
        buffer[len++] = (num % 10) + '0';
        num /= 10;
    } while (num > 0);
    
    for (int i = len - 1; i >= 0; i--) {
        _shell_console_putchar(buffer[i]);
    }
}

CurrentDirectoryState cwd_state; 
uint8_t fs_op_buffer[BLOCK_SIZE * 60];
void *dynamic_buffer;

void init_cwd(uint32_t root_inode_num) {
    cwd_state.current_inode = root_inode_num;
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

    int original_full_path_len = strlen(full_path);
    if (original_full_path_len == 0 && !(full_path[0] == '/' && original_full_path_len ==1) ) {
        if (original_full_path_len == 0) return false;
    }


    char path_copy[PATH_MAX];
    int len_to_copy = original_full_path_len;
    if (len_to_copy >= PATH_MAX) {
        len_to_copy = PATH_MAX - 1;
    }
    memcpy(path_copy, full_path, len_to_copy);
    path_copy[len_to_copy] = '\0';

    int current_len_of_path_copy = strlen(path_copy);

    while (current_len_of_path_copy > 1 && path_copy[current_len_of_path_copy - 1] == '/') {
        path_copy[current_len_of_path_copy - 1] = '\0';
        current_len_of_path_copy--;
    }

    if (strcmp(path_copy, "/", 2) == 0 && current_len_of_path_copy == 1) {
        parent_path_buf[0] = '/';
        parent_path_buf[1] = '\0';
        name_buf[0] = '.';
        name_buf[1] = '\0';
        return true;
    }

    int last_slash_idx = -1;
    for (int i = current_len_of_path_copy - 1; i >= 0; --i) {
        if (path_copy[i] == '/') {
            last_slash_idx = i;
            break;
        }
    }

    if (last_slash_idx == -1) {
        parent_path_buf[0] = '.';
        parent_path_buf[1] = '\0';

        int i_name;
        for (i_name = 0; i_name < (FILENAME_MAX - 1) && path_copy[i_name] != '\0'; ++i_name) {
            name_buf[i_name] = path_copy[i_name];
        }
        name_buf[i_name] = '\0'; 
    } else {
        int name_start_idx = last_slash_idx + 1;
        int i_name_buf = 0;
        for (int i_path = name_start_idx; path_copy[i_path] != '\0' && i_name_buf < (FILENAME_MAX - 1); ++i_path, ++i_name_buf) {
            name_buf[i_name_buf] = path_copy[i_path];
        }
        name_buf[i_name_buf] = '\0';

        if (last_slash_idx == 0) {
            parent_path_buf[0] = '/';
            parent_path_buf[1] = '\0';
        } else {
            int i_parent_buf;
            for (i_parent_buf = 0; i_parent_buf < last_slash_idx && i_parent_buf < (PATH_MAX - 1); ++i_parent_buf) {
                parent_path_buf[i_parent_buf] = path_copy[i_parent_buf];
            }
            parent_path_buf[i_parent_buf] = '\0';
        }
    }
    return true;
}

bool get_inode_from_path(const char *path_str, uint32_t base_inode_num,
                         uint32_t *result_inode_num, bool *is_dir_result, char *out_final_name_component) {
    if (!path_str || !result_inode_num || !is_dir_result) return false;
    if (out_final_name_component) out_final_name_component[0] = '\0';

    uint32_t current_processing_inode;
    bool current_processing_is_dir;

    uint32_t initial_inode_to_validate;
    char path_remainder_to_parse[PATH_MAX];

    if (path_str[0] == '/') {
        initial_inode_to_validate = EXT2_ROOT_INO;
        const char* p = path_str; // p is const char*
        while (*p == '/') p++;
        strncpy(p, path_remainder_to_parse, PATH_MAX - 1); 
        path_remainder_to_parse[PATH_MAX-1] = '\0';
        size_t len_p_copy = strlen(p); 
        if (len_p_copy < PATH_MAX-1) path_remainder_to_parse[len_p_copy] = '\0'; else path_remainder_to_parse[PATH_MAX-1] = '\0';


    } else {
        initial_inode_to_validate = base_inode_num;
        strncpy(path_str, path_remainder_to_parse, PATH_MAX - 1);
        path_remainder_to_parse[PATH_MAX-1] = '\0';
        size_t len_path_str_copy = strlen(path_str);
        if (len_path_str_copy < PATH_MAX-1) path_remainder_to_parse[len_path_str_copy] = '\0'; else path_remainder_to_parse[PATH_MAX-1] = '\0';
    }

    uint8_t validation_buffer[BLOCK_SIZE];
    struct EXT2DriverRequest validation_req;
    validation_req.parent_inode = initial_inode_to_validate;
    validation_req.name = ".";
    validation_req.name_len = 1;
    validation_req.buf = validation_buffer;
    validation_req.buffer_size = sizeof(validation_buffer);
    int8_t validation_status;
    syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&validation_req, (uint32_t)&validation_status, 0);

    if (validation_status != 0) {
        return false;
    }
    current_processing_inode = initial_inode_to_validate;
    current_processing_is_dir = true;


    if (path_remainder_to_parse[0] == '\0') {
        *result_inode_num = current_processing_inode;
        *is_dir_result = current_processing_is_dir;
        if (out_final_name_component) {
            char temp_p[PATH_MAX], temp_n[FILENAME_MAX];
            if(parse_path_basename(path_str, temp_p, temp_n)) {
                strncpy(temp_n, out_final_name_component, FILENAME_MAX-1);
                out_final_name_component[FILENAME_MAX-1]='\0';
                size_t len_tn = strlen(temp_n); if(len_tn < FILENAME_MAX-1) out_final_name_component[len_tn] = '\0'; else if (FILENAME_MAX>0 && len_tn == 0) out_final_name_component[0]='\0';
            } else {
                strncpy(".", out_final_name_component, FILENAME_MAX-1); // Default to "."
                out_final_name_component[FILENAME_MAX-1]='\0';
                if(FILENAME_MAX > 1) out_final_name_component[1] = '\0'; else if (FILENAME_MAX > 0) out_final_name_component[0]='\0';
            }
        }
        return true;
    }

    char *p_current_segment = path_remainder_to_parse;
    char token_buffer[FILENAME_MAX];

    while (*p_current_segment != '\0') {
        if (!current_processing_is_dir) {
            return false;
        }

        char *p_next_slash = p_current_segment;
        while (*p_next_slash != '\0' && *p_next_slash != '/') {
            p_next_slash++;
        }
        int token_len = p_next_slash - p_current_segment;

        if (token_len == 0) {
            p_current_segment = p_next_slash;
            while (*p_current_segment == '/') p_current_segment++;
            continue;
        }

        if (token_len >= FILENAME_MAX) token_len = FILENAME_MAX - 1; 

        int k_token;
        for(k_token=0; k_token < token_len; ++k_token) {
            token_buffer[k_token] = p_current_segment[k_token];
        }
        token_buffer[k_token] = '\0'; 

        p_current_segment = p_next_slash;
        while (*p_current_segment == '/') p_current_segment++;


        if (strcmp(token_buffer, ".", 2) == 0 && token_len == 1) {
            if (*p_current_segment == '\0' && out_final_name_component) { // If "." is the last component
                strncpy(".", out_final_name_component, FILENAME_MAX-1);
                out_final_name_component[FILENAME_MAX-1]='\0';
                if(FILENAME_MAX > 1) out_final_name_component[1] = '\0'; else if (FILENAME_MAX > 0) out_final_name_component[0]='\0';
            }
            continue;
        }
        
        struct EXT2DriverRequest dir_req; 
        dir_req.parent_inode = current_processing_inode;
        dir_req.name = ".";
        dir_req.name_len = 1;
        dir_req.buf = fs_op_buffer; 
        dir_req.buffer_size = sizeof(fs_op_buffer);
        int8_t status_read_dir;
        syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&dir_req, (uint32_t)&status_read_dir, 0);

        if (status_read_dir != 0) return false;

        struct EXT2DirectoryEntry *entry_iter = (struct EXT2DirectoryEntry *)fs_op_buffer;
        uint32_t offset = 0;
        bool found_token_in_dir = false;
        uint32_t dir_content_size = BLOCK_SIZE;

        while (offset < dir_content_size) {
            if (entry_iter->inode == 0 && entry_iter->rec_len == 0) break;
            if (entry_iter->rec_len == 0) return false; 

            char *entry_name_ptr = (char*)((uint8_t*)entry_iter + sizeof(struct EXT2DirectoryEntry));

            if (entry_iter->inode != 0 && entry_iter->name_len == token_len &&
                memcmp(entry_name_ptr, token_buffer, token_len) == 0) {
                current_processing_inode = entry_iter->inode;
                current_processing_is_dir = (entry_iter->file_type == EXT2_FT_DIR);
                found_token_in_dir = true;

                if (*p_current_segment == '\0' && out_final_name_component) {
                    strncpy(token_buffer, out_final_name_component, FILENAME_MAX-1);
                    out_final_name_component[FILENAME_MAX-1]='\0';
                    size_t len_tb = strlen(token_buffer); if(len_tb < FILENAME_MAX-1) out_final_name_component[len_tb] = '\0'; else if (FILENAME_MAX >0 && len_tb == 0) out_final_name_component[0] = '\0';
                }
                break; 
            }
            offset += entry_iter->rec_len;
            if (offset >= dir_content_size) break;
            entry_iter = (struct EXT2DirectoryEntry *)(fs_op_buffer + offset);
        }
        if (!found_token_in_dir) return false;
    }

    *result_inode_num = current_processing_inode;
    *is_dir_result = current_processing_is_dir;

    if (out_final_name_component && out_final_name_component[0] == '\0') {
        char temp_p[PATH_MAX], temp_n[FILENAME_MAX];
        if(parse_path_basename(path_str, temp_p, temp_n)) { // Use original path_str
            strncpy(temp_n, out_final_name_component, FILENAME_MAX-1);
            out_final_name_component[FILENAME_MAX-1]='\0';
            size_t len_tn = strlen(temp_n); if(len_tn < FILENAME_MAX-1) out_final_name_component[len_tn] = '\0'; else if (FILENAME_MAX >0 && len_tn == 0) out_final_name_component[0] = '\0';
        } else {
            strncpy(".", out_final_name_component, FILENAME_MAX-1);
            out_final_name_component[FILENAME_MAX-1]='\0';
            if(FILENAME_MAX > 1) out_final_name_component[1] = '\0'; else if (FILENAME_MAX > 0) out_final_name_component[0]='\0';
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
                _shell_console_putstring("cd: '"); _shell_console_putstring(path); _shell_console_putstring("' is not a directory.\n");
                return;
            }
        } else {
            _shell_console_putstring("cd: Path '"); _shell_console_putstring(path); _shell_console_putstring("' not found.\n");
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
        _shell_console_putstring("cd: '"); _shell_console_putstring(path); _shell_console_putstring("' is not a directory.\n");
        return;
    } else if (retcode == 2) {
        _shell_console_putstring("cd: directory '"); _shell_console_putstring(path); _shell_console_putstring("' not found.\n");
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
        _shell_console_putstring("ls: failed to read directory.\n");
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
        _shell_console_putstring("mkdir: failed to create directory '");
        _shell_console_putstring(dirname);
        _shell_console_putstring("'. Error: ");
        shell_putint(status_mkdir);
        _shell_console_putchar('\n');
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
    uint32_t actual_bytes_read_for_cat = 0; // Variable to store the size from syscall
    syscall(SYSCALL_READ_FILE, (uint32_t)&request, (uint32_t)&retcode, (uint32_t)&actual_bytes_read_for_cat);

    if (retcode == 0) {
        char* content_ptr = (char*)fs_op_buffer;
        
        uint32_t null_term_pos = actual_bytes_read_for_cat;
        if (null_term_pos >= sizeof(fs_op_buffer)) {
            null_term_pos = sizeof(fs_op_buffer) - 1;
        }
        fs_op_buffer[null_term_pos] = '\0';
        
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
    uint32_t src_inode_num; 
    bool src_is_dir;
    char src_parent_path[PATH_MAX]; memset(src_parent_path, 0, PATH_MAX);
    char src_filename[FILENAME_MAX]; memset(src_filename, 0, FILENAME_MAX);
    
    uint32_t src_parent_inode; 
    bool src_parent_is_dir;

    char dest_parent_path[PATH_MAX]; memset(dest_parent_path, 0, PATH_MAX);
    char dest_filename[FILENAME_MAX]; memset(dest_filename, 0, FILENAME_MAX); 

    uint32_t dest_parent_inode; 
    bool dest_parent_is_dir_resolved = false;
    
    uint32_t dest_target_inode; 
    bool dest_target_is_dir = false;
    char dest_target_name_component[FILENAME_MAX]; memset(dest_target_name_component, 0, FILENAME_MAX);

    uint32_t actual_file_size_read = 0;

    // 1. Validate source path ...
    if (!get_inode_from_path(source_path_str, cwd_state.current_inode, &src_inode_num, &src_is_dir, NULL)) {
        _shell_console_putstring("cp: source '"); _shell_console_putstring(source_path_str); _shell_console_putstring("' not found.\n");
        return;
    }
    if (src_is_dir) {
        _shell_console_putstring("cp: copying directories is not supported.\n");
        return;
    }

    // 2. Parse source path ...
    if (!parse_path_basename(source_path_str, src_parent_path, src_filename)) { 
        _shell_console_putstring("cp: error parsing source path.\n"); return; 
    }
    if (strlen(src_filename) == 0 || strcmp(src_filename, ".", 2) == 0 || strcmp(src_filename, "..", 3) == 0) { 
        _shell_console_putstring("cp: invalid source filename '"); _shell_console_putstring(src_filename); _shell_console_putstring("'.\n"); return; 
    }

    // 3. Get inode of source's parent ...
    uint32_t base_for_src_parent_resolve = (source_path_str[0] == '/') ? EXT2_ROOT_INO : cwd_state.current_inode;
    if (!get_inode_from_path(src_parent_path, base_for_src_parent_resolve, &src_parent_inode, &src_parent_is_dir, NULL) || !src_parent_is_dir) { 
        _shell_console_putstring("cp: source parent directory '"); _shell_console_putstring(src_parent_path); _shell_console_putstring("' is invalid or not found.\n"); return; 
    }

    // 4. Read the source file content ...
    struct EXT2DriverRequest read_req;
    read_req.parent_inode = src_parent_inode; 
    read_req.name         = src_filename;     
    read_req.name_len     = strlen(src_filename);
    read_req.buf          = fs_op_buffer;           
    read_req.buffer_size  = sizeof(fs_op_buffer); 
    read_req.is_directory = false;              
    int8_t read_status;
    uint32_t actual_file_size_from_syscall = 0;

    syscall(SYSCALL_READ_FILE, (uint32_t)&read_req, (uint32_t)&read_status, (uint32_t)&actual_file_size_from_syscall);
    
    if (read_status != 0) { 
        _shell_console_putstring("cp: failed to read source file '"); _shell_console_putstring(source_path_str); 
        _shell_console_putstring("'. Error code: "); _shell_console_putchar(read_status + '0'); _shell_console_putchar('\n'); return; 
    }
    actual_file_size_read = actual_file_size_from_syscall; // NEW WAY

    uint8_t temp_content_buffer[sizeof(fs_op_buffer)];
    if (actual_file_size_read > sizeof(temp_content_buffer)) {
        _shell_console_putstring("cp: source file too large for temporary copy buffer.\n");
        return;
    }
    memcpy(temp_content_buffer, fs_op_buffer, actual_file_size_read);

    // 5. Determine destination parent inode and final destination filename
    uint32_t base_for_dest_resolve = (dest_path_str[0] == '/') ? EXT2_ROOT_INO : cwd_state.current_inode;
    
    // Ensure dest_filename is re-cleared before this crucial block, even if done at top.
    memset(dest_filename, 0, FILENAME_MAX); 
    memset(dest_parent_path, 0, PATH_MAX);

    if (get_inode_from_path(dest_path_str, base_for_dest_resolve, &dest_target_inode, &dest_target_is_dir, dest_target_name_component)) {
        if (dest_target_is_dir) { // Case A
            dest_parent_inode = dest_target_inode; 
            int len_sf = strlen(src_filename);
            if (len_sf < FILENAME_MAX) { memcpy(dest_filename, src_filename, len_sf); dest_filename[len_sf] = '\0'; } 
            else { memcpy(dest_filename, src_filename, FILENAME_MAX - 1); dest_filename[FILENAME_MAX - 1] = '\0'; }
        } else { // Case B
            if (!parse_path_basename(dest_path_str, dest_parent_path, dest_filename)) { /* error */ return; }
            uint32_t base_for_dest_parent_resolve = (dest_path_str[0] == '/') ? EXT2_ROOT_INO : cwd_state.current_inode;
            if (!get_inode_from_path(dest_parent_path, base_for_dest_parent_resolve, &dest_parent_inode, &dest_parent_is_dir_resolved, NULL) || !dest_parent_is_dir_resolved) { /* error */ return; }
        }
    } else { // Case C: dest_path_str does not exist.
        if (!parse_path_basename(dest_path_str, dest_parent_path, dest_filename)) { /* error */ return; }
        
        uint32_t base_for_dest_parent_resolve = (dest_path_str[0] == '/') ? EXT2_ROOT_INO : cwd_state.current_inode;
        if (!get_inode_from_path(dest_parent_path, base_for_dest_parent_resolve, &dest_parent_inode, &dest_parent_is_dir_resolved, NULL) || !dest_parent_is_dir_resolved) { /* error */ return; }
    }
    
    size_t final_dest_name_len = strlen(dest_filename);
    if (final_dest_name_len == 0) { // Fallback if dest_filename somehow ended up empty
        _shell_console_putstring("cp: dest filename empty. Using src name.\n");
        int len_sf = strlen(src_filename);
        if (len_sf < FILENAME_MAX) { memcpy(dest_filename, src_filename, len_sf); dest_filename[len_sf] = '\0'; } 
        else { memcpy(dest_filename, src_filename, FILENAME_MAX - 1); dest_filename[FILENAME_MAX - 1] = '\0'; }
        final_dest_name_len = strlen(dest_filename);
        if (final_dest_name_len == 0) { _shell_console_putstring("cp: final dest filename critically empty!\n"); return; }
    }
    if (strcmp(dest_filename, ".", 2) == 0 || strcmp(dest_filename, "..", 3) == 0) { /* error */ return; }

    // 6. Write the file content
    struct EXT2DriverRequest write_req;
    write_req.parent_inode = dest_parent_inode;    
    write_req.name         = dest_filename;        
    write_req.name_len     = final_dest_name_len;  
    write_req.is_directory = false;                
    write_req.buf          = temp_content_buffer;  // Use the temporary buffer for writing
    write_req.buffer_size  = actual_file_size_read; // Ensure this reflects actual bytes read
    int8_t write_status;
    syscall(SYSCALL_WRITE_FILE, (uint32_t)&write_req, (uint32_t)&write_status, 0);

    if (write_status != 0) {
        _shell_console_putstring("cp: failed to write to destination '");
        _shell_console_putstring(dest_path_str); 
        _shell_console_putstring("'. Error code: "); _shell_console_putchar(write_status + '0'); _shell_console_putchar('\n');
    }
}

void cmd_rm(const char *path_str) {
    char parent_p[PATH_MAX], name_f[FILENAME_MAX];
    uint32_t parent_inode_num, target_inode_num; 
    bool parent_is_dir, target_is_dir;

    if (!parse_path_basename(path_str, parent_p, name_f)) { return; }
    if (strcmp(name_f, ".", 2) == 0 || strcmp(name_f, "..", 3) == 0) {
        _shell_console_putstring("rm: cannot remove '.' or '..'\n"); return;
    }

    if (!get_inode_from_path(parent_p, cwd_state.current_inode, &parent_inode_num, &parent_is_dir, NULL) || !parent_is_dir) {
        _shell_console_putstring("rm: parent of '"); _shell_console_putstring(path_str); _shell_console_putstring("' invalid.\n"); return;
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
        _shell_console_putstring("rm: failed to remove '"); _shell_console_putstring(path_str);
        if (del_status == 2 && target_is_dir) _shell_console_putstring("': Directory not empty.\n");
        else if (del_status == 1 ) _shell_console_putstring("': Not found or parent invalid.\n");
        else { _shell_console_putstring("'. Error: "); _shell_console_putchar(del_status+'0'); _shell_console_putchar('\n');}
    } else{
        _shell_console_putstring("rm: '"); _shell_console_putstring(path_str); _shell_console_putstring("' removed successfully.\n");
    }
}

void cmd_mv(const char *source_path_str, const char *dest_path_str) {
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
            _shell_console_putstring("mv: destination path too long.\n"); return;
        }
    } else {
        strncpy(dest_path_str, actual_dest_created_path, PATH_MAX - 1);
        actual_dest_created_path[PATH_MAX - 1] = '\0';
    }

    if (get_inode_from_path(actual_dest_created_path, cwd_state.current_inode, &dest_check_inode, &dest_check_is_dir, NULL)) {
        cmd_rm(source_path_str); 
    } else {
        _shell_console_putstring("mv: '");
        _shell_console_putstring(actual_dest_created_path);
        _shell_console_putstring("' tidak ditemukan). Sumber tidak dihapus.\n");
    }
}

char *get_relative_path(const char *full_path, const char *base_path) {
    if (!full_path || !base_path) return NULL;

    static char relative_path[PATH_MAX];
    memset(relative_path, 0, PATH_MAX);

    if (strcmp(full_path, base_path, strlen(base_path)) == 0) {
        const char *rel_start = full_path + strlen(base_path);
        if (*rel_start == '/') rel_start++; // Skip leading slash
        memcpy(relative_path, rel_start, PATH_MAX - 1);
        relative_path[PATH_MAX - 1] = '\0';
    } else {
        memcpy(relative_path, full_path, PATH_MAX - 1);
        relative_path[PATH_MAX - 1] = '\0';
    }

    return relative_path;
}

char *get_absolute_path_from_inode(uint32_t dir_inode_num, char *buffer, size_t buffer_size) {
    if (!buffer || buffer_size == 0) return NULL;

    struct EXT2DriverRequest req;
    req.parent_inode = dir_inode_num;
    req.name = ".";
    req.name_len = 1;
    req.buf = fs_op_buffer;
    req.buffer_size = sizeof(fs_op_buffer);

    int8_t status_read_dir;
    syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&req, (uint32_t)&status_read_dir, 0);

    if (status_read_dir != 0) {
        return NULL; // Error reading directory
    }

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)fs_op_buffer;
    uint16_t offset = 0;

    while (offset < BLOCK_SIZE) {
        if (entry->inode == 0 && entry->rec_len == 0) break;
        if (entry->rec_len == 0) break;

        if (entry->inode == dir_inode_num) {
            char *name_ptr = (char*)((uint8_t*)entry + sizeof(struct EXT2DirectoryEntry));
            size_t name_len = entry->name_len < buffer_size - 1 ? entry->name_len : buffer_size - 1;
            strncpy(buffer, name_ptr, name_len);
            buffer[name_len] = '\0';
            return buffer; // Found the inode
        }

        offset += entry->rec_len;
        if (offset >= BLOCK_SIZE) break;
        entry = (struct EXT2DirectoryEntry *)(fs_op_buffer + offset);
    }

    return NULL; // Inode not found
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
                    _shell_console_putchar('/');
                } else if (path_len == 1 && current_fs_path[0] == '/'){ 
                } else if (path_len == 0) { 
                     _shell_console_putchar('/');
                }

                for(uint16_t i=0; i < entry->name_len; ++i) _shell_console_putchar(entry_name[i]);
                _shell_console_putchar('\n');
            }

            if (entry->file_type == EXT2_FT_DIR &&
                !(entry_name[0] == '.' && (entry->name_len == 1 || (entry->name_len == 2 && entry_name[1] == '.')))) { // Simplified dot/dotdot check
                
                char next_path[PATH_MAX];
                memset(next_path, 0, PATH_MAX);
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

void cmd_exec(const char *filename) {
    if (!filename || strlen(filename) == 0) {
        _shell_console_putstring("exec: Invalid Argument\n");
        _shell_console_putstring("exec: exec <file_name>\n");
        return;
    }

    uint32_t file_inode;
    bool is_dir;
    if (!get_inode_from_path(filename, cwd_state.current_inode, &file_inode, &is_dir, NULL) || is_dir) {
        _shell_console_putstring("exec: file not found or is a directory: ");
        _shell_console_putstring(filename);
        _shell_console_putchar('\n');
        return;
    }

    char parent_path[PATH_MAX], name[FILENAME_MAX];
    if (!parse_path_basename(filename, parent_path, name)) {
        _shell_console_putstring("exec: error parsing path\n");
        return;
    }

    uint32_t parent_inode;
    bool parent_is_dir;
    uint32_t base_inode = (filename[0] == '/') ? EXT2_ROOT_INO : cwd_state.current_inode;
    if (!get_inode_from_path(parent_path, base_inode, &parent_inode, &parent_is_dir, NULL) || !parent_is_dir) {
        _shell_console_putstring("exec: parent directory invalid\n");
        return;
    }

    // syscall(SYSCALL_MALLOC, 100*BLOCK_SIZE, (uint32_t)dynamic_buffer, 0);
    struct EXT2DriverRequest req = {
        .parent_inode = parent_inode,
        .name = name,
        .name_len = strlen(name),
        .buf = fs_op_buffer,
        .buffer_size = sizeof(fs_op_buffer),
        .is_directory = false,
    };
    
    int8_t retcode;
    uint32_t actual_file_size = 0;
    
    syscall(SYSCALL_READ_FILE, (uint32_t)&req, (uint32_t)&retcode, (uint32_t)&actual_file_size);

    if (retcode != 0) {
        _shell_console_putstring("exec: failed to read file: ");
        _shell_console_putstring(filename);
        _shell_console_putstring(". Error code: ");
        _shell_console_putchar(retcode + '0');
        _shell_console_putchar('\n');
        return;
    }

    syscall(11, (uint32_t)fs_op_buffer, (uint32_t)actual_file_size, 0);
}

void cmd_ps() {
    _shell_console_putstring("Process List:\n");
    syscall(12, 0, 0, 0);
}

void cmd_kill(const char *pid_str) {
    if (!pid_str || strlen(pid_str) == 0) {
        _shell_console_putstring("kill: Invalid Argument\n");
        _shell_console_putstring("kill: kill <pid>\n");
        return;
    }

    // Convert PID string to integer
    int32_t int_pid = 0;
    bool conversion_success = true;
    const char *str = pid_str;
    int sign = 1;

    if (*str == '-') {
        sign = -1;
        str++;
    } else if (*str == '+') {
        str++;
    }

    if (*str == '\0') {
        conversion_success = false; // Empty string after sign
    }

    while (*str && conversion_success) {
        if (*str < '0' || *str > '9') {
            conversion_success = false; // Invalid character
            break;
        }
        // Check for overflow: int_pid > (INT32_MAX - (*str - '0')) / 10
        if (int_pid > (2147483647 - (*str - '0')) / 10) {
            conversion_success = false; // Overflow
            break;
        }
        int_pid = int_pid * 10 + (*str - '0');
        str++;
    }

    if (conversion_success) {
        int_pid *= sign;
    } else {
        _shell_console_putstring("kill: Invalid PID!\n");
        return;
    }

    int8_t retcode;
    syscall(13, (uint32_t)int_pid, (uint32_t)&retcode, 0);

    if (retcode == 1) {
        _shell_console_putstring("kill: Process Not Found!\n");
    }
}

void cmd_clock() {
    // Cari inode file "clock" di root
    uint32_t clock_inode;
    bool is_dir;
    if (!get_inode_from_path("/clock", EXT2_ROOT_INO, &clock_inode, &is_dir, NULL) || is_dir) {
        _shell_console_putstring("clock: file 'clock' tidak ditemukan di root atau bukan file.\n");
        return;
    }

    // Baca file clock ke buffer
    struct EXT2DriverRequest req = {
        .parent_inode = EXT2_ROOT_INO,
        .name = "clock",
        .name_len = 5,
        .buf = fs_op_buffer,
        .buffer_size = sizeof(fs_op_buffer),
        .is_directory = false,
    };
    
    int8_t retcode;
    uint32_t actual_file_size = 0;
    
    // Read file content
    syscall(SYSCALL_READ_FILE, (uint32_t)&req, (uint32_t)&retcode, (uint32_t)&actual_file_size);

    if (retcode != 0) {
        _shell_console_putstring("clock: gagal membaca file clock. Error code: ");
        _shell_console_putchar(retcode + '0');
        _shell_console_putchar('\n');
        return;
    }

    // Eksekusi file clock sebagai user program
    syscall(11, (uint32_t)fs_op_buffer, (uint32_t)actual_file_size, 0);
}

static void _rm_recursive_worker(uint32_t dir_inode, const char *dir_path) {
    struct EXT2DriverRequest dir_req = {
        .parent_inode = dir_inode,
        .name         = ".",
        .name_len     = 1,
        .buf          = fs_op_buffer,
        .buffer_size  = sizeof(fs_op_buffer),
    };
    int8_t rd_stat;
    syscall(SYSCALL_READ_DIRECTORY, (uint32_t)&dir_req, (uint32_t)&rd_stat, 0);
    if (rd_stat) return;

    struct EXT2DirectoryEntry *ent = (struct EXT2DirectoryEntry*) fs_op_buffer;
    uint32_t offset = 0;
    while (offset < BLOCK_SIZE && ent->rec_len) {

        if (ent->inode != 0) {
            char *ename = (char*)((uint8_t*)ent + sizeof(struct EXT2DirectoryEntry));

            bool is_dot  =  (ent->name_len == 1 && ename[0] == '.');
            bool is_ddot =  (ent->name_len == 2 && ename[0] == '.' && ename[1] == '.');
            if (!is_dot && !is_ddot) {

                char name_tmp[FILENAME_MAX + 1];
                strncpy(ename, name_tmp, ent->name_len);
                name_tmp[ent->name_len] = '\0';

                char child_path[PATH_MAX];
                append_path(dir_path, name_tmp, child_path);

                bool child_is_dir;
                uint32_t inode_dummy;
                get_inode_from_path(child_path, cwd_state.current_inode, &inode_dummy, &child_is_dir, 0);
                if (child_is_dir) _rm_recursive_worker(inode_dummy, child_path);

                cmd_rm(child_path);
            }
        }

        offset += ent->rec_len;
        ent     = (struct EXT2DirectoryEntry*)((uint8_t*)ent + ent->rec_len);
    }
}

void cmd_rm_recursive(const char *path) {
    uint32_t inode; bool is_dir;
    if (!get_inode_from_path(path, cwd_state.current_inode, &inode, &is_dir, 0)) {
        _shell_console_putstring("rm: ‘"); _shell_console_putstring(path);
        _shell_console_putstring("’ tidak ditemukan\n"); return;
    }
    if (!is_dir) {
        cmd_rm(path); return;
    }
    _rm_recursive_worker(inode, path);
    cmd_rm(path);
}


