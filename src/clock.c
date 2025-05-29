#include "header/console/console.h"
#include "header/clock/clock.h"

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    __asm__ volatile("mov %0, %%ebx" : /* <Empty> */ : "r"(ebx));
    __asm__ volatile("mov %0, %%ecx" : /* <Empty> */ : "r"(ecx));
    __asm__ volatile("mov %0, %%edx" : /* <Empty> */ : "r"(edx));
    __asm__ volatile("mov %0, %%eax" : /* <Empty> */ : "r"(eax));
    __asm__ volatile("int $0x30");
}


/**
 * @brief Menampilkan waktu dalam format HH:MM:SS di sudut kanan bawah layar.
 *
 * @param hours Pointer ke string dua karakter untuk jam (misalnya "08").
 * @param minutes Pointer ke string dua karakter untuk menit (misalnya "58").
 * @param seconds Pointer ke string dua karakter untuk detik (misalnya "23").
 */
void put_clock(const char *hours, const char *minutes, const char *seconds) {
    // uint8_t foreground_color = 0xF;
    // uint8_t background_color = 0x0;
    // uint32_t text_attribute = (background_color << 4) | foreground_color;

    if (!hours || !hours[0] || !hours[1] || !minutes || !minutes[0] || !minutes[1] || !seconds || !seconds[0] || !seconds[1]) {
        return;
    }

    syscall(14, (uint32_t)hours, X_POS, Y_POS);
    syscall(14, (uint32_t)":", X_POS + 2, Y_POS);
    syscall(14, (uint32_t)minutes, X_POS + 3, Y_POS);
    syscall(14, (uint32_t)":", X_POS + 5, Y_POS);
    syscall(14, (uint32_t)seconds, X_POS + 6, Y_POS);
}


void print_cmos_time() {
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;

    syscall(15, (uint32_t) &seconds, (uint32_t) &minutes, (uint32_t) &hours);

    char str_hours[3];
    char str_minutes[3];
    char str_seconds[3];

    char *ptr_hours = str_hours;
    char *ptr_minutes = str_minutes;
    char *ptr_seconds = str_seconds;

    int_to_str((hours + 7) % 24, ptr_hours);
    int_to_str(minutes, ptr_minutes);
    int_to_str(seconds, ptr_seconds);

    put_clock(ptr_hours, ptr_minutes, ptr_seconds);
}

int main() {
    while (true) {
        print_cmos_time();
    }
    return 0;
}