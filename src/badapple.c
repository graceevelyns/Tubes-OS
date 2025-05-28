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
        
        // play the frames loop
        // Assuming FRAME_SIZE and FRAME_DELAY_MS are defined (e.g., in a header file like badapple.h)
        // Example: #define FRAME_SIZE (80*25) // For an 80x25 char screen
        // Example: #define FRAME_DELAY_MS 33  // For ~30 FPS

        char *current_ptr = (char *)request.buf;
        // FILE_SIZE is the total size of the data read into request.buf
        char *buffer_end_ptr = current_ptr + FILE_SIZE;

        while (current_ptr < buffer_end_ptr) {
            // 1. Parse past the frame index line (which ends with a newline character '\n')
            char *frame_data_ptr = current_ptr;
            while (frame_data_ptr < buffer_end_ptr && *frame_data_ptr != '\n') {
            frame_data_ptr++;
            }

            if (frame_data_ptr >= buffer_end_ptr) {
            // Reached end of buffer or malformed line (no newline)
            break;
            }
            frame_data_ptr++; // Move pointer past the '\n' to the actual frame ASCII data

            // Check if there's enough data remaining in the buffer for a complete frame
            if (frame_data_ptr + FRAME_SIZE > buffer_end_ptr) {
            // Not enough data for a full frame, stop processing this buffer
            break;
            }

            // 2. Display the frame content
            shell_clear_screen(); // Clear the console before drawing the new frame
            for (uint32_t i = 0; i < FRAME_SIZE; i++) {
                shell_putchar((char)i); // Output one character of the frame
            }

            // 3. Delay to control frame rate
            delay(FRAME_DELAY_MS); // Use the defined delay

            // 4. Check for keyboard input 'q' to terminate the animation
            uint32_t pressed_char_code = 0; // Variable to store the character code from syscall
            // The following is a hypothetical non-blocking syscall to get a key.
            // Replace SYSCALL_GET_KEY_NON_BLOCKING with your OS's actual syscall ID.
            // The parameters (like how status is returned) might also differ.
            // syscall(SYSCALL_GET_KEY_NON_BLOCKING, (uint32_t)&pressed_char_code, 0, 0);

            if (pressed_char_code == 'q') {
            // If SYSCALL_READ_FILE dynamically allocated request.buf, it should be freed.
            // Replace SYSCALL_FREE_MEMORY with your OS's actual syscall ID for freeing memory.
            // Example: syscall(SYSCALL_FREE_MEMORY, (uint32_t)request.buf, 0, 0);
            return; // Exit the badapple function
            }

            // 5. Advance the current_ptr to the beginning of the next frame's index line
            current_ptr = frame_data_ptr + FRAME_SIZE;
        }

        // If SYSCALL_READ_FILE dynamically allocated request.buf, it should be freed here
        // at the end of processing all frames from the current buffer load.
        // This prevents a memory leak if the outer `while(true)` loop re-reads the file.
        // Example: syscall(SYSCALL_FREE_MEMORY, (uint32_t)request.buf, 0, 0);
        // request.buf = NULL; // Good practice after freeing, if the pointer is reused.
    }
}