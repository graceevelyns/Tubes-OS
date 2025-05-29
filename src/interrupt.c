#include "header/interrupt/interrupt.h"
#include "header/interrupt/idt.h"
#include "header/driver/vga.h"
#include "header/cpu/portio.h"
#include "header/driver/keyboard.h"
#include "header/filesystem/ext2.h"
#include "header/console/console.h"
#include "header/process/process.h"
#include "header/scheduler/scheduler.h"
#include "header/common.h"
#include "header/clock/clock.h"

void io_wait(void) {
    out(0x80, 0);
}

void pic_ack(uint8_t irq) {
    if (irq >= 8) out(PIC2_COMMAND, PIC_ACK);
    out(PIC1_COMMAND, PIC_ACK);
}

void pic_remap(void) {
    // Starts the initialization sequence in cascade mode
    out(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4); 
    io_wait();
    out(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);
    io_wait();
    out(PIC1_DATA, PIC1_OFFSET); // ICW2: Master PIC vector offset
    io_wait();
    out(PIC2_DATA, PIC2_OFFSET); // ICW2: Slave PIC vector offset
    io_wait();
    out(PIC1_DATA, 0b0100); // ICW3: tell Master PIC, slave PIC at IRQ2 (0000 0100)
    io_wait();
    out(PIC2_DATA, 0b0010); // ICW3: tell Slave PIC its cascade identity (0000 0010)
    io_wait();

    out(PIC1_DATA, ICW4_8086);
    io_wait();
    out(PIC2_DATA, ICW4_8086);
    io_wait();

    // Disable all interrupts
    out(PIC1_DATA, PIC_DISABLE_ALL_MASK);
    out(PIC2_DATA, PIC_DISABLE_ALL_MASK);
}

void activate_keyboard_interrupt(void) {
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_KEYBOARD));
}
void deactivate_keyboard_interrupt(void) {
    out(PIC1_DATA, PIC_DISABLE_ALL_MASK);
    out(PIC2_DATA, PIC_DISABLE_ALL_MASK);
}

struct TSSEntry _interrupt_tss_entry = {
    .ss0  = GDT_KERNEL_DATA_SEGMENT_SELECTOR,
};

void set_tss_kernel_current_stack(void) {
    uint32_t stack_ptr;
    // Reading base stack frame instead esp
    __asm__ volatile ("mov %%ebp, %0": "=r"(stack_ptr) : /* <Empty> */);
    // Add 8 because 4 for ret address and other 4 is for stack_ptr variable
    _interrupt_tss_entry.esp0 = stack_ptr + 8; 
}

