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

// struct BlockBuffer block_buffer;
// #define MAX_INPUT_TOKENS 10
// #define MAX_TOKEN_LENGTH 128

// // static char kernel_main_input_buffer[KEYBOARD_BUFFER_SIZE];
// // static char *kernel_main_tokens[MAX_INPUT_TOKENS];

// int parse_input(char *input, char *tokens[], int max_tokens) {
//     int count = 0;
//     bool in_token = false;

//     while (*input != '\0' && count < max_tokens) {
//         if (*input == ' ' || *input == '\t' || *input == '\n' || *input == '\r') {
//             if (in_token) {
//                 *input = '\0';
//                 in_token = false;
//             }
//         } else {
//             if (!in_token) {
//                 tokens[count++] = input;
//                 in_token = true;
//             }
//         }
//         input++;
//     }

//     return count;
// }

// // void kernel_setup(void) {
// //     load_gdt(&_gdt_gdtr);
// //     pic_remap();
// //     initialize_idt();
// //     activate_keyboard_interrupt();
    
// //     vga_set();
// //     vga_set_palette_color();
// //     console_init();
    
// //     initialize_filesystem_ext2();
// //     init_cwd(1);

// //     console_putstring("Welcome to the keOShanyalahmitOS\n");

// //     hello_world();
    
// //     keyboard_state_activate();
// //     int token_count;
    
// //     console_putstring("\n/>");
    
// //     while (true) {
// //         if (get_keyboard_buffer(kernel_main_input_buffer, KEYBOARD_BUFFER_SIZE)) {
// //             // Hapus newline di akhir input_buffer jika ada (dari Enter)
// //             int len = strlen(kernel_main_input_buffer);
// //             if (len > 0 && (kernel_main_input_buffer[len-1] == '\n' || kernel_main_input_buffer[len-1] == '\r')) {
// //                 kernel_main_input_buffer[len-1] = '\0';
// //                  if (len > 1 && (kernel_main_input_buffer[len-2] == '\r' || kernel_main_input_buffer[len-2] == '\n')) { // Handle CRLF
// //                     kernel_main_input_buffer[len-2] = '\0';
// //                 }
// //             }
            
// //             if (strlen(kernel_main_input_buffer) == 0) { // Input kosong, tampilkan prompt lagi
// //                 console_putstring(cwd_state.current_path);
// //                 console_putstring(">");
// //                 continue;
// //             }

// //             token_count = parse_input(kernel_main_input_buffer, kernel_main_tokens, MAX_INPUT_TOKENS);

// //             if (token_count > 0) {
// //                 const char *command = kernel_main_tokens[0];
// //                 // console_putstring("Command: ["); console_putstring(command); console_putstring("]\n");
// //                 // for(int i=1; i < token_count; i++) {
// //                 //    console_putstring("Arg"); console_putchar(i+'0'); console_putstring(": ["); console_putstring(kernel_main_tokens[i]); console_putstring("]\n");
// //                 // }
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
        .parent_inode          = 2,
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
    // Create init process and execute it
    process_create_user_process(request);
    scheduler_init();
    scheduler_switch_to_next_process();

//                 if (strcmp(command, "cd", strlen("cd")) == 0 && strlen(command) == strlen("cd")) {
//                     if (token_count > 1) {
//                         cmd_cd(kernel_main_tokens[1]);
//                     } else {
//                         console_putstring("cd: missing operand\n");
//                         // Atau implementasikan `cd` tanpa argumen ke home (jika ada konsep home)
//                         // Untuk sekarang, anggap butuh argumen.
//                     }
//                 } else if (strcmp(command, "hello", strlen("hello")) == 0 && strlen(command) == strlen("hello")) {
//                     hello_world();
//                 } else if (strcmp(command, "ls", strlen("ls")) == 0 && strlen(command) == strlen("ls")) {
//                     // `ls` bisa menerima path sebagai argumen, tapi implementasi `cmd_ls` saat ini
//                     // hanya menampilkan isi CWD. Perlu modifikasi `cmd_ls` jika ingin `ls <path>`.
//                     cmd_ls();
//                 } else if (strcmp(command, "mkdir", strlen("mkdir")) == 0 && strlen(command) == strlen("mkdir")) {
//                     if (token_count > 1) {
//                         cmd_mkdir(kernel_main_tokens[1]);
//                     } else {
//                         console_putstring("mkdir: missing operand\n");
//                     }
//                 } else if (strcmp(command, "cat", strlen("cat")) == 0 && strlen(command) == strlen("cat")) {
//                     if (token_count > 1) {
//                         cmd_cat(kernel_main_tokens[1]);
//                     } else {
//                         console_putstring("cat: missing operand\n");
//                     }
//                 } else if (strcmp(command, "cp", strlen("cp")) == 0 && strlen(command) == strlen("cp")) {
//                     if (token_count > 2) {
//                         cmd_cp(kernel_main_tokens[1], kernel_main_tokens[2]);
//                     } else {
//                         console_putstring("cp: missing file operand\n");
//                     }
//                 } else if (strcmp(command, "rm", strlen("rm")) == 0 && strlen(command) == strlen("rm")) {
//                     if (token_count > 1) {
//                         cmd_rm(kernel_main_tokens[1]);
//                     } else {
//                         console_putstring("rm: missing operand\n");
//                     }
//                 } else if (strcmp(command, "mv", strlen("mv")) == 0 && strlen(command) == strlen("mv")) {
//                     if (token_count > 2) {
//                         cmd_mv(kernel_main_tokens[1], kernel_main_tokens[2]);
//                     } else {
//                         console_putstring("mv: missing file operand\n");
//                     }
//                 } else if (strcmp(command, "find", strlen("find")) == 0 && strlen(command) == strlen("find")) {
//                     if (token_count > 1) {
//                         cmd_find(kernel_main_tokens[1]);
//                     } else {
//                         console_putstring("find: missing operand (filename)\n");
//                     }
//                 } else if (strcmp(command, "clear", strlen("clear")) == 0 || strcmp(command, "cls", strlen("cls")) == 0 ) {
//                      if (strlen(command) == strlen("clear") || strlen(command) == strlen("cls")) {
//                         console_clear();
//                      } else {
//                         console_putstring("Perintah tidak dikenal: ");
//                         console_putstring(command);
//                         console_putchar('\n');
//                      }
//                 }
//                 // Tambahkan perintah lain di sini (misalnya, `hello` jika masih mau)
//                 // else if (strcmp(command, "hello", 5) == 0) {
//                 //    hello_world();
//                 // }
//                 else {
//                     console_putstring("Perintah tidak dikenal: ");
//                     console_putstring(command);
//                     console_putchar('\n');
//                 }
//             }
            
//             console_putstring(cwd_state.current_path); // Tampilkan CWD di prompt
//             console_putstring(">");
//         }
//         // Tambahkan yield atau HLT di sini jika OS Anda mendukung multitasking/idle
//         // __asm__("hlt"); 
//     }
// }
    while (true);
}
