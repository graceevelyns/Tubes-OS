#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/text/framebuffer.h"
#include "header/stdlib/string.h"
#include "header/cpu/portio.h"

struct FrameBufferState {
    uint8_t row;
    uint8_t col;
} framebuffer_state = {0, 0};

void framebuffer_set_cursor(uint8_t r, uint8_t c) {
    uint16_t pos = r * VGA_WIDTH + c;

	out(0x3D4, 0x0F);
	out(0x3D5, (uint8_t) (pos & 0xFF));
	out(0x3D4, 0x0E);
	out(0x3D5, (uint8_t) ((pos >> 8) & 0xFF));
}

void framebuffer_write(uint8_t row, uint8_t col, char c, uint8_t fg, uint8_t bg) {
    uint16_t attrib = (bg << 4) | (fg & 0x0F);
    volatile uint16_t * where;
    where = (volatile uint16_t *)0xB8000 + (row * VGA_WIDTH + col) ;
    *where = c | (attrib << 8);
}

void framebuffer_clear(void) {
    memset((uint8_t*)FRAMEBUFFER_MEMORY_OFFSET, 0, VGA_WIDTH * VGA_HEIGHT * 2);
    framebuffer_set_cursor(0, 0);
}

void puts_char(char c, uint32_t color) {
    if (c == '\n') {
        framebuffer_state.row++;
        framebuffer_state.col = 0;
    }
    else {
        framebuffer_write(framebuffer_state.row, framebuffer_state.col, c, color & 0x0F, (color >> 4) & 0x0F);
        framebuffer_state.col++;
    }
    if (framebuffer_state.col >= VGA_WIDTH) {
        framebuffer_state.row++;
        framebuffer_state.col = 0;
    }
}

void puts(const char *str, uint32_t count, uint32_t color) {
    for (uint32_t i = 0; i < count; i++)
    {
        if (str[i] == '\0')
            break;
        puts_char(str[i], color);
    }
    framebuffer_set_cursor(framebuffer_state.row, framebuffer_state.col);
}