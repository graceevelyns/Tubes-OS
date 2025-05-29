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

    struct EXT2DriverRequest request2 = {
        .buf                   = (uint8_t*) 0,
        .name                  = "clock",
        .parent_inode          = 2,
        .buffer_size           = 0x100000,
        .name_len              = 5,
        .is_directory          = false,
    };
    
    set_tss_kernel_current_stack();
    process_create_user_process(request);
    process_create_user_process(request2);
    activate_timer_interrupt();
    scheduler_switch_to_next_process();
    while (true);
}