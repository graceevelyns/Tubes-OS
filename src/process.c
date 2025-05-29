#include "header/process/process.h"
#include "header/memory/paging.h"
#include "header/stdlib/string.h"
#include "header/cpu/gdt.h"
#include "header/scheduler/scheduler.h"



static struct ProcessManagerState process_manager_state = {
    .process_map = {[0 ... PROCESS_COUNT_MAX - 1] = false}, // initialize all process map to false
    .active_process_count = 0
};

struct ProcessControlBlock _process_list[PROCESS_COUNT_MAX] = {0};

struct ProcessControlBlock* process_get_current_running_pcb_pointer(void) {
    // find the first process that is currently running
    for (int i = 0; i < PROCESS_COUNT_MAX; i++) {
        if (process_manager_state.process_map[i] && _process_list[i].metadata.state == PROCESS_STATE_RUNNING) {
            return &_process_list[i];
        }
    }
    return NULL; // no running process found
}

int32_t process_create_user_process(struct EXT2DriverRequest request) {
    int32_t retcode = PROCESS_CREATE_SUCCESS; 
    if (process_manager_state.active_process_count >= PROCESS_COUNT_MAX) {
        retcode = PROCESS_CREATE_FAIL_MAX_PROCESS_EXCEEDED;
        goto exit_cleanup;
    }

    // Ensure entrypoint is not located at kernel's section at higher half
    if ((uint32_t) request.buf >= KERNEL_VIRTUAL_ADDRESS_BASE) {
        retcode = PROCESS_CREATE_FAIL_INVALID_ENTRYPOINT;
        goto exit_cleanup;
    }

    // Check whether memory is enough for the executable and additional frame for user stack
    uint32_t page_frame_count_needed = ceil_div(request.buffer_size + PAGE_FRAME_SIZE, PAGE_FRAME_SIZE);
    if (!paging_allocate_check(page_frame_count_needed) || page_frame_count_needed > PROCESS_PAGE_FRAME_COUNT_MAX) {
        retcode = PROCESS_CREATE_FAIL_NOT_ENOUGH_MEMORY;
        goto exit_cleanup;
    }

    // Process PCB 
    int32_t p_index = process_list_get_inactive_index();
    struct ProcessControlBlock *new_pcb = &(_process_list[p_index]);

    new_pcb->metadata.pid = process_generate_new_pid();

    struct PageDirectory *old_page_dir = paging_get_current_page_directory_addr();
    struct PageDirectory *new_page_dir = paging_create_new_page_directory();

    new_pcb->context.page_directory_virtual_addr = new_page_dir;
    paging_allocate_user_page_frame(new_page_dir, request.buf); // allocate the page frame for the entrypoint
    paging_use_page_directory(new_pcb->context.page_directory_virtual_addr); // switch to the new page directory

    uint32_t nol = 0;
    retcode = read(&request, &nol);

    paging_use_page_directory(old_page_dir);

    if (retcode != 0) {
        retcode = PROCESS_CREATE_FAIL_FS_READ_FAILURE;
        goto exit_cleanup;
    }

    // initialize the new PCB
    new_pcb->metadata.state = PROCESS_STATE_READY;

    uint32_t user_stack_top = 0x800000;
    paging_allocate_user_page_frame(new_page_dir, (void*)(user_stack_top - PAGE_FRAME_SIZE));

    new_pcb->context.eflags |= CPU_EFLAGS_BASE_FLAG | CPU_EFLAGS_FLAG_INTERRUPT_ENABLE;

    // eip
    new_pcb->context.eip = (uint32_t)request.buf;
    new_pcb->context.cpu = (struct CPURegister) {
        .index = {
            .edi = 0,
            .esi = 0,
        },
        .stack = {
            .ebp = user_stack_top,
            .esp = user_stack_top,
        },
        .general = {
            .ebx = 0,
            .edx = 0,
            .ecx = 0,
            .eax = 0,
        },
        .segment = {
            .ds = GDT_USER_DATA_SEGMENT_SELECTOR | 0x3,
            .es = GDT_USER_DATA_SEGMENT_SELECTOR | 0x3,
            .fs = GDT_USER_DATA_SEGMENT_SELECTOR | 0x3,
            .gs = GDT_USER_DATA_SEGMENT_SELECTOR | 0x3,
        },
    };

    new_pcb->context.cs = 0x18 | 0x3;

    pcb_enque(&pcb_queue, new_pcb);

    memset(new_pcb->metadata.name, 0, PROCESS_NAME_LENGTH_MAX);
    memcpy(new_pcb->metadata.name, request.name, 8);

exit_cleanup:
    return retcode;
}

bool process_destroy(uint32_t pid) {
    if (pid == 0 || pid >= PROCESS_COUNT_MAX) {
        return false;
    }

    struct ProcessControlBlock *pcb = NULL;
    int8_t index = -1;

    for (int i = 0; i < PROCESS_COUNT_MAX; ++i)
    {
        if (_process_list[i].metadata.pid == pid) {
            pcb = &_process_list[i];
            index = i;
            break;
        }
    }

    if (pcb == NULL) {
        return false;
    }

    for (int i = 0; i < pcb_queue.count; ++i) {
        if (pcb_queue.element[i] == pcb) {
            for (int j = i; j < pcb_queue.count - 1; ++j) {
                pcb_queue.element[j] = pcb_queue.element[j + 1];
            }
            pcb_queue.element[pcb_queue.count - 1] = NULL;
            pcb_queue.count--;
            break;
        }
    }

    // free memory used by the process
    paging_free_user_page_frame(pcb->context.page_directory_virtual_addr, 0x0);

    // free page directory
    paging_free_page_directory(pcb->context.page_directory_virtual_addr);

    _process_list[index] = (struct ProcessControlBlock) {0};

    process_manager_state.process_map[pid - 1] = false;
    process_manager_state.active_process_count--;

    return true;
}

// helper

uint32_t ceil_div(uint32_t a, uint32_t b) {
    return (a + b - 1) / b;
}

int32_t process_list_get_inactive_index(void) {
    for (int i = 0; i < PROCESS_COUNT_MAX; i++) {
        if (!process_manager_state.process_map[i]) {
            return i;
        }
    }
    return -1; // no inactive index found
}

uint32_t process_generate_new_pid(void) {
    int32_t pid = process_list_get_inactive_index();
    if (pid < 0) {
        return 0; // no available PID
    }
    process_manager_state.process_map[pid] = true;
    process_manager_state.active_process_count++;
    return pid + 1; // PID starts from 1
}