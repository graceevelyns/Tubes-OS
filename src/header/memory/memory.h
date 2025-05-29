#ifndef _MEMORY_H
#define _MEMORY_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "paging.h"
#include "../stdlib/string.h"

// #define HEAP_START_ADDRESS (0 + PAGE_FRAME_SIZE)

// void initialize_memory();

void *malloc(uint32_t size);

bool free(void *ptr);

void *realloc(uint32_t size);

#endif