#ifndef COMMON_H
#define COMMON_H

// Define constants for syscalls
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
#define SYSCALL_EXIT             10
#define SYSCALL_EXEC             11
#define SYSCALL_PS               12
#define SYSCALL_KILL             13
#define SYSCALL_PUTS_AT          14
#define SYSCALL_MALLOC           15
#define SYSCALL_FREE             16
#define SYSCALL_REALLOCATE       17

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

#endif // COMMON_H 