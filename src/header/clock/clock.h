#ifndef CMOS_H
#define CMOS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define CMOS_IO_ADDRESS_PORT 0x70
#define CMOS_IO_DATA_PORT    0x71

#define CMOS_REGISTER_SECONDS  0x00
#define CMOS_REGISTER_MINUTES  0x02
#define CMOS_REGISTER_HOURS    0x04
#define CMOS_REGISTER_WEEKDAY  0x06
#define CMOS_REGISTER_DAY_OF_MONTH 0x07
#define CMOS_REGISTER_MONTH    0x08
#define CMOS_REGISTER_YEAR     0x09

#include "header/driver/vga_regs.h"
#include "header/console/console.h"
#include "header/font/font.h"

#define WIDTH VGA_WIDTH / font.Width
#define HEIGHT VGA_HEIGHT / font.Height
#define X_POS (WIDTH - 8)
#define Y_POS (HEIGHT - 1)

static inline void io_write_byte(uint16_t port, uint8_t value) {
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t io_read_byte(uint16_t port) {
    uint8_t result;
    __asm__ volatile("inb %1, %0" : "=a"(result) : "Nd"(port));
    return result;
}

static inline void disable_interrupts() {
    __asm__ volatile("cli");
}

static inline void enable_interrupts() {
    __asm__ volatile("sti");
}

static inline uint8_t cmos_read_register(uint8_t register_address) {
    io_write_byte(CMOS_IO_ADDRESS_PORT, register_address);
    uint8_t received_data = io_read_byte(CMOS_IO_DATA_PORT);
    return received_data;
}

static inline void cmos_write_register(uint8_t register_address, uint8_t data_value) {
    disable_interrupts();
    io_write_byte(CMOS_IO_ADDRESS_PORT, register_address);
    io_write_byte(CMOS_IO_DATA_PORT, data_value);
    enable_interrupts();
}

static inline uint8_t convert_bcd_to_binary(uint8_t bcd_value) {
    return ((bcd_value / 16) * 10) + (bcd_value % 16);
}

// read CMOS time in BCD format and convert to binary
static inline void get_current_cmos_time(uint8_t *output_seconds, uint8_t *output_minutes, uint8_t *output_hours) {
    *output_seconds = convert_bcd_to_binary(cmos_read_register(CMOS_REGISTER_SECONDS));
    *output_minutes = convert_bcd_to_binary(cmos_read_register(CMOS_REGISTER_MINUTES));
    *output_hours = convert_bcd_to_binary(cmos_read_register(CMOS_REGISTER_HOURS));
}

static inline void int_to_str(int number, char *string_buffer) {
    int current_idx = 0;
    
    if (number == 0) {
        string_buffer[current_idx++] = '0';
        string_buffer[current_idx++] = '0';
        string_buffer[current_idx] = '\0';
        return;
    }

    if (number < 10) {
        string_buffer[current_idx++] = '0';
    }

    int tens_digit = number / 10;
    int units_digit = number % 10;

    string_buffer[current_idx++] = (char)(tens_digit + '0');
    string_buffer[current_idx++] = (char)(units_digit + '0');
    string_buffer[current_idx] = '\0';
}

void put_clock(const char *hours, const char *minutes, const char *seconds);

#endif