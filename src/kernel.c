#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include <stdbool.h>
#include "header/text/framebuffer.h"
#include "header/interrupt/idt.h"
#include "header/driver/keyboard.h"

void kernel_setup(void) {
    uint32_t a;
    uint32_t volatile b = 0x0000BABE;
    __asm__("mov $0xCAFE0000, %0" : "=r"(a));
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    framebuffer_clear();
    // framebuffer_write(3, 8,  'H', 0, 0xF);
    // framebuffer_write(3, 9,  'e', 1, 0xF);
    // framebuffer_write(3, 10, 'l', 2, 0xF);
    // framebuffer_write(3, 11, 'l', 3, 0xF);
    // framebuffer_write(3, 12, 'o', 4, 0xF);
    // framebuffer_write(3, 13, ' ', 0, 0xF);
    // framebuffer_write(3, 14, 'W', 5, 0xF);
    // framebuffer_write(3, 15, 'o', 6, 0xF);
    // framebuffer_write(3, 16, 'r', 1, 0xF);
    // framebuffer_write(3, 17, 'l', 2, 0xF);
    // framebuffer_write(3, 18, 'd', 3, 0xF);
    // framebuffer_write(3, 19, '!', 4, 0xF);
    framebuffer_set_cursor(0, 0);
    while (true) b += 1;
    int row = 0, col = 0;
    keyboard_state_activate();
    while (true) {
        char c;
        get_keyboard_buffer(&c);
        if (c) {
            framebuffer_write(row, col, c, 0xF, 0);
            if (col >= 32) {
                ++row;
                col = 0;
            } else {
                ++col;
            }
           framebuffer_set_cursor(row, col);
        }
    }

}

