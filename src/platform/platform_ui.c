/* platform_ui.c - M7 pixel UI layer (Emberlight Low-Poly).
 *
 * Contract: specs/007-visual-identity-pass/contracts/platform-interface.md §3.
 * One 2D vertex format (POS + CLR0 + TEX0) for the whole pass: solid rects
 * use the 1x1 white texture, text uses the baked 5x7 font atlas, the
 * vignette is one full-screen alpha-blended quad. Degrades to nothing when
 * the atlas is unavailable; the renderer then uses its primitive rect path
 * (FR-061). No heap, no runtime texture creation.
 */
#include "platform_ui.h"

#include <gccore.h>

#include "pixel_font.h"
#include "platform_render.h"
#include "platform_textures.h"
#include "visual_theme.h"

static bool s_ready = false;

/* Font atlas geometry (baker convention, research D8): 16x6 cells of 8x8 px
 * in a 128x48 atlas; each glyph occupies the 5x7 top-left of its cell.
 * GRRLIB_SetTexture loads with GX_NEAREST min/mag (verified by disassembly),
 * so texel-boundary UVs sample pixel-perfect. */
#define UI_FONT_ATLAS_W 128
#define UI_FONT_ATLAS_H 48
#define UI_TEXT_TRACKING 1u /* fixed 1 px tracking (contract §3) */

/* Currently bound texture inside the 2D pass; avoids re-uploading the font
 * atlas for every text() call. Reset by platform_ui_begin(); the 3D pass
 * binds through platform_textures_bind() directly and never touches this. */
static PlatformTexture s_bound = PLATFORM_TEX_COUNT;

static void ensure_bound(PlatformTexture tex)
{
    if (s_bound != tex) {
        platform_textures_bind(tex, false);
        s_bound = tex;
    }
}

bool platform_ui_init(void)
{
    s_ready = platform_textures_ready();
    s_bound = PLATFORM_TEX_COUNT;
    return s_ready;
}

bool platform_ui_ready(void)
{
    return s_ready;
}

void platform_ui_shutdown(void)
{
    s_ready = false;
    s_bound = PLATFORM_TEX_COUNT;
}

void platform_ui_begin(void)
{
    GRRLIB_2dMode();

    /* M7 2D vertex format (contract §3): POS(XYZ F32) + CLR0(RGBA8) +
     * TEX0(ST F32), one texgen, MODULATE. */
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GX_SetNumTexGens(1);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);

    s_bound = PLATFORM_TEX_COUNT;
    platform_textures_bind(PLATFORM_TEX_WHITE, false);
    s_bound = PLATFORM_TEX_WHITE;
}

void platform_ui_end(void)
{
    GX_SetVtxDesc(GX_VA_TEX0, GX_NONE);
    s_bound = PLATFORM_TEX_COUNT;
}

/* One textured quad; winding matches the M6 draw_rect_2d convention
 * (top-left, top-right, bottom-right, bottom-left). */
static void quad_uv(f32 x0, f32 y0, f32 x1, f32 y1, u32 color,
                    f32 u0, f32 v0, f32 u1, f32 v1)
{
    if (x1 <= x0 || y1 <= y0)
        return;
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4u);
    GX_Position3f32(x0, y0, 0.0f);
    GX_Color1u32(color);
    GX_TexCoord2f32(u0, v0);
    GX_Position3f32(x1, y0, 0.0f);
    GX_Color1u32(color);
    GX_TexCoord2f32(u1, v0);
    GX_Position3f32(x1, y1, 0.0f);
    GX_Color1u32(color);
    GX_TexCoord2f32(u1, v1);
    GX_Position3f32(x0, y1, 0.0f);
    GX_Color1u32(color);
    GX_TexCoord2f32(u0, v1);
    GX_End();
}

/* Solid rectangle from the 1x1 white texture (UVs span the single texel). */
static void quad_solid(f32 x, f32 y, f32 w, f32 h, u32 color)
{
    quad_uv(x, y, x + w, y + h, color, 0.0f, 0.0f, 1.0f, 1.0f);
}

