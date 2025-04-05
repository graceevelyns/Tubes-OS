#ifndef _KEYBOARD_H
#define _KEYBOARD_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/interrupt/interrupt.h"

#define EXT_SCANCODE_UP        0x48
#define EXT_SCANCODE_DOWN      0x50
#define EXT_SCANCODE_LEFT      0x4B
#define EXT_SCANCODE_RIGHT     0x4D

#define KEYBOARD_DATA_PORT     0x60
#define EXTENDED_SCANCODE_BYTE 0xE0
#define KEYBOARD_BUFFER_SIZE   2048
/**
 * keyboard_scancode_1_to_ascii_map[256], Convert scancode values that correspond to ASCII printables
 * How to use this array: ascii_char = k[scancode]
 * 
 * By default, QEMU using scancode set 1 (from empirical testing)
 */
extern const char keyboard_scancode_1_to_ascii_map[256];

/**
 * KeyboardDriverState - Contain all driver states
 * 
 * @param read_extended_mode Optional, can be used for signaling next read is extended scancode (ex. arrow keys)
 * @param keyboard_input_on  Indicate whether keyboard ISR is activated or not
 * @param keyboard_buffer    Storing keyboard input values in ASCII
 */
struct KeyboardDriverState {
    bool read_extended_mode;
    bool keyboard_input_on;
    bool line_ready;
    char keyboard_buffer[KEYBOARD_BUFFER_SIZE];
    size_t current_buffer_index;
} __attribute((packed));


/* -- Driver Interfaces -- */

// Activate keyboard ISR / start listen keyboard & save to buffer
void keyboard_state_activate(void);

// Deactivate keyboard ISR / stop listening keyboard interrupt
void keyboard_state_deactivate(void);

/**
 * @brief Fetches a completed line from the keyboard buffer if ready (terminated by Enter).
 *
 * @param buf       Destination buffer to store the input line (including null terminator).
 * @param buf_size  Size of the destination buffer.
 * @return          true if a line was successfully retrieved, false otherwise (no new line ready or buffer too small).
 */
bool get_keyboard_buffer(char *buf, size_t buf_size);

/**
 * @brief Gets the current cursor position as tracked by the keyboard ISR.
 *
 * @param row Pointer to store the current row.
 * @param col Pointer to store the current column.
 */
void get_keyboard_cursor_position(uint8_t *row, uint8_t *col);

/**
 * @brief Sets the internal cursor position tracking used by the ISR.
 * @param row The row to set.
 * @param col The column to set.
 */
void keyboard_set_cursor_tracking(uint8_t row, uint8_t col);

/* -- Keyboard Interrupt Service Routine -- */

/**
 * Handling keyboard interrupt & process scancodes into ASCII character.
 * Will start listen and process keyboard scancode if keyboard_input_on.
 */
void keyboard_isr(void);

#endif