void syscall(struct InterruptFrame frame) {
    switch (frame.cpu.general.eax) {
        case SYSCALL_READ_FILE:
            {
                uint32_t kernel_actual_size_read = 0;
                *((int8_t*) frame.cpu.general.ecx) = read(
                    (struct EXT2DriverRequest*) frame.cpu.general.ebx,
                    &kernel_actual_size_read
                );
                if (*((int8_t*) frame.cpu.general.ecx) == 0) {
                    *((uint32_t*) frame.cpu.general.edx) = kernel_actual_size_read;
                } else {
                    *((uint32_t*) frame.cpu.general.edx) = 0;
                }
            }
            break;
        case SYSCALL_READ_DIRECTORY:
            *((int8_t*) frame.cpu.general.ecx) = read_directory(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case SYSCALL_WRITE_FILE:
            *((int8_t*) frame.cpu.general.ecx) = write(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case SYSCALL_DELETE_ENTRY:
            *((int8_t*) frame.cpu.general.ecx) = delete(
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case SYSCALL_GET_KEYBOARD_BUF:
            *((bool*)frame.cpu.general.edx) = get_keyboard_buffer((char*) frame.cpu.general.ebx, frame.cpu.general.ecx);
            break;
        case SYSCALL_PUTS_CHAR:
            console_putchar((char)frame.cpu.general.ebx);
            break;
        case SYSCALL_PUTS:
            console_putstring((const char*)(frame.cpu.general.ebx));
            break;
        case SYSCALL_KEYBOARD_ACTIVATE: 
            keyboard_state_activate();
            break;
        case SYSCALL_CLEAR_SCREEN:
            console_clear();
            break;
        case SYSCALL_SET_COLOR:
            console_set_color((uint8_t) frame.cpu.general.ebx, (uint8_t) frame.cpu.general.ecx);
            break;
        case SYSCALL_EXIT:
            // exit syscall
            break;
        case SYSCALL_EXEC:
            // exec syscall
            *((int8_t *)frame.cpu.general.ecx) = process_create_user_process(*(struct EXT2DriverRequest *)frame.cpu.general.ebx);
            break;
        case SYSCALL_PS:
            // ps syscall
            for (int i = 0; i < PROCESS_COUNT_MAX; i++) {
                if (_process_list[i].metadata.pid != 0) {
                    char *pid_str = int_to_string(_process_list[i].metadata.pid);

                    console_putstring("Process ID       : ");
                    console_putstring(pid_str);
                    console_putstring("\n");

                    char *state_str = _process_list[i].metadata.state == PROCESS_STATE_RUNNING ? "Running" : "Ready";
                    console_putstring("Process State    : ");
                    console_putstring(state_str);
                    console_putstring("\n");

                    char *name_str = _process_list[i].metadata.name;
                    console_putstring("Process Name     : ");
                    console_putstring(name_str);
                    console_putstring("\n");
                }
            }
            break;
        case SYSCALL_KILL:
            // kill syscall
            {
                uint32_t args = frame.cpu.general.ebx;
                bool found = false;
                for (int i = 0; i < 16; i++) {
                    if (_process_list[i].metadata.pid == args) {
                        process_destroy(args);
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    *((int8_t *)frame.cpu.general.ecx) = (int32_t)1;
                } else {
                    *((int8_t *)frame.cpu.general.ecx) = (int32_t)0;               
                }
            }
            break;
        case SYSCALL_PUTS_AT:
            // for console_putstringat syscall
            {
                uint32_t x = frame.cpu.general.ecx;
                uint32_t y = frame.cpu.general.edx;
                const char *str = (const char *)frame.cpu.general.ebx;
                console_putstring_at(str, (uint8_t)y, (uint8_t)x);
            }
            break;
        case 16:
            // for CMOS time reading syscall
            get_current_cmos_time(
                (uint8_t *)frame.cpu.general.ebx, 
                (uint8_t *)frame.cpu.general.ecx, 
                (uint8_t *)frame.cpu.general.edx
            );
            break;
        // case SYSCALL_MALLOC:
        //     {
        //         uint32_t size = frame.cpu.general.ebx;
        //         if (size == 0) {
        //             *((uint32_t *)frame.cpu.general.ecx) = 0; // Return 0 for zero size
        //             return;
        //         }
        //         void *ptr = malloc(size);
        //         if (ptr == NULL) {
        //             *((uint32_t *)frame.cpu.general.ecx) = 0; // Return 0 on failure
        //         } else {
        //             *((uint32_t *)frame.cpu.general.ecx) = (uint32_t)ptr; // Return pointer in ecx
        //         }
        //     }
        //     break;
        // case SYSCALL_FREE:
        //     {
        //         void *ptr = (void *)frame.cpu.general.ebx;
        //         bool ret = free(ptr);
        //         if (ret) {
        //             *((int8_t *)frame.cpu.general.ecx) = 0; // Return 0 on success
        //         } else {
        //             *((int8_t *)frame.cpu.general.ecx) = -1; // Return -1 on failure
        //         }
        //     }
        //     break;
        // case SYSCALL_REALLOCATE:
        //     {
        //         uint32_t size = frame.cpu.general.ebx;
        //         void *ptr = (void *)frame.cpu.general.ecx;
        //         if (size == 0) {
        //             free(ptr);
        //             *((uint32_t *)frame.cpu.general.edx) = 0; // Return 0 for zero size
        //             return;
        //         }
        //         void *new_ptr = realloc(size);
        //         if (new_ptr == NULL) {
        //             *((uint32_t *)frame.cpu.general.edx) = 0; // Return 0 on failure
        //         } else {
        //             *((uint32_t *)frame.cpu.general.edx) = (uint32_t)new_ptr; // Return pointer in edx
        //         }
        //     }
    }
}

void activate_timer_interrupt(void) {
    __asm__ volatile("cli");
    // Setup how often PIT fire
    uint32_t pit_timer_counter_to_fire = PIT_TIMER_COUNTER;
    out(PIT_COMMAND_REGISTER_PIO, PIT_COMMAND_VALUE);
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) (pit_timer_counter_to_fire & 0xFF));
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) ((pit_timer_counter_to_fire >> 8) & 0xFF));

    // Activate the interrupt
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_TIMER));
}

void main_interrupt_handler(struct InterruptFrame frame) {
    switch (frame.int_number) {
        case (PIC1_OFFSET + IRQ_TIMER):
            {
                struct Context ctx = {
                    .cpu = frame.cpu,
                    .eip = frame.int_stack.eip,
                    .eflags = frame.int_stack.eflags,
                    .cs = frame.int_stack.cs,
                    .page_directory_virtual_addr = process_get_current_running_pcb_pointer() ? 
                        process_get_current_running_pcb_pointer()->context.page_directory_virtual_addr : NULL
                };
                scheduler_save_context_to_current_running_pcb(ctx);
                scheduler_switch_to_next_process();
            }
            break;
        case (PIC1_OFFSET + IRQ_KEYBOARD):
            keyboard_isr();
            break;        case (0xE):
            // Handle page fault
            // The error code is in frame.int_stack.error_code
            // The address that caused the fault is in frame.int_stack.eip
            // You can add your own page fault handler here
            console_putstring("Page Fault: ");
            console_putstring("Error Code: 0x");
            
            // Print error code in hex
            uint32_t error_code = frame.int_stack.error_code;
            char hex_chars[] = "0123456789ABCDEF";
            console_putchar(hex_chars[(error_code >> 4) & 0xF]);
            console_putchar(hex_chars[error_code & 0xF]);
            
            console_putstring(", EIP: 0x");
            
            // Print EIP in hex
            uint32_t eip = frame.int_stack.eip;
            for (int i = 7; i >= 0; i--) {
                console_putchar(hex_chars[(eip >> (i * 4)) & 0xF]);
            }
            
            console_putchar('\n');
            __asm__("hlt");
            break;
        case (0x30): // System call interrupt
            syscall(frame);
            break;
    }
}