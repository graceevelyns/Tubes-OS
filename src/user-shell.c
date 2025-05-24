#include <stdint.h>
#include <stdbool.h>
#include "header/command/command.h"      // For cmd_ functions and init_cwd, cwd_state
#include "header/stdlib/string.h"        // For strlen, strcmp, etc. (user-space version)
#include "header/filesystem/ext2.h"      // For EXT2_ROOT_INO, EXT2DriverRequest
                                         // and syscall numbers (or define syscall numbers separately)
#include "header/driver/keyboard.h"      // For KEYBOARD_BUFFER_SIZE

#define BLOCK_COUNT 16

// Syscall function (as defined in the original user-shell.c)
void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    __asm__ volatile("mov %0, %%ebx" : /* <Empty> */ : "r"(ebx));
    __asm__ volatile("mov %0, %%ecx" : /* <Empty> */ : "r"(ecx));
    __asm__ volatile("mov %0, %%edx" : /* <Empty> */ : "r"(edx));
    __asm__ volatile("mov %0, %%eax" : /* <Empty> */ : "r"(eax));
    __asm__ volatile("int $0x30");
}

// Define constants for syscalls if not in a shared header
#define SYSCALL_READ_FILE         0
#define SYSCALL_READ_DIRECTORY    1
#define SYSCALL_WRITE_FILE        2
#define SYSCALL_DELETE_ENTRY      3
#define SYSCALL_GET_KEYBOARD_BUF  4
#define SYSCALL_PUTS_CHAR         5
#define SYSCALL_PUTS              6
#define SYSCALL_KEYBOARD_ACTIVATE 7

// Define default color for console output (example: white on black)
#define DEFAULT_FG_COLOR 0xF
#define DEFAULT_BG_COLOR 0x0
#define DEFAULT_COLOR_ATTR ((DEFAULT_BG_COLOR << 4) | DEFAULT_FG_COLOR)

// Buffer for keyboard input
static char shell_input_buffer[KEYBOARD_BUFFER_SIZE];
#define MAX_INPUT_TOKENS 10
static char *shell_tokens[MAX_INPUT_TOKENS];

// Function to parse input (moved from kernel.c)
int parse_input(char *input, char *tokens[], int max_tokens) {
    int count = 0;
    bool in_token = false;

    while (*input != '\0' && count < max_tokens) {
        if (*input == ' ' || *input == '\t' || *input == '\n' || *input == '\r') {
            if (in_token) {
                *input = '\0'; // Null-terminate the token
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
    // Ensure the last token is null-terminated if the input doesn't end with a space
    // This is implicitly handled if the shell_input_buffer was null-terminated after reading.
    return count;
}

void shell_putstring(const char *str) {
    syscall(SYSCALL_PUTS, (uint32_t)str, strlen(str), DEFAULT_COLOR_ATTR);
}

void shell_putchar(char c) {
    syscall(SYSCALL_PUTS_CHAR, (uint32_t)c, DEFAULT_COLOR_ATTR, 0);
}


int main(void) {
    // Initialize current working directory state.
    // EXT2_ROOT_INO is typically 2.
    // init_cwd(EXT2_ROOT_INO);

    struct BlockBuffer      bl[2]   = {0};
    struct EXT2DriverRequest request = {
        .buf                   = &bl,
        .name                  = "shell",
        .parent_inode                 = 2,
        .buffer_size           = BLOCK_SIZE * BLOCK_COUNT,
        .name_len = 5,
    };
    int32_t retcode;
    syscall(0, (uint32_t) &request, (uint32_t) &retcode, 0);
    if (retcode == 0)
        syscall(6, (uint32_t) "owo\n", 4, 0xF);

    // Activate keyboard input via syscall
    syscall(SYSCALL_KEYBOARD_ACTIVATE, 0, 0, 0);

    int token_count;
    // char buf;
    while (true) {
        // get keyboard input and then show the char in the console
        // syscall(SYSCALL_GET_KEYBOARD_BUF, (uint32_t)&buf, 1, 0);
        // if (buf == '\n' || buf == '\r') {
        //     shell_putchar('\n'); // Print newline on Enter
        //     continue; // Skip processing for just Enter key
        // } else if (buf == 0x7F) { // Handle backspace (0x7F is ASCII DEL)
        //     // Handle backspace logic here, e.g., remove last character from input buffer
        //     // This is a placeholder; actual implementation would require managing the input buffer.
        //     continue;
        // } else {
        //     shell_putchar(buf); // Echo the character
        // }
        shell_putstring(cwd_state.current_path); // Access extern cwd_state for path
        shell_putstring(">");

        // Get keyboard input via syscall
        bool line_ready = false;
        // Poll until a line is ready. In a more advanced shell, this might block.
        while(!line_ready) {
            syscall(SYSCALL_GET_KEYBOARD_BUF, (uint32_t)shell_input_buffer, KEYBOARD_BUFFER_SIZE, (uint32_t)&line_ready);
            // A small delay or yield could be added here if the OS supports it,
            // to prevent busy-waiting too aggressively if no input is ready.
        }


        // Remove newline characters from the end of the input buffer
        int len = strlen(shell_input_buffer);
        if (len > 0 && (shell_input_buffer[len - 1] == '\n' || shell_input_buffer[len - 1] == '\r')) {
            shell_input_buffer[len - 1] = '\0';
            if (len > 1 && (shell_input_buffer[len - 2] == '\r' || shell_input_buffer[len - 2] == '\n')) {
                shell_input_buffer[len - 2] = '\0';
            }
        }

        if (strlen(shell_input_buffer) == 0) {
            continue; // Empty input, show prompt again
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
                    cmd_rm(shell_tokens[1]);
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
                 if (strlen(command) == strlen("clear") || strlen(command) == strlen("cls")) {
                    // To clear the screen, the user shell would ideally have a syscall for it.
                    // If console.c's console_clear() is not directly callable,
                    // this needs a new syscall, e.g., SYSCALL_CLEAR_SCREEN.
                    // For now, we'll assume such a syscall might not exist and print newlines.
                    // A proper clear would be: syscall(SYSCALL_CLEAR_SCREEN, 0,0,0);
                    for(int i=0; i<25; ++i) shell_putchar('\n'); // Basic clear
                 } else {
                    shell_putstring("Perintah tidak dikenal: ");
                    shell_putstring(command);
                    shell_putchar('\n');
                 }
            } else {
                shell_putstring("Perintah tidak dikenal: ");
                shell_putstring(command);
                shell_putchar('\n');
            }
        }
    }

    return 0; // Should not be reached in an OS shell
}