#include "header/driver/vga.h"
#include "header/driver/vga_regs.h"
#include "header/cpu/portio.h"
#include "header/stdlib/string.h"

static void write_vga_register(uint16_t port_index, uint8_t index, uint8_t value) {
    out(port_index, index);
    out(port_index + 1, value);
}

static void write_vga_registers(uint16_t port_index, uint8_t *values, uint8_t count) {
    for (uint8_t i = 0; i < count; i++) {
        out(port_index, i);
        out(port_index + 1, values[i]);
    }
}

// register Mode 13h (Sumber: FreeVGA Project / OSDev Wiki)
uint8_t g_mode13_misc_output = 0x63; 

uint8_t g_mode13_seq[5] = {
    0x03, // 0: Reset
    0x01, // 1: Clocking Mode
    0x0F, // 2: Map Mask
    0x00, // 3: Character Map Select
    0x0E, // 4: Memory Mode
};

// CRTC registers (Indeks 0-24)
uint8_t g_mode13_crtc[25] = {
    0x5F, 0x4F, 0x50, 0x82, 0x54, 0x80, 0xBF, 0x1F,
    0x00, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x9C, 0x0E, 0x8F, 0x28, 0x40, 0x96, 0xB9, 0xA3,
    0xFF
};

// Graphics Controller registers (Indeks 0-8)
uint8_t g_mode13_gc[9] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x05, 0x0F,
    0xFF
};

// Attribute Controller registers (Indeks 0-20)
uint8_t g_mode13_ac[21] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
    0x41, 0x00, 0x0F, 0x00, 0x00 // Indeks 16-20
};


/**
 * @brief Sets the video mode to VGA Mode 13h (320x200, 256 colors).
 */
void vga_set() {
    out(VGA_MISC_WRITE, g_mode13_misc_output);

    write_vga_registers(VGA_SEQ_INDEX, g_mode13_seq, 5);

    // --- Program CRTC ---
    // Unlock CRTC registers (bit 7 of index 0x11 must be 0)
    write_vga_register(VGA_CRTC_INDEX, 0x11, g_mode13_crtc[0x11] & 0x7F);
    // Write CRTC registers 0-24
    write_vga_registers(VGA_CRTC_INDEX, g_mode13_crtc, 25);
    // TODO: Consider locking CRTC again if needed: write_vga_register(VGA_CRTC_INDEX, 0x11, g_mode13_crtc[0x11] | 0x80);

    // --- Program Graphics Controller (GC) ---
    write_vga_registers(VGA_GC_INDEX, g_mode13_gc, 9);

    // --- Program Attribute Controller (AC) ---
    in(VGA_INSTAT_READ);
    for (uint8_t i = 0; i < 21; i++) {
        out(VGA_AC_INDEX, i); 
        out(VGA_AC_WRITE, g_mode13_ac[i]);
    }
    out(VGA_AC_INDEX, 0x10);
    out(VGA_AC_WRITE, g_mode13_ac[0x10]);

    in(VGA_INSTAT_READ);
    out(VGA_AC_INDEX, 0x20);
}

/**
 * @brief Clears the Mode 13h screen to a specific color index.
 * @param color The 8-bit color index (0-255).
 */
void vga_clear_screen(uint8_t color) {
    memset(VGA_MEMORY_ADDR, color, VGA_MEMORY_SIZE);
}

/**
 * @brief Plots a single pixel in Mode 13h.
 * @param x X coordinate (0-319).
 * @param y Y coordinate (0-199).
 * @param color The 8-bit color index (0-255).
 */
void vga_put_pixel(uint16_t x, uint16_t y, uint8_t color) {
    if (x >= VGA_WIDTH || y >= VGA_HEIGHT) return;

    uint32_t offset = y * VGA_WIDTH + x;
    VGA_MEMORY_ADDR[offset] = color;
}

/**
 * @brief Gets the color index of a single pixel in Mode 13h.
 * @param x X coordinate (0-319).
 * @param y Y coordinate (0-199).
 * @return The 8-bit color index, or 0 if out of bounds.
 */
uint8_t vga_get_pixel(uint16_t x, uint16_t y) {
    if (x >= VGA_WIDTH || y >= VGA_HEIGHT) return 0;

    uint32_t offset = y * VGA_WIDTH + x;
    return VGA_MEMORY_ADDR[offset];
}