/* One 5x7 glyph from its atlas cell, scaled by `scale`. */
static void glyph_quad(int x, int y, u32 scale, u32 color, u32 glyph_index)
{
    u32 cell_x = (glyph_index % PIXEL_FONT_ATLAS_COLS) * PIXEL_FONT_CELL_W;
    u32 cell_y = (glyph_index / PIXEL_FONT_ATLAS_COLS) * PIXEL_FONT_CELL_H;
    f32 u0 = (f32)cell_x / (f32)UI_FONT_ATLAS_W;
    f32 v0 = (f32)cell_y / (f32)UI_FONT_ATLAS_H;
    f32 u1 = (f32)(cell_x + PIXEL_FONT_GLYPH_W) / (f32)UI_FONT_ATLAS_W;
    f32 v1 = (f32)(cell_y + PIXEL_FONT_GLYPH_H) / (f32)UI_FONT_ATLAS_H;
    f32 x1 = (f32)x + (f32)(PIXEL_FONT_GLYPH_W * (int)scale);
    f32 y1 = (f32)y + (f32)(PIXEL_FONT_GLYPH_H * (int)scale);

    quad_uv((f32)x, (f32)y, x1, y1, color, u0, v0, u1, v1);
}

void platform_ui_text(int x, int y, const char *text, u32 scale, u32 color)
{
    u32 i;

    if (!s_ready || text == NULL || scale == 0u)
        return;

    ensure_bound(PLATFORM_TEX_FONT);
    for (i = 0u; text[i] != '\0'; i++) {
        u32 gi = pixel_font_glyph_index(text[i]);
        glyph_quad(x, y, scale, color, gi);
        x += (int)pixel_font_advance(scale, UI_TEXT_TRACKING);
    }
}

u32 platform_ui_text_width(const char *text, u32 scale)
{
    /* Pure core metric; safe (and useful for centering) even when the
     * textured path is unavailable. */
    return pixel_font_text_width(text, scale, UI_TEXT_TRACKING);
}

void platform_ui_panel(int x, int y, int w, int h, u32 fill, u32 border)
{
    if (!s_ready || w <= 0 || h <= 0)
        return;

    ensure_bound(PLATFORM_TEX_WHITE);
    quad_solid((f32)x, (f32)y, (f32)w, (f32)h, fill);

    /* 1-pixel border: full-width top/bottom, inset left/right. */
    quad_solid((f32)x, (f32)y, (f32)w, 1.0f, border);
    quad_solid((f32)x, (f32)y + (f32)h - 1.0f, (f32)w, 1.0f, border);
    quad_solid((f32)x, (f32)y + 1.0f, 1.0f, (f32)h - 2.0f, border);
    quad_solid((f32)x + (f32)w - 1.0f, (f32)y + 1.0f, 1.0f, (f32)h - 2.0f,
               border);
}

void platform_ui_solid_rect(int x, int y, int w, int h, u32 color)
{
    if (!s_ready || w <= 0 || h <= 0)
        return;

    ensure_bound(PLATFORM_TEX_WHITE);
    quad_solid((f32)x, (f32)y, (f32)w, (f32)h, color);
}

/* M9 shared ember-lit skin: dark panel fill, warm edge (UI_ACCENT when
 * selected, UI_PANEL_EDGE otherwise), 2 px inner top accent strip and small
 * bottom-corner ticks drawn as solid white-texture quads in the same pass. */
