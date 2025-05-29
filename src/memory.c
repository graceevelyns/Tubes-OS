#include "header/memory/memory.h"

// void initialize_memory()
// {
//     int code_retval = paging_allocate_user_page_frame((uint8_t *)0); // user code region
//     (void)code_retval;
//     int heap_retval = allocate_single_user_page_frame((uint8_t *)HEAP_START_ADDRESS); // heap region
//     (void)heap_retval;
// }

void *malloc(uint32_t size)
{
    if (size == 0)
    {
        return;
    }
    return NULL;

}

bool free(void *ptr)
{
    return true;
}

void *realloc(uint32_t size)
{
    // if (size == 0)
    // {
    //     free(ptr);
    //     return;
    // }
    return NULL;
    // Reallocate memory logic here
}