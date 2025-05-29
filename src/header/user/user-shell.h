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
#include "../common.h"             // For syscall and color definitions
#include "../clock/clock.h"         // For put_clock and print_cmos_time

#define BLOCK_COUNT 80

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

// Buffer for keyboard input
#define MAX_INPUT_TOKENS 10

int parse_input(char *input, char *tokens[], int max_tokens);

void shell_putstring(const char *str);

void shell_putchar(char c);

void shell_clear_screen();

#endif // USER_SHELL_H