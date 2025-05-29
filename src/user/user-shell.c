#include "../header/user/user-shell.h"

// Buffer for keyboard input
static char shell_input_buffer[KEYBOARD_BUFFER_SIZE];
static char *shell_tokens[MAX_INPUT_TOKENS];
static char* available_commands[] = {
    "cd",
    "hello",
    "ls",
    "mkdir",
    "cat",
    "cp",
    "rm",
    "mv",
    "find",
    "clear",
    "cls",
    "badapple",
    "help"
};

// Syscall function (as defined in the original user-shell.c)
void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    __asm__ volatile("mov %0, %%ebx" : /* <Empty> */ : "r"(ebx));
    __asm__ volatile("mov %0, %%ecx" : /* <Empty> */ : "r"(ecx));
    __asm__ volatile("mov %0, %%edx" : /* <Empty> */ : "r"(edx));
    __asm__ volatile("mov %0, %%eax" : /* <Empty> */ : "r"(eax));
    __asm__ volatile("int $0x30");
}



int parse_input(char *input, char *tokens[], int max_tokens) {
    int count = 0;
    bool in_token = false;

    while (*input != '\0' && count < max_tokens) {
        if (*input == ' ' || *input == '\t' || *input == '\n' || *input == '\r') {
            if (in_token) {
                *input = '\0';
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
    return count;
}

void shell_putstring(const char *str) {
    syscall(SYSCALL_PUTS, (uint32_t)str, strlen(str), DEFAULT_COLOR_ATTR);
}

void shell_putstring_colored(const char *str, uint8_t fg, uint8_t bg) {
    syscall(SYSCALL_SET_COLOR, (uint32_t)fg, (uint32_t)bg, 0);
    syscall(SYSCALL_PUTS, (uint32_t)str, strlen(str), 0);
    syscall(SYSCALL_SET_COLOR, DEFAULT_FG_COLOR, DEFAULT_BG_COLOR, 0);
}

void shell_putchar(char c) {
    syscall(SYSCALL_PUTS_CHAR, (uint32_t)c, DEFAULT_COLOR_ATTR, 0);
}

void shell_putchar_colored(char c, uint8_t fg, uint8_t bg) {
    syscall(SYSCALL_SET_COLOR, (uint32_t)fg, (uint32_t)bg, 0);
    syscall(SYSCALL_PUTS_CHAR, (uint32_t)c, 0, 0);
    syscall(SYSCALL_SET_COLOR, DEFAULT_FG_COLOR, DEFAULT_BG_COLOR, 0);
}



void shell_putint_colored(int num, uint8_t fg, uint8_t bg) {
    syscall(SYSCALL_SET_COLOR, (uint32_t)fg, (uint32_t)bg, 0);
    shell_putint(num);
    syscall(SYSCALL_SET_COLOR, DEFAULT_FG_COLOR, DEFAULT_BG_COLOR, 0);
}

void shell_clear_screen() {
    syscall(SYSCALL_CLEAR_SCREEN, 0, 0, 0);
}

void shell_help() {
    shell_putstring("Available commands:\n");
    for (uint32_t i = 0; i < sizeof(available_commands) / sizeof(available_commands[0]); i++) {
        shell_putstring(" - ");
        shell_putstring(available_commands[i]);
        shell_putchar('\n');
    }
}


int main(void) {
    init_cwd(EXT2_ROOT_INO);

    // struct BlockBuffer      bl[BLOCK_COUNT]   = {0};
    // struct EXT2DriverRequest request = {
    //     .buf                   = &bl,
    //     .name                  = "shell",
    //     .parent_inode                 = 2,
    //     .buffer_size           = BLOCK_SIZE * BLOCK_COUNT,
    //     .name_len = 5,
    // };
    // int8_t retcode;
    // syscall(SYSCALL_READ_FILE, (uint32_t) &request, (uint32_t) &retcode, 0);
    // if (retcode != 0) {
    //     // shell_putstring("owo\n");
    //     shell_putstring("error: ");
    //     if (retcode == 1) {
    //         shell_putstring("not a file");
    //     } else if (retcode == 2) {
    //         shell_putstring("not enough buffer");
    //     } else if (retcode == 3) {
    //         shell_putstring("not found");
    //     } else if (retcode == 4) {
    //         shell_putstring("parent folder invalid");
    //     } else if (retcode == -1) {
    //         shell_putstring("unknown");
    //     }
    //     shell_putstring("\n");
    //     return -1;
    // }

    syscall(SYSCALL_KEYBOARD_ACTIVATE, 0, 0, 0);
    // shell_putstring("Welcome to the User Shell!\n");

    // for (int i = 0; i < 256; i++) {
    //     shell_putint_colored(i, i, COLOR_WHITE);
    //     shell_putchar(' ');
    //     if ((i + 1) % 16 == 0) {
    //         shell_putchar('\n');
    //     }
    // }
    // shell_putchar('\n');

    int token_count;
    while (true) {
        shell_putstring_colored("user@keoshanyalahmitos", COLOR_GREEN, COLOR_WHITE);
        shell_putstring_colored(":", COLOR_GRAY, COLOR_WHITE);
        shell_putstring_colored(cwd_state.current_path, COLOR_BLUE, COLOR_WHITE);
        shell_putstring_colored("$", COLOR_GRAY, COLOR_WHITE);

        bool line_ready = false;
        while(!line_ready) {
            syscall(SYSCALL_GET_KEYBOARD_BUF, (uint32_t)shell_input_buffer, KEYBOARD_BUFFER_SIZE, (uint32_t)&line_ready);
        }

        int len = strlen(shell_input_buffer);
        if (len > 0 && (shell_input_buffer[len - 1] == '\n' || shell_input_buffer[len - 1] == '\r')) {
            shell_input_buffer[len - 1] = '\0';
            if (len > 1 && (shell_input_buffer[len - 2] == '\r' || shell_input_buffer[len - 2] == '\n')) {
                shell_input_buffer[len - 2] = '\0';
            }
        }

        if (strlen(shell_input_buffer) == 0) {
            continue;
        }

        token_count = parse_input(shell_input_buffer, shell_tokens, MAX_INPUT_TOKENS);

        if (token_count > 0) {
            const char *command = shell_tokens[0];

            if (strcmp(command, "cd", strlen("cd")) == 0 && strlen(command) == strlen("cd")) {
                if (token_count > 1) {
                    cmd_cd(shell_tokens[1]);
                } else {
                    shell_putstring("cd: missing operand\n");
                }
            } else if (strcmp(command, "hello", strlen("hello")) == 0 && strlen(command) == strlen("hello")) {
                hello_world();
            } else if (strcmp(command, "ls", strlen("ls")) == 0 && strlen(command) == strlen("ls")) {
                cmd_ls();
            } else if (strcmp(command, "mkdir", strlen("mkdir")) == 0 && strlen(command) == strlen("mkdir")) {
                if (token_count > 1) {
                    cmd_mkdir(shell_tokens[1]);
                } else {
                    shell_putstring("mkdir: missing operand\n");
                }
            } else if (strcmp(command, "cat", strlen("cat")) == 0 && strlen(command) == strlen("cat")) {
                if (token_count > 1) {
                    cmd_cat(shell_tokens[1]);
                } else {
                    shell_putstring("cat: missing operand\n");
                }
            } else if (strcmp(command, "cp", strlen("cp")) == 0 && strlen(command) == strlen("cp")) {
                if (token_count > 2) {
                    cmd_cp(shell_tokens[1], shell_tokens[2]);
                } else {
                    shell_putstring("cp: missing file operand\n");
                }
            } else if (strcmp(command, "rm", strlen("rm")) == 0 && strlen(command) == strlen("rm")) {
                if (token_count > 1) {
                    if (strcmp(shell_tokens[1], "-r", strlen("-r")) == 0 && strlen(shell_tokens[1]) == strlen("-r")) {
                        if (token_count > 2) cmd_rm_recursive(shell_tokens[2]);
                        else shell_putstring("rm: missing operand after ‘-r’\n");
                    } else {
                        cmd_rm(shell_tokens[1]);
                    }
                } else {
                    shell_putstring("rm: missing operand\n");
                }
            } else if (strcmp(command, "mv", strlen("mv")) == 0 && strlen(command) == strlen("mv")) {
                if (token_count > 2) {
                    cmd_mv(shell_tokens[1], shell_tokens[2]);
                } else {
                    shell_putstring("mv: missing file operand\n");
                }
            } else if (strcmp(command, "find", strlen("find")) == 0 && strlen(command) == strlen("find")) {
                if (token_count > 1) {
                    cmd_find(shell_tokens[1]);
                } else {
                    shell_putstring("find: missing operand (filename)\n");
                }
            } else if (strcmp(command, "clear", strlen("clear")) == 0 || strcmp(command, "cls", strlen("cls")) == 0) {
                syscall(SYSCALL_CLEAR_SCREEN, 0, 0, 0);
            } else if (strcmp(command, "help", strlen("help")) == 0 && strlen(command) == strlen("help")) {
                shell_putstring("Available commands:\n");
                shell_putstring("cd         : Change directory\n");
                shell_putstring("ls         : List directory contents\n");
                shell_putstring("mkdir      : Create a new directory\n");
                shell_putstring("cat        : Display the contents of a file\n");
                shell_putstring("cp         : Copy a file\n");
                shell_putstring("rm         : Remove a file\n");
                shell_putstring("mv         : Move a file\n");
                shell_putstring("find       : Search for a file\n");
                shell_putstring("exec       : Execute a program\n");
                shell_putstring("ps         : List running processes\n");
                shell_putstring("kill       : Terminate a process by PID\n");
                shell_putstring("clear      : Clear the screen\n");
                shell_putstring("help       : Display this help message\n");
            } else if (strcmp(command, "exec", strlen("exec")) == 0 && strlen(command) == strlen("exec")) {
                if (token_count > 1) {
                    cmd_exec(shell_tokens[1]);
                } else {
                    shell_putstring("exec: missing operand (filename)\n");
                }
            } else if (strcmp(command, "ps", strlen("ps")) == 0 && strlen(command) == strlen("ps")) {
                cmd_ps();
            } else if (strcmp(command, "kill", strlen("kill")) == 0 && strlen(command) == strlen("kill")) {
                if (token_count > 1) {
                    cmd_kill(shell_tokens[1]);
                } else {
                    shell_putstring("kill: missing operand (PID)\n");
                }
            } else if (strcmp(command, "clock", strlen("clock")) == 0 && strlen(command) == strlen("clock")) {
                cmd_clock();
            } else {
                shell_putstring("Not found: ");
                shell_putstring(command);
                shell_putchar('\n');

                shell_putstring("Type 'help' for more information.\n");
            }
        }
    }

    return 0; // Should not be reached in an OS shell
}