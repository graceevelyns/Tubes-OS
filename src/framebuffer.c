#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/text/framebuffer.h"
#include "header/stdlib/string.h"
#include "header/cpu/portio.h"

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
