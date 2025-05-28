#include "header/scheduler/pcb.h"

void pcb_init(struct PCB *queue) {
    queue->count = 0;
}

void pcb_enque(struct PCB *queue, struct ProcessControlBlock *pcb) {
    if (queue->count < 16) {
        queue->element[queue->count] = pcb;
        queue->count++;
    }
}

struct ProcessControlBlock *pcb_deque(struct PCB *queue) {
    if (queue->count > 0) {
        struct ProcessControlBlock *pcb = queue->element[0];
        for (int i = 0; i < queue->count - 1; i++) {
            queue->element[i] = queue->element[i + 1];
        }
        queue->count--;
        return pcb;
    }
    return 0;
}