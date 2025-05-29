#ifndef _CONSOLE_H
#define _CONSOLE_H

#include <stdint.h>

void console_init();

void console_clear();

void console_putchar(char c);

void console_putchar_at(char c, uint8_t row, uint8_t col);

void console_putstring(const char* str);

void console_putstring_at(const char* str, uint8_t row, uint8_t col);

void console_set_color(uint8_t fg, uint8_t bg);

void console_draw_char_at(uint8_t row, uint8_t col, char c, uint8_t fg, uint8_t bg);

void get_keyboard_cursor_position(uint8_t *row, uint8_t *col);


#endif 