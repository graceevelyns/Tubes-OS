#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include <stdbool.h>
// #include "header/text/framebuffer.h"
#include "header/driver/vga.h"
#include "header/console/console.h"
#include "header/interrupt/idt.h"
#include "header/driver/keyboard.h"
#include "header/text/food.h"
#include "header/driver/disk.h"

void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();

    // vga_set();
    // vga_set_palette_color();
    // console_init();
    
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);

    struct BlockBuffer b;
    for (int i = 0; i < 512; i++) b.buf[i] = i % 16;
    write_blocks(&b, 17, 1);
    while (true);
   
    // keyboard_state_activate();
    // char input_buffer[KEYBOARD_BUFFER_SIZE];
    // uint8_t current_prompt_row = 0;
    // uint8_t current_prompt_col = 1;

    // print_food(); // jadi background

    // framebuffer_write(current_prompt_row, 0, '>', 0xF, 0x0);
    // framebuffer_write(current_prompt_row, 1, ' ', 0xF, 0x0);
    // framebuffer_set_cursor(current_prompt_row, current_prompt_col);
    // keyboard_set_cursor_tracking(current_prompt_row, current_prompt_col);
    
    // for (uint8_t i = 0; i < 255; i++) {
    //     console_set_color(4, i);
    //     console_putstring(" ");
    // }
    
    // console_set_color(4, 0);
    
    // console_putstring("\n>");
    
    // while (true) {
    //     if (get_keyboard_buffer(input_buffer, KEYBOARD_BUFFER_SIZE)) {
    //         // get_keyboard_cursor_position(&current_prompt_row, &current_prompt_col);
    //         // current_prompt_col = 0;
    //         // framebuffer_write(current_prompt_row, current_prompt_col, '>', 0xF, 0x0);
    //         // framebuffer_write(current_prompt_row, current_prompt_col + 1, ' ', 0xF, 0x0);
    //         // current_prompt_col++;
    //         // framebuffer_set_cursor(current_prompt_row, current_prompt_col);
    //         // keyboard_set_cursor_tracking(current_prompt_row, current_prompt_col);

    //         console_putstring(input_buffer);
    //         console_putchar('\n');
    //         console_putstring(">");
    //     }
    // }

}

