#ifndef _VGA_H
#define _VGA_H

#include <stdint.h>
#include <stddef.h> 

void vga_set();

void vga_clear_screen(uint8_t color);

void vga_put_pixel(uint16_t x, uint16_t y, uint8_t color);

uint8_t vga_get_pixel(uint16_t x, uint16_t y);

void vga_set_palette_color();

#endif 