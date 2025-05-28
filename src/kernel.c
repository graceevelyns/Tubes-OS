#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/driver/vga.h"
#include "header/console/console.h"
#include "header/interrupt/idt.h"
#include "header/interrupt/interrupt.h"
#include "header/driver/keyboard.h"
#include "header/filesystem/ext2.h"
#include "header/memory/paging.h"
#include <stdbool.h>

void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();

    vga_set();
    vga_set_palette_color();
    console_init();

    initialize_filesystem_ext2();
    gdt_install_tss();
    set_tss_register();

    paging_allocate_user_page_frame(&_paging_kernel_page_directory, (uint8_t*) 0);

    struct EXT2DriverRequest request = {
        .buf                   = (uint8_t*) 0,
        .name                  = "shell",
        .parent_inode                 = 2,
        .buffer_size           = 0x100000,
        .name_len              = 5,
        .is_directory          = false,
    };
    uint32_t bytes_read_in_kernel_setup = 0;
    int8_t retcode = read(&request, &bytes_read_in_kernel_setup);
    if (retcode == 0) {
        console_putstring("Shell loaded successfully.\n");
    } else if (retcode == 1) {
        console_putstring("Error: Shell is not a regular file.\n");
    } else if (retcode == 2) {
        console_putstring("Error: Not enough buffer.\n");
    } else if (retcode == 3) {
        console_putstring("Error: Shell not found.\n");
    } else if (retcode == 4) {
        console_putstring("Error: Parent folder is invalid.\n");
    } else if (retcode == -1) {
        console_putstring("Unknown error occurred while loading shell.\n");
    } else {
        console_putstring("Unexpected error.\n");
    }

    // char* test = "this is a test\n\n";
    // struct EXT2DriverRequest test_request = {
    //     .buf                   = (uint8_t*) test,
    //     .name                  = "test.txt",
    //     .parent_inode                 = 2,
    //     .buffer_size           = 0x1000,
    //     .name_len              = 8,
    //     .is_directory          = false,
    // };

    // retcode = write(&test_request);
    // if (retcode == 0) {
    //     console_putstring("Test file written successfully.\n");
    // } else if (retcode == 1) {
    //     console_putstring("Error: Test file already exists.\n");
    // } else if (retcode == 2) {
    //     console_putstring("Error: Invalid parent inode.\n");
    // } else {
    //     console_putstring("Unknown error occurred while writing test file.\n");
    // }

    // // read the test file to verify
    // uint8_t read_buffer[0x1000];
    // struct EXT2DriverRequest read_request = {
    //     .buf                   = read_buffer,
    //     .name                  = "test.txt",
    //     .parent_inode                 = 2,
    //     .buffer_size           = 0x1000,
    //     .name_len              = 8,
    // };
    // retcode = read(read_request);
    // // compare the read buffer with the original test string
    // if (retcode == 0) {
    //     console_putstring("Test file read successfully: ");
    //     console_putstring((const char*) read_buffer);
    //     for (int i = 0; i < 0x1000; i++) {
    //         if (read_buffer[i] == '\0') {
    //             break;
    //         }
    //         if (read_buffer[i] != test[i]) {
    //             console_putstring("Error: Read buffer does not match the original test string.\n");
    //             break;
    //         }
    //     }
    //     console_putstring("Test file matches the original string.\n");
    // } else if (retcode == 1) {
    //     console_putstring("Error: Test file is not a regular file.\n");
    // } else if (retcode == 2) {
    //     console_putstring("Error: Test file not found.\n");
    // } else {
    //     console_putstring("Unknown error occurred while reading test file.\n");
    // }

    set_tss_kernel_current_stack();
    kernel_execute_user_program((uint8_t*) 0);

    while (true);
}