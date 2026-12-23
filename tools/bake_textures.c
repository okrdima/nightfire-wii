/* tools/bake_textures.c — host-only offline texture baker for M7.
 *
 * Generates original procedural RGBA8 textures in GX 4x4 tiled layout and
 * emits src/platform/platform_textures_data.h on stdout. No external files,
 * no downloads. The font atlas is built from src/core/pixel_font.c so the
 * runtime glyph table and the baked atlas cannot diverge.
 *
 * Build/run via `make textures`.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pixel_font.h"

typedef uint8_t u8;
typedef uint32_t u32;

/* ---- GX RGBA8 4x4 tiler ------------------------------------------------ */
/* One 4x4 tile is 64 bytes: 32 bytes of [A,R] pairs (rows 0..3), then
 * 32 bytes of [G,B] pairs for the same pixels. Row-major tiles. */
static u32 gx_rgba8_size(int w, int h) {
    const u32 tx = ((u32)w + 3u) / 4u;
    const u32 ty = ((u32)h + 3u) / 4u;
    return tx * ty * 64u;
}

static void tile_rgba8(const u8 *rgba, int w, int h, u8 *out) {
    const int tx_count = (w + 3) / 4;
    const int ty_count = (h + 3) / 4;
    memset(out, 0, gx_rgba8_size(w, h));
    for (int ty = 0; ty < ty_count; ty++) {
        for (int tx = 0; tx < tx_count; tx++) {
            u8 *tile = out + ((u32)(ty * tx_count + tx)) * 64u;
            for (int py = 0; py < 4; py++) {
                for (int px = 0; px < 4; px++) {
                    const int sx = tx * 4 + px;
                    const int sy = ty * 4 + py;
                    const int idx = (py * 4 + px) * 2;
                    if (sx >= w || sy >= h)
                        continue;
                    const u8 *p = &rgba[((u32)sy * (u32)w + (u32)sx) * 4u];
                    tile[idx + 0] = p[3];      /* A */
                    tile[idx + 1] = p[0];      /* R */
                    tile[32 + idx + 0] = p[1]; /* G */
                    tile[32 + idx + 1] = p[2]; /* B */
                }
            }
        }
    }
}

/* Independent decoder used only by the baker's self-check. */
static void untile_rgba8(const u8 *src, int w, int h, u8 *rgba) {
    const int tx_count = (w + 3) / 4;
    const int ty_count = (h + 3) / 4;
    memset(rgba, 0, (size_t)w * (size_t)h * 4u);
    for (int ty = 0; ty < ty_count; ty++) {
        for (int tx = 0; tx < tx_count; tx++) {
            const u8 *tile = src + ((u32)(ty * tx_count + tx)) * 64u;
            for (int py = 0; py < 4; py++) {
                for (int px = 0; px < 4; px++) {
                    const int sx = tx * 4 + px;
                    const int sy = ty * 4 + py;
                    const int idx = (py * 4 + px) * 2;
                    if (sx >= w || sy >= h)
                        continue;
                    u8 *p = &rgba[((u32)sy * (u32)w + (u32)sx) * 4u];
                    p[0] = tile[idx + 1];      /* R */
                    p[1] = tile[32 + idx + 0]; /* G */
                    p[2] = tile[32 + idx + 1]; /* B */
                    p[3] = tile[idx + 0];      /* A */
                }
            }
        }
    }
}

/* ---- deterministic noise ----------------------------------------------- */
static u32 hash32(u32 x) {
    x ^= x >> 16;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    return x;
}

static int jitter(int x, int y, u32 salt, int amp) {
    const u32 h = hash32(((u32)y << 16) ^ ((u32)x * 0x9E3779B9u) ^ salt);
    const int span = amp * 2 + 1;
    return (int)(h % (u32)span) - amp;
}

static u8 clamp_u8(int v) {
    if (v < 0)
        return 0u;
    if (255 < v)
        return 255u;
    return (u8)v;
}

static void set_px(u8 *rgba, int w, int x, int y, int r, int g, int b, int a) {
    u8 *p = &rgba[((u32)y * (u32)w + (u32)x) * 4u];
    p[0] = clamp_u8(r);
    p[1] = clamp_u8(g);
    p[2] = clamp_u8(b);
    p[3] = clamp_u8(a);
}

/* ---- procedural texture generators (all original) ---------------------- */

