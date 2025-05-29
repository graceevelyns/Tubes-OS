#include <stdbool.h>
#include "header/console/console.h"
#include "header/driver/vga_regs.h" 
#include "header/driver/vga.h" 
#include "header/stdlib/string.h"   
#include "header/font/font.h"   
#include "header/common.h"

#define CONSOLE_COLS (VGA_WIDTH / font.Width)   
#define CONSOLE_ROWS (VGA_HEIGHT / font.Height)

// State 
static uint8_t cursor_row = 0;
static uint8_t cursor_col = 0;
static uint8_t current_fg_color = 188; // default: Dark Red
static uint8_t current_bg_color = 4; // default: White
static uint8_t current_cursor_color = 188; // default: White

// --- Cursor ---
static void console_draw_cursor() {
    uint8_t font_height = font.Height;
    uint8_t font_max_width = font.Width;

    uint16_t base_px = cursor_col * font_max_width;
    uint16_t base_py = cursor_row * font_height;
    uint8_t cursor_thickness = 2;

    if (cursor_thickness > font_height) {
        cursor_thickness = font_height;
    }

    for (uint8_t y_offset = font_height - cursor_thickness; y_offset < font_height; y_offset++) {
        for (uint8_t x_offset = 0; x_offset < font_max_width; x_offset++) {
            vga_put_pixel(base_px + x_offset, base_py + y_offset, current_cursor_color);
        }
    }
}

static void console_erase_cursor() {
    uint8_t font_height = font.Height;
    uint8_t font_max_width = font.Width;

    uint16_t px = cursor_col * font_max_width;
    uint16_t py = cursor_row * font_height;

    for (uint8_t y = 0; y < font_height; y++) {
        for (uint8_t x = 0; x < font_max_width; x++) {
            vga_put_pixel(px + x, py + y, current_bg_color);
        }
    }
}

// --- Output ---

static void console_scroll() {
    uint32_t line_size = VGA_WIDTH * font.Height;
    memmove(VGA_MEMORY_ADDR, VGA_MEMORY_ADDR + line_size, VGA_MEMORY_SIZE - line_size);
    memset(VGA_MEMORY_ADDR + VGA_MEMORY_SIZE - line_size, current_bg_color, line_size);
    cursor_row = CONSOLE_ROWS - 1;
}

void console_putchar(char c) {
    console_erase_cursor(); 

    if (c == '\n') {
        cursor_col = 0;
        cursor_row++;
    } else if (c == '\r') {
        cursor_col = 0;
    } else if (c == '\b') {
        if (cursor_col > 0) {
            cursor_col--;
            console_draw_char_at(cursor_row, cursor_col, ' ', current_fg_color, current_bg_color);
        } else if (cursor_row > 0) {
            cursor_row--;
            cursor_col = CONSOLE_COLS - 1;
            console_draw_char_at(cursor_row, cursor_col, ' ', current_fg_color, current_bg_color);
        }
    }
    // TODO: Handle tab '\t'
    else {
        console_draw_char_at(cursor_row, cursor_col, c, current_fg_color, current_bg_color);
        cursor_col++;
    }

    if (cursor_col >= CONSOLE_COLS) {
        cursor_col = 0;
        cursor_row++;
    }
    if (cursor_row >= CONSOLE_ROWS) {
        console_scroll();
    }

    console_draw_cursor();
}

void console_putchar_at(char c, uint8_t row, uint8_t col) {
    console_draw_char_at(row, col, c, current_fg_color, current_bg_color);
}

void console_putstring(const char* str) {
    while (*str) {
        console_putchar(*str++);
    }
}

void console_putstring_at(const char* str, uint8_t row, uint8_t col) {
    size_t len = strlen(str);
    for (size_t i = 0; i < len; i++) {
        console_draw_char_at(row, col + i, str[i], current_fg_color, current_bg_color);
    }
}

void console_draw_char_at(uint8_t row, uint8_t col, char c_in, uint8_t fg, uint8_t bg) {
    unsigned char c = (unsigned char)c_in;

    if (c >= font.Chars) {
        c = '?';
        if ('?' >= font.Chars) return;
    }
    size_t idx = c;

    uint8_t font_height = font.Height;
    uint8_t font_max_width = font.Width;
    uint8_t bytes_per_row = (font_max_width + 7) / 8;

    size_t bitmap_offset = idx * bytes_per_row * font_height;
    const unsigned char* glyph_data = &(font.Bitmap[bitmap_offset]);

    uint16_t px = col * font_max_width;
    uint16_t py = row * font_height;

    for (uint8_t y = 0; y < font_height; y++) {
        uint8_t row_bits = glyph_data[y * bytes_per_row];
        for (uint8_t x = 0; x < font_max_width; x++) {
            if ((row_bits >> (7 - x)) & 1) {
                vga_put_pixel(px + x, py + y, fg);
            } else {
                vga_put_pixel(px + x, py + y, bg);
            }
        }
    }
}

void console_set_color(uint8_t fg, uint8_t bg) {
    current_fg_color = fg;
    current_bg_color = bg;
}

void console_clear() {
    console_erase_cursor();
    vga_clear_screen(current_bg_color);
    cursor_row = 0;
    cursor_col = 0;
    console_draw_cursor();
}

void console_init() {
    console_clear();
}

void get_keyboard_cursor_position(uint8_t *row, uint8_t *col) {
    if(row) *row = cursor_row;
    if(col) *col = cursor_col;
}