// #include "header/clock/clock.h"

// void print_cmos_time() {
//     uint8_t seconds;
//     uint8_t minutes;
//     uint8_t hours;

//     // syscall(15, (uint32_t) &seconds, (uint32_t) &minutes, (uint32_t) &hours);

//     char str_hours[3];
//     char str_minutes[3];
//     char str_seconds[3];

//     char *ptr_hours = str_hours;
//     char *ptr_minutes = str_minutes;
//     char *ptr_seconds = str_seconds;

//     int_to_str((hours + 7) % 24, ptr_hours);
//     int_to_str(minutes, ptr_minutes);
//     int_to_str(seconds, ptr_seconds);

//     // shell_put_clock(ptr_hours, ptr_minutes, ptr_seconds);
// }

// /**
//  * @brief Menampilkan waktu dalam format HH:MM:SS di sudut kanan bawah layar.
//  *
//  * @param hours Pointer ke string dua karakter untuk jam (misalnya "08").
//  * @param minutes Pointer ke string dua karakter untuk menit (misalnya "58").
//  * @param seconds Pointer ke string dua karakter untuk detik (misalnya "23").
//  */
// void put_clock(const char *hours, const char *minutes, const char *seconds) {
//     uint8_t display_row = VGA_HEIGHT - 1;
//     uint8_t display_col_start = VGA_WIDTH - 8;

//     uint8_t foreground_color = 0xF;
//     uint8_t background_color = 0x0;
//     uint32_t text_attribute = (background_color << 4) | foreground_color;

//     if (!hours || !hours[0] || !hours[1] || !minutes || !minutes[0] || !minutes[1] || !seconds || !seconds[0] || !seconds[1]) {
//         return;
//     }

//     framebuffer_set_cursor(display_row, display_col_start);

//     puts_char(hours[0], text_attribute);
//     puts_char(hours[1], text_attribute);

//     puts_char(':', text_attribute);

//     puts_char(minutes[0], text_attribute);
//     puts_char(minutes[1], text_attribute);

//     puts_char(':', text_attribute);

//     puts_char(seconds[0], text_attribute);
//     puts_char(seconds[1], text_attribute);
// }

// int main() {
//     while (true) {
//         print_cmos_time();
//     }
//     return 0;
// }