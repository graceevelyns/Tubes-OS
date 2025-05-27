#include "header/other/badapple.h"

void badapple() {
    // Open the badapple file in the root directory
    int fd = syscall(SYSCALL_READ_FILE, EXT2_ROOT_INO, (uint32_t)"badapple", 0);
    if (fd < 0) {
        shell_putstring("Failed to open badapple file.\n");
        return;
    }

    char frame[FRAME_SIZE];
    int frame_count = 0;

    while (frame_count < FILE_SIZE / FRAME_SIZE) {
        // Read a frame from the file
        int bytes_read = syscall(SYSCALL_READ_FILE, fd, frame, FRAME_SIZE);
        if (bytes_read <= 0) {
            break; // End of file or error
        }

        // Display the frame (this is a placeholder for actual rendering logic)
        for (int i = 0; i < FRAME_SIZE; i++) {
            shell_putchar(frame[i]);
        }

        // Simulate delay for frame rate
        for (volatile int i = 0; i < CYCLES_PER_MS; i++);
        
        frame_count++;
    }

    syscall(SYSCALL_CLOSE_FILE, fd, 0, 0); // Close the file descriptor
}