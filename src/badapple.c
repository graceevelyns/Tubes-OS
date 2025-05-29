#include "header/other/badapple.h"

uint8_t *read_buffer;

void delay (uint32_t ms) {
    // Simple delay loop for demonstration purposes
    for (volatile uint32_t i = 0; i < ms * CYCLES_PER_MS; i++);
}

void badapple() {
    // clear console
    shell_clear_screen();
    
    // play the badapple file

    while (true) {
        // read the badapple file
        memset(read_buffer, 0, FILE_SIZE); // Ensure the buffer is empty before reading
        struct EXT2DriverRequest request = {
            .buf = read_buffer,
            .name = "badapplemini",
            .parent_inode = EXT2_ROOT_INO,
            .buffer_size = FILE_SIZE,
            .name_len = strlen("badapplemini"),
        };
        
        uint32_t retcode;
        syscall(SYSCALL_READ_FILE, (uint32_t)&request, (uint32_t)&retcode, 0);
        
        if (retcode != 0) {
            shell_putstring("Error reading badapple file: ");
            if (retcode == 1) {
                shell_putstring("not a file\n");
            } else if (retcode == 2) {
                shell_putstring("not enough buffer\n");
            } else if (retcode == 3) {
                shell_putstring("not found\n");
            } else if (retcode == 4) {
                shell_putstring("parent folder invalid\n");
            } else {
                shell_putstring("unknown error\n");
            }
            return;
        }
        


        char *current_ptr = (char *)request.buf;
        char *buffer_end_ptr = current_ptr + FILE_SIZE;

        while (current_ptr < buffer_end_ptr) {
            char *frame_data_ptr = current_ptr;
            while (frame_data_ptr < buffer_end_ptr && *frame_data_ptr != '\n') {
                frame_data_ptr++;
            }

            if (frame_data_ptr >= buffer_end_ptr) {
                break;
            }
            frame_data_ptr++;

            if (frame_data_ptr + FRAME_SIZE > buffer_end_ptr) {
                break;
            }

            shell_clear_screen();
            for (uint32_t i = 0; i < FRAME_SIZE; i++) {
                shell_putchar((char)i);
            }

            delay(FRAME_DELAY_MS);

            uint32_t pressed_char_code = 0;

            syscall(SYSCALL_GET_KEYBOARD_BUF, (uint32_t)&pressed_char_code, 0, 0);

            if (pressed_char_code == 'q') {
                return;
            }

            current_ptr = frame_data_ptr + FRAME_SIZE;
        }
    }
}