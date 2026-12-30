/* visual_theme.c — fixed Emberlight palette + integer colour helpers (M7). */
#include "visual_theme.h"

static const VisualPalette k_palette = {{
    0x06090FFF, /* NIGHT_VOID        */
    0x0B1018FF, /* GROUND_SHADOW     */
    0x1B2430FF, /* AMBIENT_NIGHT     */
    0x7A3E1FFF, /* FIRELIT_GROUND    */
    0xFF7A2FFF, /* FIRE_ORANGE       */
    0xFFB347FF, /* FIRE_AMBER        */
    0xFFE08AFF, /* FIRE_CORE         */
    0x6B4226FF, /* WOOD              */
    0x3B2416FF, /* WOOD_DARK         */
    0x4A4F55FF, /* STONE             */
    0xE7834FFF, /* PLAYER            */
    0x090A12FF, /* ENEMY_BODY        */
    0xFF5A2AFF, /* ENEMY_EYES        */
    0xF2E6C8FF, /* UI_CREAM          */
    0xE7834FFF, /* UI_ACCENT         */
    0x0B1018D9, /* UI_PANEL           */
    0x1B2430FF, /* UI_TRACK           */
    0xD96B2BFF, /* HERO_PARKA         */
    0xE8B56AFF, /* HERO_COLLAR        */
    0x4B4B33FF, /* HERO_TROUSER       */
    0x2B1D14FF, /* HERO_BOOT          */
    0x6E4B2AFF, /* HERO_PACK          */
    0xC9B48CFF, /* HERO_BEDROLL       */
    0xC98F6BFF, /* HERO_SKIN          */
    0x7E3A1CFF, /* HERO_CAP           */
    0x2A2E3AFF, /* ENEMY_STONE        */
    0x161A24FF, /* ENEMY_STONE_DARK   */
    0x244230FF, /* PINE_LIGHT         */
    0x132A20FF, /* PINE_DARK          */
    0x33241AFF, /* BARK               */
    0x1E1B1DFF, /* ASH                */
    0x6B707AFF, /* SMOKE              */
    0x0E1A20FF, /* FOREST_RIDGE       */
    0x1C3A2AFF, /* UNDERSTORY         */
    0xE9D3A1FF, /* PICKUP_CUE         */
    0x8C4A28FF  /* UI_PANEL_EDGE      */
}};

const VisualPalette *visual_palette(void) {
    return &k_palette;
}

u32 visual_color(VisualRole role) {
    if ((int)role < 0 || role >= VISUAL_ROLE_COUNT)
        return k_palette.rgba[VISUAL_ROLE_NIGHT_VOID];
    return k_palette.rgba[(u32)role];
}

static u32 mix_channel(u32 a, u32 b, u32 t) {
    s32 av = (s32)a;
    s32 bv = (s32)b;
    s32 v = av + (bv - av) * (s32)t / 255;
    if (v < 0)
        v = 0;
    else if (v > 255)
        v = 255;
    return (u32)v;
}

u32 visual_mix_rgba(u32 a, u32 b, u32 t_q8) {
    if (t_q8 > 255u)
        t_q8 = 255u;
    if (t_q8 == 0u)
        return a;
    if (t_q8 == 255u)
        return b;
    const u32 ar = (a >> 24) & 0xFFu;
    const u32 ag = (a >> 16) & 0xFFu;
    const u32 ab = (a >> 8) & 0xFFu;
    const u32 aa = a & 0xFFu;
    const u32 br = (b >> 24) & 0xFFu;
    const u32 bg = (b >> 16) & 0xFFu;
    const u32 bb = (b >> 8) & 0xFFu;
    const u32 ba = b & 0xFFu;
    const u32 r = mix_channel(ar, br, t_q8);
    const u32 g = mix_channel(ag, bg, t_q8);
    const u32 bl = mix_channel(ab, bb, t_q8);
    const u32 al = mix_channel(aa, ba, t_q8);
    return (r << 24) | (g << 16) | (bl << 8) | al;
}

static u32 scale_channel(u32 ch, u32 s) {
    u32 v = (ch * s) / 255u;
    if (v > 255u)
        v = 255u;
    return v;
}

u32 visual_scale_rgba(u32 rgba, u32 scale_q8) {
    if (scale_q8 > 255u)
        scale_q8 = 255u;
    if (scale_q8 == 255u)
        return rgba;
    const u32 r = scale_channel((rgba >> 24) & 0xFFu, scale_q8);
    const u32 g = scale_channel((rgba >> 16) & 0xFFu, scale_q8);
    const u32 b = scale_channel((rgba >> 8) & 0xFFu, scale_q8);
    const u32 a = scale_channel(rgba & 0xFFu, scale_q8);
    return (r << 24) | (g << 16) | (b << 8) | a;
}