static void make_ground(u8 *rgba, u32 variant) {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int n = jitter(x, y, 0x100u + variant, 10);
            int r = 54 + n, g = 70 + n, b = 56 + n;
            /* sparse grass-blade / pebble pixels */
            const u32 h = hash32(((u32)y << 8) ^ (u32)x ^ (0x200u + variant));
            if ((h & 0x1Fu) == 0u) {
                r -= 14;
                g -= 16;
                b -= 12;
            } else if ((h & 0x3Fu) == 1u) {
                r += 18;
                g += 16;
                b += 10;
            }
            /* subtle horizontal top-light rows */
            if (variant != 0u && (y % 5) == 0) {
                r += 4;
                g += 5;
                b += 3;
            }
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_wood(u8 *rgba, int dark) {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int grain = jitter(x / 2, y, dark ? 0x401u : 0x400u, 8);
            const int streak = ((y + (x % 3)) % 4 == 0) ? -18 : 0;
            int r, g, b;
            if (dark) {
                r = 78 + grain + streak;
                g = 48 + grain / 2 + streak / 2;
                b = 28 + grain / 3 + streak / 3;
            } else {
                r = 140 + grain + streak;
                g = 94 + grain / 2 + streak / 2;
                b = 56 + grain / 3 + streak / 3;
            }
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_stone(u8 *rgba) {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int n = jitter(x, y, 0x500u, 12);
            int r = 116 + n, g = 120 + n, b = 128 + n;
            const u32 h = hash32(((u32)y << 8) ^ (u32)x ^ 0x501u);
            if ((h & 0x1Fu) == 0u) {
                r -= 28;
                g -= 28;
                b -= 26;
            }
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_cloth(u8 *rgba) {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int weave = ((x + y) & 1) ? 6 : -6;
            const int line = ((x % 4) == 0 || (y % 4) == 0) ? -16 : 0;
            const int n = jitter(x, y, 0x600u, 6);
            int r = 196 + weave + line + n;
            int g = 120 + weave + line + n / 2;
            int b = 74 + weave / 2 + line / 2 + n / 3;
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_enemy(u8 *rgba) {
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int n = jitter(x, y, 0x700u, 5);
            int r = 10 + n / 2;
            int g = 11 + n / 2;
            int b = 20 + n;
            if (r < 2) r = 2;
            if (g < 2) g = 2;
            if (b < 4) b = 4;
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_glow(u8 *rgba) {
    /* 32x32 radial white -> transparent. */
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            const int dx = x * 2 - 31;
            const int dy = y * 2 - 31;
            const u32 d2 = (u32)(dx * dx + dy * dy);
            /* Radial falloff reaches zero at the inscribed circle
             * (edge midpoints), so the quad boundary never shows. */
            const u32 max_d2 = 31u * 31u;
            int a;
            if (d2 >= max_d2) {
                a = 0;
            } else {
                /* quadratic falloff: (1 - d2/max)^2 */
                const u32 inv = max_d2 - d2;
                const u32 q = (inv * inv) / (max_d2 * max_d2 / 255u);
                a = (int)q;
                if (a > 255)
                    a = 255;
            }
            set_px(rgba, 32, x, y, 255, 255, 255, a);
        }
    }
}

static void make_vignette(u8 *rgba) {
    /* 64x64 transparent center -> black edges. */
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            const int dx = x * 2 - 63;
            const int dy = y * 2 - 63;
            const u32 d2 = (u32)(dx * dx + dy * dy);
            /* corner distance squared = 63^2*2 = 7938 */
            const u32 corner2 = 63u * 63u * 2u;
            /* start darkening at ~30% radius, reach full at ~92% */
            const u32 start2 = (corner2 * 9u) / 100u;
            int a = 0;
            if (d2 > start2) {
                u32 num = (d2 - start2) * 255u;
                u32 den = corner2 - start2;
                a = (int)(num / den);
                if (a > 255)
                    a = 255;
            }
            set_px(rgba, 64, x, y, 0, 0, 0, a);
        }
    }
}

static void make_font_atlas(u8 *rgba) {
    memset(rgba, 0, 128u * 48u * 4u);
    for (u32 gi = 0u; gi < (u32)PIXEL_FONT_GLYPH_COUNT; gi++) {
        const char ch = (char)(PIXEL_FONT_FIRST + (int)gi);
        const u8 *glyph = pixel_font_glyph(ch);
        const u32 cell_x = (gi % (u32)PIXEL_FONT_ATLAS_COLS) *
                           (u32)PIXEL_FONT_CELL_W;
        const u32 cell_y = (gi / (u32)PIXEL_FONT_ATLAS_COLS) *
                           (u32)PIXEL_FONT_CELL_H;
        for (u32 row = 0u; row < (u32)PIXEL_FONT_GLYPH_H; row++) {
            for (u32 col = 0u; col < (u32)PIXEL_FONT_GLYPH_W; col++) {
                if ((glyph[row] >> (4u - col)) & 1u) {
                    const u32 px = cell_x + col;
                    const u32 py = cell_y + row;
                    set_px(rgba, 128, (int)px, (int)py, 255, 255, 255, 255);
                }
            }
        }
    }
}

static void make_white(u8 *rgba) {
    /* 4x4 tile filled opaque white; descriptor is 1x1 (GX tile-pads to 64B). */
    for (int i = 0; i < 4 * 4; i++) {
        rgba[i * 4 + 0] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = 255;
    }
}

/* ---- emit -------------------------------------------------------------- */
static void emit_array(FILE *f, const char *name, const u8 *data, u32 len) {
    fprintf(f, "#define %s_BYTES %uu\n", name, (unsigned)len);
    fprintf(f, "static const u8 %s[%uu] __attribute__((aligned(32))) = {",
            name, (unsigned)len);
    for (u32 i = 0u; i < len; i++) {
        if ((i % 16u) == 0u)
            fprintf(f, "\n    ");
        fprintf(f, "0x%02X%s", (unsigned)data[i], (i + 1u < len) ? "," : "");
    }
    fprintf(f, "\n};\n\n");
}

/* ---- self-checks ------------------------------------------------------- */
static int fail(const char *msg) {
    fprintf(stderr, "bake_textures: self-check failed: %s\n", msg);
    return 1;
}

static int self_check_tiler(void) {
    /* 4x4 pattern with distinct per-pixel bytes. */
    u8 src[4 * 4 * 4];
    for (int i = 0; i < 16; i++) {
        src[i * 4 + 0] = (u8)(0x10 + i);
        src[i * 4 + 1] = (u8)(0x30 + i);
        src[i * 4 + 2] = (u8)(0x50 + i);
        src[i * 4 + 3] = (u8)(0x70 + i);
    }
    u8 tile[64];
    tile_rgba8(src, 4, 4, tile);
    /* Pixel index 1 (x=1,y=0) -> AR at bytes 2,3; GB at 34,35. */
    if (tile[2] != src[4 + 3] || tile[3] != src[4 + 0] ||
        tile[32 + 2] != src[4 + 1] || tile[32 + 3] != src[4 + 2])
        return fail("known 4x4 pixel layout mismatch");
    u8 back[4 * 4 * 4];
    untile_rgba8(tile, 4, 4, back);
    if (memcmp(src, back, sizeof(src)) != 0)
        return fail("4x4 tiler round-trip mismatch");

    /* Non-multiple tile padding: 1x1 white texture is one 64B tile. */
    u8 white_src[16];
    make_white(white_src);
    u8 white_tile[64];
    tile_rgba8(white_src, 1, 1, white_tile);
    if (gx_rgba8_size(1, 1) != 64u)
        return fail("1x1 RGBA8 tile size is not 64 bytes");
    if (white_tile[0] != 255 || white_tile[1] != 255 ||
        white_tile[32] != 255 || white_tile[33] != 255)
        return fail("1x1 white top-left texel wrong");
    return 0;
}

static int self_check_atlas(void) {
    /* Verify every glyph cell has at least one set pixel and that the atlas
     * cell count covers all 95 glyphs. */
    u8 atlas[128 * 48 * 4];
    make_font_atlas(atlas);
    const u32 cells = (u32)PIXEL_FONT_ATLAS_COLS * (u32)PIXEL_FONT_ATLAS_ROWS;
    if (cells < (u32)PIXEL_FONT_GLYPH_COUNT)
        return fail("atlas cell count < glyph count");
    for (u32 gi = 0u; gi < (u32)PIXEL_FONT_GLYPH_COUNT; gi++) {
        const u32 cx = (gi % 16u) * 8u;
        const u32 cy = (gi / 16u) * 8u;
        int lit = 0;
        for (u32 y = 0u; y < 8u; y++)
            for (u32 x = 0u; x < 8u; x++)
                if (atlas[((cy + y) * 128u + (cx + x)) * 4u + 3u] != 0u)
                    lit++;
        if (lit == 0)
            return fail("empty glyph cell in atlas");
    }
    return 0;
}

int main(void) {
    if (self_check_tiler() != 0)
        return 1;
    if (self_check_atlas() != 0)
        return 1;

    static u8 src[128 * 48 * 4];
    static u8 tiled[128 * 48 * 4];

    FILE *f = stdout;
    fprintf(f, "/* GENERATED by tools/bake_textures.c — do not edit by hand.\n"
               " * Original procedural textures in GX_TF_RGBA8 4x4 tiled layout.\n"
               " * Regenerate with `make textures`. See assets/visual/CREDITS.md. */\n");
    fprintf(f, "#ifndef NF_PLATFORM_TEXTURES_DATA_H\n"
               "#define NF_PLATFORM_TEXTURES_DATA_H\n\n");
    fprintf(f, "#include <stdint.h>\n"
               "#include \"core_types.h\"\n\n");

    /* WHITE: 1x1 descriptor, one padded 4x4 GX RGBA8 tile (64 bytes). */
    memset(src, 0, sizeof(src));
    make_white(src);
    tile_rgba8(src, 4, 4, tiled);
    fprintf(f, "#define PLATFORM_TEX_WHITE_W 1\n#define PLATFORM_TEX_WHITE_H 1\n");
    emit_array(f, "platform_tex_white", tiled, 64u);

    struct {
        const char *name;
        const char *arr;
        int w;
        int h;
        void (*gen)(u8 *);
    } const tiles[] = {
        { "GROUND", "platform_tex_ground", 16, 16, NULL },
        { "GROUND_ALT", "platform_tex_ground_alt", 16, 16, NULL },
        { "WOOD", "platform_tex_wood", 16, 16, NULL },
        { "WOOD_DARK", "platform_tex_wood_dark", 16, 16, NULL },
        { "STONE", "platform_tex_stone", 16, 16, NULL },
        { "CLOTH", "platform_tex_cloth", 16, 16, NULL },
        { "ENEMY", "platform_tex_enemy", 16, 16, NULL },
    };
    for (u32 i = 0u; i < (u32)(sizeof(tiles) / sizeof(tiles[0])); i++) {
        if (i == 0u)
            make_ground(src, 0u);
        else if (i == 1u)
            make_ground(src, 1u);
        else if (i == 2u)
            make_wood(src, 0);
        else if (i == 3u)
            make_wood(src, 1);
        else if (i == 4u)
            make_stone(src);
        else if (i == 5u)
            make_cloth(src);
        else
            make_enemy(src);
        const u32 len = gx_rgba8_size(16, 16);
        if (len != 16u * 16u * 4u)
            return fail("16x16 tile size mismatch");
        tile_rgba8(src, 16, 16, tiled);
        fprintf(f, "#define PLATFORM_TEX_%s_W 16\n#define PLATFORM_TEX_%s_H 16\n",
                tiles[i].name, tiles[i].name);
        emit_array(f, tiles[i].arr, tiled, len);
    }

    make_glow(src);
    tile_rgba8(src, 32, 32, tiled);
    fprintf(f, "#define PLATFORM_TEX_GLOW_W 32\n#define PLATFORM_TEX_GLOW_H 32\n");
    emit_array(f, "platform_tex_glow", tiled, 32u * 32u * 4u);

    make_vignette(src);
    tile_rgba8(src, 64, 64, tiled);
    fprintf(f, "#define PLATFORM_TEX_VIGNETTE_W 64\n#define PLATFORM_TEX_VIGNETTE_H 64\n");
    emit_array(f, "platform_tex_vignette", tiled, 64u * 64u * 4u);

    make_font_atlas(src);
    tile_rgba8(src, 128, 48, tiled);
    fprintf(f, "#define PLATFORM_TEX_FONT_W 128\n#define PLATFORM_TEX_FONT_H 48\n");
    emit_array(f, "platform_tex_font", tiled, 128u * 48u * 4u);

    fprintf(f, "#endif /* NF_PLATFORM_TEXTURES_DATA_H */\n");
    if (fflush(f) != 0)
        return fail("stdout flush failed");
    return 0;
}
