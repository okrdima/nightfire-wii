/* platform_textures.c - M7 static texture set (Emberlight Low-Poly).
 *
 * Contract: specs/007-visual-identity-pass/contracts/platform-interface.md §2.
 * Wraps the baked GX-tiled RGBA8 arrays from platform_textures_data.h in
 * static GRRLIB_texImg descriptors. No heap, no GRRLIB loaders, no runtime
 * texture creation; shutdown only clears the ready flag.
 */
#include "platform_textures.h"

#include <stdint.h>
#include <string.h>

#include <gccore.h>

#include "platform_textures_data.h"

/* Static descriptor table; filled by platform_textures_init(). */
static GRRLIB_texImg s_tex[PLATFORM_TEX_COUNT];
static bool s_ready = false;

/* Cast a baked const array to the non-const GRRLIB_texImg.data pointer.
 * The baker output lives in .rodata and is never written. */
#define NF_TEX_DATA(array) ((void *)(intptr_t)(array))

static void tex_desc_fill(GRRLIB_texImg *t, u32 w, u32 h, const void *data)
{
    memset(t, 0, sizeof(*t));
    t->w = w;
    t->h = h;
    t->format = GX_TF_RGBA8;
    t->handlex = 0;
    t->handley = 0;
    t->offsetx = 0;
    t->offsety = 0;
    t->tiledtex = false;
    t->tilew = w;
    t->tileh = h;
    t->nbtilew = 1;
    t->nbtileh = 1;
    t->tilestart = 0;
    t->ofnormaltexx = 0.0f;
    t->ofnormaltexy = 0.0f;
    t->data = (void *)data;
}

/* GX_TF_RGBA8 stores 4x4 tiles of 64 bytes each; non-multiple-of-four
 * dimensions (the 1x1 white texel) are padded up to a full tile. */
static bool tex_bytes_ok(u32 w, u32 h, u32 bytes)
{
    const u32 tiles = ((w + 3u) / 4u) * ((h + 3u) / 4u);
    return tiles * 64u == bytes;
}

