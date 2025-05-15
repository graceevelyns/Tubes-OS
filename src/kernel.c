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
#include "header/filesystem/ext2.h"

struct BlockBuffer block_buffer;

void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    
    vga_set();
    vga_set_palette_color();
    console_init();
    
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);

    // const uint8_t fs_signature[BLOCK_SIZE] = {
    //     'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    //     'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    //     'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    //     'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    //     '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    //     [BLOCK_SIZE-2] = 'O',
    //     [BLOCK_SIZE-1] = 'k',
    // };
    // write_blocks(fs_signature, 0, 1);


    // uint8_t *buf[] = {};
    // write_blocks(buf, BOOT_SECTOR, 1);
    // create_ext2();
    
    // struct BlockBuffer b;
    // for (int i = 0; i < 512; i++) b.buf[i] = i % 16;
    // write_blocks(&b, 17, 1);
    // while (true);
    
    initialize_filesystem_ext2();

    // MEMBUAT DIRECTORY
    struct EXT2DriverRequest req_mkdir;
    req_mkdir.parent_inode = 2;
    req_mkdir.name = "testdirr";
    req_mkdir.name_len = 7;
    req_mkdir.buffer_size = 0;
    req_mkdir.buf = NULL;
    int8_t status_mkdir = write(&req_mkdir);
    console_putstring("Welcome to the Course OS\n");
    (void)status_mkdir;
    console_putstring("Create directory status: ");
    if (status_mkdir == 0) {
        console_putstring("Success");
    } else {
        console_putstring("Failed: ");
        char status_str[4];
        status_str[0] = status_mkdir < 0 ? '-' : ' ';
        status_str[1] = '0' + (status_mkdir < 0 ? -status_mkdir : status_mkdir) / 10;
        status_str[2] = '0' + (status_mkdir < 0 ? -status_mkdir : status_mkdir) % 10;
        status_str[3] = '\0';
        console_putstring(status_str);
    }
    console_putchar('\n');

    // MEMBUAT FILE
    struct EXT2DriverRequest req_mkfile;
    // req_mkfile.is_directory = false;
    req_mkdir.parent_inode = 1;
    req_mkdir.name = "testfile";
    req_mkdir.name_len = 7;
    req_mkdir.buffer_size = 0;
    req_mkdir.buf = NULL;
    int8_t status_mkfile = write(&req_mkfile);

    console_putstring("Create directory status: ");

    if (status_mkfile == 0) {
        console_putstring("Success");
    } else {
        console_putstring("Failed: ");
        char status_str[4];
        status_str[0] = status_mkfile < 0 ? '-' : ' ';
        status_str[1] = '0' + (status_mkfile < 0 ? -status_mkfile : status_mkfile) / 10;
        status_str[2] = '0' + (status_mkfile < 0 ? -status_mkfile : status_mkfile) % 10;
        status_str[3] = '\0';
        console_putstring(status_str);
    }
   
    keyboard_state_activate();
    char input_buffer[KEYBOARD_BUFFER_SIZE];
    
    console_putstring("\n>");
    
    while (true) {
        if (get_keyboard_buffer(input_buffer, KEYBOARD_BUFFER_SIZE)) {
            console_putstring(input_buffer);
            // struct BlockBuffer b;
            // for (int i = 0; i < KEYBOARD_BUFFER_SIZE; i++) b.buf[i] = input_buffer[i];
            // write_blocks(&b, 0, 1);
            console_putchar('\n');
            console_putstring(">");
        }
    }
}