void platform_ui_ember_panel(int x, int y, int w, int h, bool selected)
{
    u32 panel;
    u32 edge;
    u32 accent;
    u32 line;

    if (!s_ready || w <= 0 || h <= 0)
        return;

    panel = visual_color(VISUAL_ROLE_UI_PANEL);
    edge = visual_color(VISUAL_ROLE_UI_PANEL_EDGE);
    accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    line = selected ? accent : edge;

    platform_ui_panel(x, y, w, h, panel, line);

    if (w > 10 && h > 8) {
        ensure_bound(PLATFORM_TEX_WHITE);
        quad_solid((f32)(x + 2), (f32)(y + 1), (f32)(w - 4), 2.0f, line);
        quad_solid((f32)(x + 2), (f32)(y + h - 3), 6.0f, 2.0f, line);
        quad_solid((f32)(x + w - 8), (f32)(y + h - 3), 6.0f, 2.0f, line);
    }
}

void platform_ui_bar(int x, int y, int w, int h, f32 t, u32 track, u32 fill)
{
    if (!s_ready || w <= 0 || h <= 0)
        return;

    if (t < 0.0f)
        t = 0.0f;
    else if (t > 1.0f)
        t = 1.0f;

    ensure_bound(PLATFORM_TEX_WHITE);
    quad_solid((f32)x, (f32)y, (f32)w, (f32)h, track);
    if (t > 0.0f)
        quad_solid((f32)x, (f32)y, (f32)w * t, (f32)h, fill);
}

void platform_ui_compass(int cx, int cy, int size, VisualCompass compass)
{
    u32 base_color;
    u32 color;
    f32 inten;
    f32 tip_x, tip_y;
    f32 base_x, base_y;
    f32 perp_x, perp_z;
    f32 left_x, left_y;
    f32 right_x, right_y;

    if (!s_ready || size <= 0 || compass.visible == 0u)
        return;

    /* UI_ACCENT scaled by intensity; alpha preserved (contract §3). */
    base_color = visual_color(VISUAL_ROLE_UI_ACCENT);
    inten = compass.intensity;
    if (inten < 0.0f)
        inten = 0.0f;
    else if (inten > 1.0f)
        inten = 1.0f;
    color = ((u32)((f32)((base_color >> 24) & 0xFFu) * inten) << 24) |
            ((u32)((f32)((base_color >> 16) & 0xFFu) * inten) << 16) |
            ((u32)((f32)((base_color >> 8) & 0xFFu) * inten) << 8) |
            (base_color & 0xFFu);

    tip_x = (f32)cx + compass.dir_x * (f32)size;
    tip_y = (f32)cy + compass.dir_z * (f32)size;
    base_x = (f32)cx - compass.dir_x * (f32)size * 0.5f;
    base_y = (f32)cy - compass.dir_z * (f32)size * 0.5f;
    perp_x = -compass.dir_z;
    perp_z = compass.dir_x;
    left_x = base_x + perp_x * (f32)size * 0.5f;
    left_y = base_y + perp_z * (f32)size * 0.5f;
    right_x = base_x - perp_x * (f32)size * 0.5f;
    right_y = base_y - perp_z * (f32)size * 0.5f;

    ensure_bound(PLATFORM_TEX_WHITE);
    GX_Begin(GX_TRIANGLES, GX_VTXFMT0, 3u);
    GX_Position3f32(tip_x, tip_y, 0.0f);
    GX_Color1u32(color);
    GX_TexCoord2f32(0.0f, 0.0f);
    GX_Position3f32(left_x, left_y, 0.0f);
    GX_Color1u32(color);
    GX_TexCoord2f32(0.0f, 0.0f);
    GX_Position3f32(right_x, right_y, 0.0f);
    GX_Color1u32(color);
    GX_TexCoord2f32(0.0f, 0.0f);
    GX_End();
}

void platform_ui_vignette(void)
{
    if (!s_ready)
        return;

    /* One full-screen quad; 2D blend (SRCALPHA/INVSRCALPHA, set by
     * GRRLIB_2dMode) darkens the edges through the texture alpha. */
    ensure_bound(PLATFORM_TEX_VIGNETTE);
    quad_uv(0.0f, 0.0f, (f32)PLATFORM_SCREEN_W, (f32)PLATFORM_SCREEN_H,
            0xFFFFFFFFu, 0.0f, 0.0f, 1.0f, 1.0f);
}