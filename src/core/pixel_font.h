/* pixel_font.h — original 5×7 bitmap glyph table and text metrics (M7,
 * contracts/core-api.md §4, research D8).
 *
 * Hardware-free core: standard C11 only, no heap, no mutable globals.
 */
#ifndef NF_CORE_PIXEL_FONT_H
#define NF_CORE_PIXEL_FONT_H

#include "core_types.h"

#define PIXEL_FONT_GLYPH_W 5
#define PIXEL_FONT_GLYPH_H 7
#define PIXEL_FONT_FIRST 0x20
#define PIXEL_FONT_LAST 0x7E
#define PIXEL_FONT_GLYPH_COUNT 95
#define PIXEL_FONT_CELL_W 8
#define PIXEL_FONT_CELL_H 8
#define PIXEL_FONT_ATLAS_COLS 16
#define PIXEL_FONT_ATLAS_ROWS 6

/* Returns 7 bytes (one per row); bits 0..4 are the five columns, bit 4 =
 * leftmost. Unknown/control chars map to the '?' glyph. Never NULL. */
const u8 *pixel_font_glyph(char c);

/* 0..94; printable ASCII maps to c - 0x20, otherwise '?' index (31). */
u32 pixel_font_glyph_index(char c);

/* (5 + min(tracking, 8)) * scale; scale 0 -> 0. */
u32 pixel_font_advance(u32 scale, u32 tracking);

/* Sum of advances minus one trailing tracking*scale. NULL/empty -> 0. */
u32 pixel_font_text_width(const char *text, u32 scale, u32 tracking);

/* 7 * scale. */
u32 pixel_font_text_height(u32 scale);

#endif /* NF_CORE_PIXEL_FONT_H */
