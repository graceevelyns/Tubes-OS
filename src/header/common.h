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

// Define default color for console output (example: white on black)
#define DEFAULT_FG_COLOR 188
#define DEFAULT_BG_COLOR 4
#define DEFAULT_COLOR_ATTR ((DEFAULT_BG_COLOR << 4) | DEFAULT_FG_COLOR)

#endif // COMMON_H 