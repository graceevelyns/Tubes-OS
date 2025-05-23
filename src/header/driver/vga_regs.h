#ifndef _VGA_REGS_H
#define _VGA_REGS_H

#include <stdint.h>

// --- Port I/O VGA ---
// Miscellaneous
#define VGA_MISC_WRITE          0x3C2
#define VGA_MISC_READ           0x3CC
// Sequencer (SEQ)
#define VGA_SEQ_INDEX           0x3C4
#define VGA_SEQ_DATA            0x3C5
// Cathode Ray Tube Controller (CRTC)
#define VGA_CRTC_INDEX          0x3D4 
#define VGA_CRTC_DATA           0x3D5 
// Graphics Controller (GC)
#define VGA_GC_INDEX            0x3CE
#define VGA_GC_DATA             0x3CF
// Attribute Controller (AC)
#define VGA_AC_INDEX            0x3C0
#define VGA_AC_WRITE            0x3C0
#define VGA_AC_READ             0x3C1
// Input Status Register 1
#define VGA_INSTAT_READ         0x3DA

// --- VGA Constants ---
#define VGA_WIDTH            320
#define VGA_HEIGHT           200
#define VGA_BPP              8
// #define VGA_MEMORY_ADDR      ((uint8_t*)0xA0000 + 0xC0000000)
#define VGA_MEMORY_ADDR      ((uint8_t*)0xA0000)
#define VGA_MEMORY_SIZE      (VGA_WIDTH * VGA_HEIGHT)

// --- Port Palette ---
#define VGA_PALETTE_MASK        0x3C6
#define VGA_PALETTE_READ_ADDR   0x3C7
#define VGA_PALETTE_WRITE_ADDR  0x3C8
#define VGA_PALETTE_DATA        0x3C9

#endif