bool platform_textures_init(void)
{
    /* Expected byte counts: RGBA8, GX-tiled, power-of-two sizes. */
    if (!tex_bytes_ok(PLATFORM_TEX_WHITE_W, PLATFORM_TEX_WHITE_H,
                      platform_tex_white_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_GROUND_W, PLATFORM_TEX_GROUND_H,
                      platform_tex_ground_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_GROUND_ALT_W, PLATFORM_TEX_GROUND_ALT_H,
                      platform_tex_ground_alt_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_WOOD_W, PLATFORM_TEX_WOOD_H,
                      platform_tex_wood_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_WOOD_DARK_W, PLATFORM_TEX_WOOD_DARK_H,
                      platform_tex_wood_dark_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_STONE_W, PLATFORM_TEX_STONE_H,
                      platform_tex_stone_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_CLOTH_W, PLATFORM_TEX_CLOTH_H,
                      platform_tex_cloth_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_ENEMY_W, PLATFORM_TEX_ENEMY_H,
                      platform_tex_enemy_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_GLOW_W, PLATFORM_TEX_GLOW_H,
                      platform_tex_glow_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_VIGNETTE_W, PLATFORM_TEX_VIGNETTE_H,
                      platform_tex_vignette_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_FONT_W, PLATFORM_TEX_FONT_H,
                      platform_tex_font_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_PARKA_W, PLATFORM_TEX_PARKA_H,
                      platform_tex_parka_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_TROUSER_W, PLATFORM_TEX_TROUSER_H,
                      platform_tex_trouser_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_PACK_W, PLATFORM_TEX_PACK_H,
                      platform_tex_pack_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_GOLEM_W, PLATFORM_TEX_GOLEM_H,
                      platform_tex_golem_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_BARK_W, PLATFORM_TEX_BARK_H,
                      platform_tex_bark_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_PINE_W, PLATFORM_TEX_PINE_H,
                      platform_tex_pine_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_ASH_W, PLATFORM_TEX_ASH_H,
                      platform_tex_ash_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_FLAME_W, PLATFORM_TEX_FLAME_H,
                      platform_tex_flame_BYTES) ||
        !tex_bytes_ok(PLATFORM_TEX_SMOKE_W, PLATFORM_TEX_SMOKE_H,
                      platform_tex_smoke_BYTES)) {
        return false;
    }

    tex_desc_fill(&s_tex[PLATFORM_TEX_WHITE], PLATFORM_TEX_WHITE_W, PLATFORM_TEX_WHITE_H,
                  NF_TEX_DATA(platform_tex_white));
    tex_desc_fill(&s_tex[PLATFORM_TEX_GROUND], PLATFORM_TEX_GROUND_W, PLATFORM_TEX_GROUND_H,
                  NF_TEX_DATA(platform_tex_ground));
    tex_desc_fill(&s_tex[PLATFORM_TEX_GROUND_ALT], PLATFORM_TEX_GROUND_ALT_W, PLATFORM_TEX_GROUND_ALT_H,
                  NF_TEX_DATA(platform_tex_ground_alt));
    tex_desc_fill(&s_tex[PLATFORM_TEX_WOOD], PLATFORM_TEX_WOOD_W, PLATFORM_TEX_WOOD_H,
                  NF_TEX_DATA(platform_tex_wood));
    tex_desc_fill(&s_tex[PLATFORM_TEX_WOOD_DARK], PLATFORM_TEX_WOOD_DARK_W, PLATFORM_TEX_WOOD_DARK_H,
                  NF_TEX_DATA(platform_tex_wood_dark));
    tex_desc_fill(&s_tex[PLATFORM_TEX_STONE], PLATFORM_TEX_STONE_W, PLATFORM_TEX_STONE_H,
                  NF_TEX_DATA(platform_tex_stone));
    tex_desc_fill(&s_tex[PLATFORM_TEX_CLOTH], PLATFORM_TEX_CLOTH_W, PLATFORM_TEX_CLOTH_H,
                  NF_TEX_DATA(platform_tex_cloth));
    tex_desc_fill(&s_tex[PLATFORM_TEX_ENEMY], PLATFORM_TEX_ENEMY_W, PLATFORM_TEX_ENEMY_H,
                  NF_TEX_DATA(platform_tex_enemy));
    tex_desc_fill(&s_tex[PLATFORM_TEX_GLOW], PLATFORM_TEX_GLOW_W, PLATFORM_TEX_GLOW_H,
                  NF_TEX_DATA(platform_tex_glow));
    tex_desc_fill(&s_tex[PLATFORM_TEX_VIGNETTE], PLATFORM_TEX_VIGNETTE_W, PLATFORM_TEX_VIGNETTE_H,
                  NF_TEX_DATA(platform_tex_vignette));
    tex_desc_fill(&s_tex[PLATFORM_TEX_FONT], PLATFORM_TEX_FONT_W, PLATFORM_TEX_FONT_H,
                  NF_TEX_DATA(platform_tex_font));
    tex_desc_fill(&s_tex[PLATFORM_TEX_PARKA], PLATFORM_TEX_PARKA_W, PLATFORM_TEX_PARKA_H,
                  NF_TEX_DATA(platform_tex_parka));
    tex_desc_fill(&s_tex[PLATFORM_TEX_TROUSER], PLATFORM_TEX_TROUSER_W, PLATFORM_TEX_TROUSER_H,
                  NF_TEX_DATA(platform_tex_trouser));
    tex_desc_fill(&s_tex[PLATFORM_TEX_PACK], PLATFORM_TEX_PACK_W, PLATFORM_TEX_PACK_H,
                  NF_TEX_DATA(platform_tex_pack));
    tex_desc_fill(&s_tex[PLATFORM_TEX_GOLEM], PLATFORM_TEX_GOLEM_W, PLATFORM_TEX_GOLEM_H,
                  NF_TEX_DATA(platform_tex_golem));
    tex_desc_fill(&s_tex[PLATFORM_TEX_BARK], PLATFORM_TEX_BARK_W, PLATFORM_TEX_BARK_H,
                  NF_TEX_DATA(platform_tex_bark));
    tex_desc_fill(&s_tex[PLATFORM_TEX_PINE], PLATFORM_TEX_PINE_W, PLATFORM_TEX_PINE_H,
                  NF_TEX_DATA(platform_tex_pine));
    tex_desc_fill(&s_tex[PLATFORM_TEX_ASH], PLATFORM_TEX_ASH_W, PLATFORM_TEX_ASH_H,
                  NF_TEX_DATA(platform_tex_ash));
    tex_desc_fill(&s_tex[PLATFORM_TEX_FLAME], PLATFORM_TEX_FLAME_W, PLATFORM_TEX_FLAME_H,
                  NF_TEX_DATA(platform_tex_flame));
    tex_desc_fill(&s_tex[PLATFORM_TEX_SMOKE], PLATFORM_TEX_SMOKE_W, PLATFORM_TEX_SMOKE_H,
                  NF_TEX_DATA(platform_tex_smoke));

    s_ready = true;
    return true;
}

bool platform_textures_ready(void)
{
    return s_ready;
}

void platform_textures_shutdown(void)
{
    s_ready = false;
}

/* Re-install the M7 TEV/texgen state (research D7) that GRRLIB_SetTexture
 * clobbers (it forces TEVOP to PASSTHROUGH). Attribute descriptors are owned
 * by the active pass (3D: platform_render step 3; 2D: platform_ui_begin), so
 * they are deliberately untouched here. */
static void tev_state_reinstall(void)
{
    GX_SetNumTexGens(1);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
}

void platform_textures_bind(PlatformTexture tex, bool rep)
{
    if (!s_ready || tex >= PLATFORM_TEX_COUNT) {
        return;
    }
    GRRLIB_SetTexture(&s_tex[tex], rep);
    tev_state_reinstall();
}

const GRRLIB_texImg *platform_textures_font_atlas(void)
{
    if (!s_ready) {
        return NULL;
    }
    return &s_tex[PLATFORM_TEX_FONT];
}