/* platform_ui.h - M7 pixel UI layer (Emberlight Low-Poly).
 *
 * Contract: specs/007-visual-identity-pass/contracts/platform-interface.md §3.
 * All primitives are textured quads in one 2D vertex format (POS + CLR0 +
 * TEX0); solid rects use the 1x1 white texture, text uses the baked font
 * atlas. Degrades gracefully when the texture path is unavailable (FR-061).
 */
#ifndef NF_PLATFORM_UI_H
#define NF_PLATFORM_UI_H

#include <stdbool.h>

#include "core_types.h"
#include "visual_motion.h"

bool platform_ui_init(void);
bool platform_ui_ready(void);
void platform_ui_shutdown(void);

/* Begin/end the 2D textured-quad pass. begin() calls GRRLIB_2dMode() and
 * installs the M7 2D vertex format (POS + CLR0 + TEX0). */
void platform_ui_begin(void);
void platform_ui_end(void);

void platform_ui_text(int x, int y, const char *text, u32 scale, u32 color);
u32  platform_ui_text_width(const char *text, u32 scale);

void platform_ui_panel(int x, int y, int w, int h, u32 fill, u32 border);
/* M9 ember-lit skin helpers (same 2D pass): a solid quad and a shared
 * panel fill/edge/strip treatment. Signatures/behavior of the M7 primitives
 * above are unchanged. */
void platform_ui_solid_rect(int x, int y, int w, int h, u32 color);
void platform_ui_ember_panel(int x, int y, int w, int h, bool selected);
void platform_ui_bar(int x, int y, int w, int h, f32 t, u32 track, u32 fill);
void platform_ui_compass(int cx, int cy, int size, VisualCompass compass);
void platform_ui_vignette(void);

#endif /* NF_PLATFORM_UI_H */