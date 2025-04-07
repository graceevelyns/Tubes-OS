// (c) 2009, 2010 Lutz Sammer, License: AGPLv3

	/// bitmap font structure
struct bitmap_font {
	unsigned char Width;		///< max. character width
	unsigned char Height;		///< character height
	unsigned short Chars;		///< number of characters in font
	const unsigned char *Widths;	///< width of each character
	const unsigned short *Index;	///< encoding to character index
	const unsigned char *Bitmap;	///< bitmap of all characters
};

extern const struct bitmap_font font;

	/// @{ defines to have human readable font files
	#define _____ 0x00 // 00000000
	#define ____X 0x08 // 00001000
	#define ___X_ 0x10 // 00010000
	#define ___XX 0x18 // 00011000
	#define __X__ 0x20 // 00100000
	#define __X_X 0x28 // 00101000
	#define __XX_ 0x30 // 00110000
	#define __XXX 0x38 // 00111000
	#define _X___ 0x40 // 01000000
	#define _X__X 0x48 // 01001000
	#define _X_X_ 0x50 // 01010000
	#define _X_XX 0x58 // 01011000
	#define _XX__ 0x60 // 01100000
	#define _XX_X 0x68 // 01101000
	#define _XXX_ 0x70 // 01110000
	#define _XXXX 0x78 // 01111000
	#define X____ 0x80 // 10000000
	#define X___X 0x88 // 10001000
	#define X__X_ 0x90 // 10010000
	#define X__XX 0x98 // 10011000
	#define X_X__ 0xA0 // 10100000
	#define X_X_X 0xA8 // 10101000
	#define X_XX_ 0xB0 // 10110000
	#define X_XXX 0xB8 // 10111000
	#define XX___ 0xC0 // 11000000
	#define XX__X 0xC8 // 11001000
	#define XX_X_ 0xD0 // 11010000
	#define XX_XX 0xD8 // 11011000
	#define XXX__ 0xE0 // 11100000
	#define XXX_X 0xE8 // 11101000
	#define XXXX_ 0xF0 // 11110000
	#define XXXXX 0xF8 // 11111000
	/// @}