/**
 * @brief Sets a color in the VGA palette.
 */
void vga_set_palette_color() {
    // 216 COLORCUBE PALETTE
    // out(VGA_PALETTE_WRITE_ADDR, 16);

    // for (int r = 0; r < 6; r++) {
    //     for (int g = 0; g < 6; g++) {
    //         for (int b = 0; b < 6; b++) {
    //             uint8_t red   = (r * 63) / 5;
    //             uint8_t green = (g * 63) / 5;
    //             uint8_t blue  = (b * 63) / 5;

    //             out(VGA_PALETTE_DATA, red);
    //             out(VGA_PALETTE_DATA, green);
    //             out(VGA_PALETTE_DATA, blue);
    //         }
    //     }
    // }

    // GRAYSCALE PALETTE
    // out(VGA_PALETTE_WRITE_ADDR, 0);
    
    // for (int i = 0; i < 256; i++) {
    //     uint8_t gray = i / 4;
        
    //     out(VGA_PALETTE_DATA, gray);
    //     out(VGA_PALETTE_DATA, gray);
    //     out(VGA_PALETTE_DATA, gray);
    // }

    // DOOM PALETTE
    uint8_t doom_palette[256][3] = {
        {0, 0, 0},
        {31, 23, 11},
        {23, 15, 7},
        {75, 75, 75},
        {255, 255, 255},
        {27, 27, 27},
        {19, 19, 19},
        {11, 11, 11},
        {7, 7, 7},
        {47, 55, 31},
        {35, 43, 15},
        {23, 31, 7},
        {15, 23, 0},
        {79, 59, 43},
        {71, 51, 35},
        {63, 43, 27},
        {255, 183, 183},
        {247, 171, 171},
        {243, 163, 163},
        {235, 151, 151},
        {231, 143, 143},
        {223, 135, 135},
        {219, 123, 123},
        {211, 115, 115},
        {203, 107, 107},
        {199, 99, 99},
        {191, 91, 91},
        {187, 87, 87},
        {179, 79, 79},
        {175, 71, 71},
        {167, 63, 63},
        {163, 59, 59},
        {155, 51, 51},
        {151, 47, 47},
        {143, 43, 43},
        {139, 35, 35},
        {131, 31, 31},
        {127, 27, 27},
        {119, 23, 23},
        {115, 19, 19},
        {107, 15, 15},
        {103, 11, 11},
        {95, 7, 7},
        {91, 7, 7},
        {83, 7, 7},
        {79, 0, 0},
        {71, 0, 0},
        {67, 0, 0},
        {255, 235, 223},
        {255, 227, 211},
        {255, 219, 199},
        {255, 211, 187},
        {255, 207, 179},
        {255, 199, 167},
        {255, 191, 155},
        {255, 187, 147},
        {255, 179, 131},
        {247, 171, 123},
        {239, 163, 115},
        {231, 155, 107},
        {223, 147, 99},
        {215, 139, 91},
        {207, 131, 83},
        {203, 127, 79},
        {191, 123, 75},
        {179, 115, 71},
        {171, 111, 67},
        {163, 107, 63},
        {155, 99, 59},
        {143, 95, 55},
        {135, 87, 51},
        {127, 83, 47},
        {119, 79, 43},
        {107, 71, 39},
        {95, 67, 35},
        {83, 63, 31},
        {75, 55, 27},
        {63, 47, 23},
        {51, 43, 19},
        {43, 35, 15},
        {239, 239, 239},
        {231, 231, 231},
        {223, 223, 223},
        {219, 219, 219},
        {211, 211, 211},
        {203, 203, 203},
        {199, 199, 199},
        {191, 191, 191},
        {183, 183, 183},
        {179, 179, 179},
        {171, 171, 171},
        {167, 167, 167},
        {159, 159, 159},
        {151, 151, 151},
        {147, 147, 147},
        {139, 139, 139},
        {131, 131, 131},
        {127, 127, 127},
        {119, 119, 119},
        {111, 111, 111},
        {107, 107, 107},
        {99, 99, 99},
        {91, 91, 91},
        {87, 87, 87},
        {79, 79, 79},
        {71, 71, 71},
        {67, 67, 67},
        {59, 59, 59},
        {55, 55, 55},
        {47, 47, 47},
        {39, 39, 39},
        {35, 35, 35},
        {119, 255, 111},
        {111, 239, 103},
        {103, 223, 95},
        {95, 207, 87},
        {91, 191, 79},
        {83, 175, 71},
        {75, 159, 63},
        {67, 147, 55},
        {63, 131, 47},
        {55, 115, 43},
        {47, 99, 35},
        {39, 83, 27},
        {31, 67, 23},
        {23, 51, 15},
        {19, 35, 11},
        {11, 23, 7},
        {191, 167, 143},
        {183, 159, 135},
        {175, 151, 127},
        {167, 143, 119},
        {159, 135, 111},
        {155, 127, 107},
        {147, 123, 99},
        {139, 115, 91},
        {131, 107, 87},
        {123, 99, 79},
        {119, 95, 75},
        {111, 87, 67},
        {103, 83, 63},
        {95, 75, 55},
        {87, 67, 51},
        {83, 63, 47},
        {159, 131, 99},
        {143, 119, 83},
        {131, 107, 75},
        {119, 95, 63},
        {103, 83, 51},
        {91, 71, 43},
        {79, 59, 35},
        {67, 51, 27},
        {123, 127, 99},
        {111, 115, 87},
        {103, 107, 79},
        {91, 99, 71},
        {83, 87, 59},
        {71, 79, 51},
        {63, 71, 43},
        {55, 63, 39},
        {255, 255, 115},
        {235, 219, 87},
        {215, 187, 67},
        {195, 155, 47},
        {175, 123, 31},
        {155, 91, 19},
        {135, 67, 7},
        {115, 43, 0},
        {255, 219, 219},
        {255, 187, 187},
        {255, 155, 155},
        {255, 123, 123},
        {255, 95, 95},
        {255, 63, 63},
        {255, 31, 31},
        {255, 0, 0},
        {239, 0, 0},
        {227, 0, 0},
        {215, 0, 0},
        {203, 0, 0},
        {191, 0, 0},
        {179, 0, 0},
        {167, 0, 0},
        {155, 0, 0},
        {139, 0, 0},
        {127, 0, 0},
        {115, 0, 0},
        {103, 0, 0},
        {91, 0, 0},
        {231, 231, 255},
        {199, 199, 255},
        {171, 171, 255},
        {143, 143, 255},
        {115, 115, 255},
        {83, 83, 255},
        {55, 55, 255},
        {27, 27, 255},
        {0, 0, 255},
        {0, 0, 227},
        {0, 0, 203},
        {0, 0, 179},
        {0, 0, 155},
        {0, 0, 131},
        {0, 0, 107},
        {0, 0, 83},
        {255, 235, 219},
        {255, 215, 187},
        {255, 199, 155},
        {255, 179, 123},
        {255, 163, 91},
        {255, 143, 59},
        {255, 127, 27},
        {243, 115, 23},
        {235, 111, 15},
        {223, 103, 15},
        {215, 95, 11},
        {203, 87, 7},
        {195, 79, 0},
        {183, 71, 0},
        {175, 67, 0},
        {255, 255, 215},
        {255, 255, 179},
        {255, 255, 143},
        {255, 255, 107},
        {255, 255, 71},
        {255, 255, 35},
        {255, 255, 0},
        {167, 63, 0},
        {159, 55, 0},
        {147, 47, 0},
        {135, 35, 0},
        {79, 59, 39},
        {67, 47, 27},
        {55, 35, 19},
        {47, 27, 11},
        {0, 0, 71},
        {0, 0, 59},
        {0, 0, 47},
        {0, 0, 35},
        {0, 0, 23},
        {0, 0, 11},
        {255, 159, 67},
        {255, 231, 75},
        {255, 123, 255},
        {255, 0, 255},
        {207, 0, 207},
        {159, 0, 155},
        {111, 0, 107},
        {167, 107, 107},
    };
    out(VGA_PALETTE_WRITE_ADDR, 0);
    
    for (int i = 0; i < 256; i++) {
        out(VGA_PALETTE_DATA, (doom_palette[i][0] * 63) / 255); 
        out(VGA_PALETTE_DATA, (doom_palette[i][1] * 63) / 255); 
        out(VGA_PALETTE_DATA, (doom_palette[i][2] * 63) / 255); 
    }
}