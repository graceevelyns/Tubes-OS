#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/driver/vga.h"
#include "header/console/console.h"
#include "header/interrupt/idt.h"
#include "header/interrupt/interrupt.h"
#include "header/driver/keyboard.h"
#include "header/filesystem/ext2.h"
#include <stdbool.h>


void kernel_setup(void) {
    load_gdt(&_gdt_gdtr); //
    gdt_install_tss();    // Ensure TSS is set up for syscalls/interrupts from user mode
    set_tss_register();   //


    pic_remap();       //
    initialize_idt();  //
    // Keyboard interrupt will be managed by user shell via syscall
    // The kernel's keyboard_state_activate() might set up initial state,
    // but user shell SYSCALL_KEYBOARD_ACTIVATE will take precedence for its input.

    vga_set();                  //
    vga_set_palette_color();    //
    console_init();             // Initialize kernel's console (if used for kernel messages)
    
    initialize_filesystem_ext2(); //
    // init_cwd(1); // This is now done by user-shell's main()

    set_tss_kernel_current_stack();
    kernel_execute_user_program((uint8_t *)0);

    // The following loop will not be reached if kernel_execute_user_program works correctly
    // by transferring control to the user program and not returning.
    while (true) {
        // __asm__("hlt");
    }
}