#ifndef USER_SHELL_H
#define USER_SHELL_H

#include <stdint.h>
#include <stdbool.h>
#include "../command/command.h"      // For cmd_ functions and init_cwd, cwd_state
#include "../stdlib/string.h"        // For strlen, strcmp, etc. (user-space version)
#include "../filesystem/ext2.h"      // For EXT2_ROOT_INO, EXT2DriverRequest
                                            // and syscall numbers (or define syscall numbers separately)
#include "../driver/keyboard.h"      // For KEYBOARD_BUFFER_SIZE
#include "../other/badapple.h"
#include "../console/console.h"      // For console_clear, console_putstring, etc.

#define BLOCK_COUNT 40

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

// Define constants for syscalls if not in a shared header
#define SYSCALL_READ_FILE         0
#define SYSCALL_READ_DIRECTORY    1
#define SYSCALL_WRITE_FILE        2
#define SYSCALL_DELETE_ENTRY      3
#define SYSCALL_GET_KEYBOARD_BUF  4
#define SYSCALL_PUTS_CHAR         5
#define SYSCALL_PUTS              6
#define SYSCALL_KEYBOARD_ACTIVATE 7
#define SYSCALL_CLEAR_SCREEN      8
#define SYSCALL_SET_COLOR         9

// Define default color for console output (example: white on black)
#define DEFAULT_FG_COLOR 188
#define DEFAULT_BG_COLOR 4
#define DEFAULT_COLOR_ATTR ((DEFAULT_BG_COLOR << 4) | DEFAULT_FG_COLOR)
#define COLOR_GREEN 119
#define COLOR_BROWN 188
#define COLOR_RED 175
#define COLOR_YELLOW 242
#define COLOR_BLUE 198
#define COLOR_GRAY 95
#define COLOR_ORANGE 214
#define COLOR_MAGENTA 245
#define COLOR_WHITE 4
#define COLOR_BLACK 0

#define MAX_INPUT_TOKENS 10

int parse_input(char *input, char *tokens[], int max_tokens);

void shell_putstring(const char *str);

void shell_putchar(char c);

void shell_clear_screen();

#endif // USER_SHELL_H