#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/driver/vga.h"
#include "header/console/console.h"
#include "header/interrupt/idt.h"
#include "header/interrupt/interrupt.h"
#include "header/driver/keyboard.h"
#include "header/filesystem/ext2.h"
#include "header/stdlib/string.h"
#include "header/command/command.h"
#include "header/process/process.h"
#include "header/scheduler/scheduler.h"
#include "header/scheduler/pcb.h"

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

    struct EXT2DriverRequest request = {
        .buf                   = (uint8_t*) 0,
        .name                  = "shell",
        .parent_inode          = 2,
        .buffer_size           = 0x100000,
        .name_len              = 5,
        .is_directory          = false,
    };
    // uint32_t bytes_read_in_kernel_setup = 0;
    // int8_t retcode = read(&request, &bytes_read_in_kernel_setup);
    // if (retcode == 0) {
    //     console_putstring("Shell loaded successfully.\n");
    // } else if (retcode == 1) {
    //     console_putstring("Error: Shell is not a regular file.\n");
    // } else if (retcode == 2) {
    //     console_putstring("Error: Not enough buffer.\n");
    // } else if (retcode == 3) {
    //     console_putstring("Error: Shell not found.\n");
    // } else if (retcode == 4) {
    //     console_putstring("Error: Parent folder is invalid.\n");
    // } else if (retcode == -1) {
    //     console_putstring("Unknown error occurred while loading shell.\n");
    // } else {
    //     console_putstring("Unexpected error.\n");
    // }
    
    set_tss_kernel_current_stack();
    process_create_user_process(request);
    scheduler_init();
    scheduler_switch_to_next_process();
    while (true);
}