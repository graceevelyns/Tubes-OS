#include "header/scheduler/scheduler.h"
#include "header/interrupt/interrupt.h"
#include "header/kernel-entrypoint.h"
#include "header/scheduler/pcb.h"

struct PCB pcb_queue = {0};

void scheduler_init(void) {
    // init pcb queue
    struct ProcessControlBlock *new_pcb = pcb_deque(&pcb_queue);
    if (new_pcb == 0) return; // Safety check: do nothing if queue is empty
    paging_use_page_directory(new_pcb->context.page_directory_virtual_addr); // set the page directory for the new process
    pcb_enque(&pcb_queue, new_pcb); // re-enqueue the new process to the queue
    new_pcb->metadata.state = PROCESS_STATE_RUNNING; // set the new process state to running
}

void scheduler_save_context_to_current_running_pcb(struct Context ctx) {
    struct ProcessControlBlock *temp_pcb = process_get_current_running_pcb_pointer();
    if (temp_pcb != 0) {
        temp_pcb->context = ctx;
    }
}

// using round-robin scheduling algorithm
// and context switching to the next process
__attribute__((noreturn)) void scheduler_switch_to_next_process(void) {
    struct ProcessControlBlock *current_pcb = process_get_current_running_pcb_pointer();
    struct ProcessControlBlock *next_pcb = pcb_deque(&pcb_queue);

    if (next_pcb == 0) {
        if (current_pcb != 0 && (current_pcb->metadata.state == PROCESS_STATE_RUNNING || current_pcb->metadata.state == PROCESS_STATE_READY)) {
            next_pcb = current_pcb;
        } else {
            // No process to run, halt or loop forever
            while (1) { __asm__("hlt"); }
        }
    }

    if (current_pcb != 0 && current_pcb != next_pcb) {
        current_pcb->metadata.state = PROCESS_STATE_READY;
        pcb_enque(&pcb_queue, current_pcb);
    }
    next_pcb->metadata.state = PROCESS_STATE_RUNNING;

    paging_use_page_directory(next_pcb->context.page_directory_virtual_addr);
    pic_ack(IRQ_TIMER + PIC1_OFFSET);
    process_context_switch(next_pcb->context);
}