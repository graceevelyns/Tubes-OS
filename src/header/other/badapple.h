#ifndef BADAPPLE_H
#define BADAPPLE_H

#define FILE_SIZE 101376
#define FRAME_SIZE 12*41
#define CYCLES_PER_MS 10000
#define FRAME_DELAY_MS 33000

#include "../user/user-shell.h"

/**
 * @brief plays the file badapple in the root directory
 * @warning the badapple file is very specific, check other for the file and put it in bin
 */
void badapple();

#endif // BADAPPLE_H