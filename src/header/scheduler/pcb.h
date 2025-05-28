#ifndef PCB_H
#define PCB_H
#include <stdint.h>
#include <stdbool.h>

struct PCB {
    struct ProcessControlBlock *element[16];
    uint8_t count;
};

/**
 * @brief Process Control Block
 * 
 * This structure represents a process control block (PCB) that contains
 * the context of a process, including its registers and other necessary
 * information for scheduling.
 */
void pcb_init(struct PCB *queue);

/**
 * @brief
 *
 * @param queue
 * @param pcb
 */
void pcb_enque(struct PCB *queue, struct ProcessControlBlock *pcb);

/**
 * @brief
 *
 * @param queue
 * @return struct ProcessControlBlock*
 */
struct ProcessControlBlock *pcb_deque(struct PCB *queue);
#endif