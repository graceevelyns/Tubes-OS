#include "header/driver/keyboard.h"
#include "header/cpu/portio.h"
#include "header/console/console.h"
#include "header/interrupt/interrupt.h"
#include "header/stdlib/string.h"


struct KeyboardDriverState keyboard_driver_state;
// static int keyboard_buffer_write_ptr = 0;
// static int keyboard_buffer_read_ptr = 0;

// const char keyboard_scancode_1_to_ascii_map[256] = {
//     0, 0x1B, '1', '2', '3', '4', '5', '6',  '7', '8', '9',  '0',  '-', '=', '\b', '\t',
//   'Q',  'W', 'E', 'R', 'T', 'Y', 'U', 'I',  'O', 'P', '[',  ']', '\n',   0,  'A',  'S',
//   'D',  'F', 'G', 'H', 'J', 'K', 'L', ';', '\'', '`',   0, '\\',  'Z', 'X',  'C',  'V',
//   'B',  'N', 'M', ',', '.', '/',   0, '*',    0, ' ',   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0, '-',    0,    0,   0,  '+',    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,

//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
// };

const char keyboard_scancode_1_to_ascii_map[256] = {
    0, 0x1B, '1', '2', '3', '4', '5', '6',  '7', '8', '9',  '0',  '-', '=', '\b', '\t',
  'q',  'w', 'e', 'r', 't', 'y', 'u', 'i',  'o', 'p', '[',  ']', '\n',   0,  'a',  's',
  'd',  'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',   0, '\\',  'z', 'x',  'c',  'v',
  'b',  'n', 'm', ',', '.', '/',   0, '*',    0, ' ',   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0, '-',    0,    0,   0,  '+',    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,

    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
    0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
};

// const char keyboard_scancode_1_to_ascii_map_shift[256] = {
//     0, 0x1B, '!', '@', '#', '$', '%', '^',  '&', '*', '(',  ')',  '_', '+', '\b', '\t',
//   'q',  'w', 'e', 'r', 't', 'y', 'u', 'i',  'o', 'p', '{',  '}', '\n',   0,  'a',  's',
//   'd',  'f', 'g', 'h', 'j', 'k', 'l', ':', '\"', '~',   0, '|',  'z', 'x',  'c',  'v',
//   'b',  'n', 'm', '<', '>', '?',   0, '*',    0, ' ',   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0, '-',    0,    0,   0,  '+',    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,

//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
//     0,    0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,    0,   0,    0,    0,
// };

void keyboard_state_activate(void){
    if(!keyboard_driver_state.keyboard_input_on){
        activate_keyboard_interrupt();
        keyboard_driver_state.keyboard_input_on = true;

        keyboard_driver_state.line_ready = false; 
        keyboard_driver_state.current_buffer_index = 0; 
        memset(keyboard_driver_state.keyboard_buffer, 0, KEYBOARD_BUFFER_SIZE); 
    }
}

void keyboard_state_deactivate(void){
    if(keyboard_driver_state.keyboard_input_on){
        deactivate_keyboard_interrupt();
        keyboard_driver_state.keyboard_input_on = false;
    }
}

bool get_keyboard_buffer(char *buf, size_t buf_size) {
    if (keyboard_driver_state.keyboard_input_on && keyboard_driver_state.line_ready) {
        size_t len_to_copy = 0;
        while(len_to_copy < KEYBOARD_BUFFER_SIZE && keyboard_driver_state.keyboard_buffer[len_to_copy] != '\0') {
            len_to_copy++;
        }

        if (len_to_copy + 1 <= buf_size) {
            memcpy(buf, keyboard_driver_state.keyboard_buffer, len_to_copy + 1);
            memset(keyboard_driver_state.keyboard_buffer, 0, KEYBOARD_BUFFER_SIZE);
            keyboard_driver_state.current_buffer_index = 0;
            keyboard_driver_state.line_ready = false;
            return true;
        } else {
            // Error: Destination buffer too small
            memset(keyboard_driver_state.keyboard_buffer, 0, KEYBOARD_BUFFER_SIZE);
            keyboard_driver_state.line_ready = false;
            if (buf_size > 0) buf[0] = '\0';
            return false;
        }
    }
    if (buf_size > 0) buf[0] = '\0';
    return false;
}

// void get_keyboard_cursor_position(uint8_t *row, uint8_t *col) {
//     if (row) *row = (uint8_t)keyboard_buffer_read_ptr;
//     if (col) *col = (uint8_t)keyboard_buffer_write_ptr;
// }

// void keyboard_set_cursor_tracking(uint8_t row, uint8_t col) {
//     keyboard_buffer_read_ptr = (int)row;
//     keyboard_buffer_write_ptr = (int)col;
// }

void keyboard_isr(void) {
    if (keyboard_driver_state.keyboard_input_on) {
        uint8_t scancode = in(KEYBOARD_DATA_PORT);
        char mapped_char = keyboard_scancode_1_to_ascii_map[scancode];

        // --- Backspace Handling ---
        if (mapped_char == '\b') {
            if (keyboard_driver_state.current_buffer_index > 0) {
                keyboard_driver_state.current_buffer_index--;
                keyboard_driver_state.keyboard_buffer[keyboard_driver_state.current_buffer_index] = '\0';
                console_putchar('\b');
            }
        }
        // --- Enter Handling ---
        else if (mapped_char == '\n') {
            keyboard_driver_state.keyboard_buffer[keyboard_driver_state.current_buffer_index] = '\0';
            console_putchar('\n');
            keyboard_driver_state.line_ready = true;
        }
        // --- Printable Character Handling ---
        else if (mapped_char != 0) { 
            if (keyboard_driver_state.current_buffer_index < KEYBOARD_BUFFER_SIZE - 1) {
                keyboard_driver_state.keyboard_buffer[keyboard_driver_state.current_buffer_index] = mapped_char;
                keyboard_driver_state.current_buffer_index++;
                console_putchar(mapped_char);
            }
        }

    } else {
        in(KEYBOARD_DATA_PORT);
    }

    pic_ack(IRQ_KEYBOARD);
}
