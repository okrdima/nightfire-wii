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

/* M8 Stage 1: original 16x16 cloth/canvas tiles. */
static void make_parka(u8 *rgba) {
    /* Heavy warm-orange cloth: woven grain plus vertical stitch bands. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int weave = ((x + y) & 1) ? 5 : -5;
            const int wrap = ((x & 3) == 0) ? -11 : 0;
            const int stitch = ((y & 7) == 1) ? 14 : 0;
            const int n = jitter(x, y, 0x810u, 6);
            const int r = 190 + weave + wrap + stitch + n;
            const int g = 96 + weave / 2 + wrap / 2 + stitch / 3 + n / 2;
            const int b = 40 + weave / 3 + wrap / 4 + n / 3;
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_trouser(u8 *rgba) {
    /* Dark olive cloth weave with a subtle seam every eight pixels. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int weave = ((x + y) & 1) ? 4 : -4;
            const int seam = ((x & 7) == 0) ? -10 : 0;
            const int n = jitter(x, y, 0x820u, 5);
            const int r = 76 + weave + seam + n;
            const int g = 75 + weave + seam + n;
            const int b = 49 + weave / 2 + seam / 2 + n / 2;
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_pack(u8 *rgba) {
    /* Worn brown canvas/leather grain with sparse pale stitch pixels. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int n = jitter(x / 2, y / 2, 0x830u, 9);
            const int grain = ((y & 3) == 0) ? -10 : 0;
            int r = 112 + n + grain;
            int g = 76 + n * 3 / 4 + grain;
            int b = 42 + n / 2 + grain / 2;
            const u32 h = hash32(((u32)y << 8) ^ (u32)x ^ 0x831u);
            if ((h & 0x1Fu) == 0u) {
                r += 30;
                g += 24;
                b += 14;
            }
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_golem(u8 *rgba) {
    /* Cool dark stone grain with sparse warm ember-fissure pixels. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int n = jitter(x / 2, y / 2, 0x840u, 10);
            const int crack = ((x + (y >> 1) * 2) % 7 == 0) ? -14 : 0;
            int r = 58 + n + crack;
            int g = 64 + n + crack;
            int b = 78 + n + crack;
            const u32 h = hash32(((u32)y << 8) ^ (u32)x ^ 0x841u);
            if ((h & 0x3Fu) == 0u) {
                r += 64;
                g += 26;
                b -= 8;
            }
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

/* M8 Stage 2: original 16x16 bark/needle/ash tiles and 32x32 flame/smoke. */
static void make_bark(u8 *rgba) {
    /* Dark rugged pine bark: vertical ridges, knots and short cracks. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int ridge = ((x + (y >> 2)) % 4 == 0) ? -18 : 0;
            const int groove = ((x + (y / 3)) % 7 == 3) ? -12 : 0;
            const int n = jitter(x / 2, y, 0x910u, 9);
            const int r = 74 + n + ridge + groove;
            const int g = 52 + n * 3 / 4 + ridge + groove;
            const int b = 34 + n / 2 + ridge / 2 + groove / 2;
            const u32 h = hash32(((u32)y << 8) ^ (u32)x ^ 0x911u);
            int rr = r, gg = g, bb = b;
            if ((h & 0x3Fu) == 0u) {
                rr += 22;
                gg += 16;
                bb += 10;
            }
            set_px(rgba, 16, x, y, rr, gg, bb, 255);
        }
    }
}

static void make_pine(u8 *rgba) {
    /* Deep pine-needle/facet grain with diagonal needle strokes. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int needle = (((x + y * 2) % 5) == 0) ? -12 : 0;
            const int facet = (((x - y + 16) % 9) < 3) ? 8 : 0;
            const int n = jitter(x, y, 0x920u, 8);
            const int r = 36 + n / 2 + needle + facet;
            const int g = 72 + n + needle + facet;
            const int b = 50 + n / 2 + needle / 2 + facet / 2;
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static void make_ash(u8 *rgba) {
    /* Charred ash bed: dark coal grains, pale ash specks, warm cinder flecks. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            const int n = jitter(x / 2, y / 2, 0x930u, 9);
            int r = 46 + n;
            int g = 43 + n;
            int b = 45 + n;
            const u32 h = hash32(((u32)y << 8) ^ (u32)x ^ 0x931u);
            if ((h & 0x1Fu) == 0u) {
                r += 52;
                g += 48;
                b += 44;
            } else if ((h & 0x3Fu) == 1u) {
                r += 38;
                g += 10;
                b -= 4;
            } else if ((h & 0x1Fu) == 2u) {
                r -= 18;
                g -= 18;
                b -= 16;
            }
            set_px(rgba, 16, x, y, r, g, b, 255);
        }
    }
}

static int point_in_poly(int px, int py, const int *pts, int npts) {
    int inside = 0;
    for (int i = 0, j = npts - 1; i < npts; j = i++) {
        const int xi = pts[i * 2 + 0], yi = pts[i * 2 + 1];
        const int xj = pts[j * 2 + 0], yj = pts[j * 2 + 1];
        if (((yi > py) != (yj > py)) &&
            (px < (xj - xi) * (py - yi) / (yj - yi) + xi)) {
            inside = !inside;
        }
    }
    return inside;
}

static void make_flame(u8 *rgba) {
    /* 32x32 hard-edged angular flame silhouette (alpha 0 or 255) with a
     * transparent border and layered hot-core colours. */
    static const int central[] = {
        16, 2, 20, 10, 18, 16, 22, 23, 24, 29, 9, 29,
        11, 22, 13, 15, 12, 9
    };
    static const int left_tongue[] = {
        8, 13, 11, 12, 10, 19, 9, 24, 9, 29, 4, 29,
        6, 23, 7, 18
    };
    static const int right_tongue[] = {
        23, 12, 27, 16, 25, 21, 27, 26, 26, 29, 21, 29,
        22, 23, 21, 18
    };
    static const int core[] = {
        16, 10, 19, 18, 18, 24, 21, 28, 11, 28, 13, 23, 12, 18
    };
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            if (x == 0 || x == 31 || y == 0 || y == 31) {
                set_px(rgba, 32, x, y, 0, 0, 0, 0);
                continue;
            }
            const int in_core = point_in_poly(x, y, core, 7);
            const int in_mid = point_in_poly(x, y, central, 9);
            const int in_left = point_in_poly(x, y, left_tongue, 8);
            const int in_right = point_in_poly(x, y, right_tongue, 8);
            if (!in_core && !in_mid && !in_left && !in_right) {
                set_px(rgba, 32, x, y, 0, 0, 0, 0);
            } else {
                /* White RGB silhouette; layers are tinted per draw via the
                 * vertex colour (orange/amber/core palette roles). */
                set_px(rgba, 32, x, y, 255, 255, 255, 255);
            }
        }
    }
}

static void make_smoke(u8 *rgba) {
    /* 32x32 soft asymmetric wispy smoke; alpha falls off to zero at every
     * border pixel (never a hard square). */
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            if (x == 0 || x == 31 || y == 0 || y == 31) {
                set_px(rgba, 32, x, y, 0, 0, 0, 0);
                continue;
            }
            const float nx = ((float)x - 15.5f) / 15.5f;
            const float ny = ((float)y - 15.5f) / 15.5f;
            const float lx[3] = { -0.10f, 0.16f, -0.18f };
            const float ly[3] = { -0.04f, -0.20f, 0.22f };
            const float rx[3] = { 0.72f, 0.52f, 0.56f };
            const float ry[3] = { 0.62f, 0.46f, 0.50f };
            int best = 0;
            for (int l = 0; l < 3; l++) {
                const float dx = (nx - lx[l]) / rx[l];
                const float dy = (ny - ly[l]) / ry[l];
                const float d = dx * dx + dy * dy;
                if (d < 1.0f) {
                    const float f = 1.0f - d;
                    const int a = (int)(f * f * 195.0f);
                    if (a > best)
                        best = a;
                }
            }
            const u32 h = hash32(((u32)y << 8) ^ (u32)x ^ 0x940u);
            const int wisp = 86 + (int)(h % 15u);
            best = (best * wisp) / 100;
            if (x == 1 || x == 30 || y == 1 || y == 30)
                best /= 3;
            /* White RGB puff; tinted by the SMOKE palette role per vertex. */
            set_px(rgba, 32, x, y, 255, 255, 255, clamp_u8(best));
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

static int self_check_tile_alpha(const u8 *rgba, int w, int h,
                                 int require_hard, const char *name) {
    int lit = 0;
    int transparent = 0;
    int soft = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const u8 a = rgba[((u32)y * (u32)w + (u32)x) * 4u + 3u];
            if (a != 0u)
                lit++;
            else
                transparent++;
            if (a > 0u && a < 255u)
                soft++;
            if ((x == 0 || x == w - 1 || y == 0 || y == h - 1) && a != 0u) {
                char msg[96];
                snprintf(msg, sizeof(msg), "%s border is not transparent",
                         name);
                return fail(msg);
            }
            if (require_hard && a != 0u && a != 255u) {
                char msg[96];
                snprintf(msg, sizeof(msg), "%s is not hard-edged", name);
                return fail(msg);
            }
        }
    }
    if (lit == 0 || transparent == 0) {
        char msg[96];
        snprintf(msg, sizeof(msg), "%s alpha coverage invalid", name);
        return fail(msg);
    }
    if (require_hard == 0 && soft == 0) {
        char msg[96];
        snprintf(msg, sizeof(msg), "%s alpha is not soft", name);
        return fail(msg);
    }
    return 0;
}

static int self_check_stage2_tiles(void) {
    static u8 src[32 * 32 * 4];
    static u8 tiled[32 * 32 * 4];
    static u8 back[32 * 32 * 4];

    struct {
        const char *name;
        int w;
        int h;
        void (*gen)(u8 *);
        int hard;
        int opaque;
    } const checks[] = {
        { "BARK", 16, 16, make_bark, 0, 1 },
        { "PINE", 16, 16, make_pine, 0, 1 },
        { "ASH", 16, 16, make_ash, 0, 1 },
        { "FLAME", 32, 32, make_flame, 1, 0 },
        { "SMOKE", 32, 32, make_smoke, 0, 0 }
    };
    for (u32 i = 0u; i < (u32)(sizeof(checks) / sizeof(checks[0])); i++) {
        const u32 len = gx_rgba8_size(checks[i].w, checks[i].h);
        if (checks[i].w == 16 && checks[i].h == 16 && len != 1024u)
            return fail("Stage 2 16x16 tile size mismatch");
        if (checks[i].w == 32 && checks[i].h == 32 && len != 4096u)
            return fail("Stage 2 32x32 tile size mismatch");
        memset(src, 0, sizeof(src));
        checks[i].gen(src);
        tile_rgba8(src, checks[i].w, checks[i].h, tiled);
        untile_rgba8(tiled, checks[i].w, checks[i].h, back);
        if (memcmp(src, back,
                   (size_t)checks[i].w * (size_t)checks[i].h * 4u) != 0)
            return fail("Stage 2 tile round-trip mismatch");
        if (checks[i].opaque) {
            /* Opaque material tiles: all pixels alpha 255. */
            for (u32 p = 0u; p < len / 4u; p++)
                if (src[p * 4u + 3u] != 255u)
                    return fail("Stage 2 opaque tile has non-opaque pixel");
        } else {
            if (self_check_tile_alpha(src, checks[i].w, checks[i].h,
                                      checks[i].hard,
                                      checks[i].name) != 0)
                return 1;
        }
    }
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
    if (self_check_stage2_tiles() != 0)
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

    /* M8 Stage 1 tiles: PARKA, TROUSER, PACK (16x16, 1024 bytes each). */
    struct {
        const char *name;
        const char *arr;
        void (*gen)(u8 *);
    } const m8_tiles[] = {
        { "PARKA", "platform_tex_parka", make_parka },
        { "TROUSER", "platform_tex_trouser", make_trouser },
        { "PACK", "platform_tex_pack", make_pack },
        { "GOLEM", "platform_tex_golem", make_golem }
    };
    for (u32 i = 0u; i < (u32)(sizeof(m8_tiles) / sizeof(m8_tiles[0])); i++) {
        memset(src, 0, 16u * 16u * 4u);
        m8_tiles[i].gen(src);
        const u32 len = gx_rgba8_size(16, 16);
        if (len != 16u * 16u * 4u)
            return fail("M8 16x16 tile size mismatch");
        tile_rgba8(src, 16, 16, tiled);
        fprintf(f, "#define PLATFORM_TEX_%s_W 16\n#define PLATFORM_TEX_%s_H 16\n",
                m8_tiles[i].name, m8_tiles[i].name);
        emit_array(f, m8_tiles[i].arr, tiled, len);
    }

    /* M8 Stage 2 tiles: 16x16 BARK/PINE/ASH and 32x32 FLAME/SMOKE. */
    struct {
        const char *name;
        const char *arr;
        int w;
        int h;
        void (*gen)(u8 *);
    } const m8_stage2_tiles[] = {
        { "BARK", "platform_tex_bark", 16, 16, make_bark },
        { "PINE", "platform_tex_pine", 16, 16, make_pine },
        { "ASH", "platform_tex_ash", 16, 16, make_ash },
        { "FLAME", "platform_tex_flame", 32, 32, make_flame },
        { "SMOKE", "platform_tex_smoke", 32, 32, make_smoke }
    };
    for (u32 i = 0u;
         i < (u32)(sizeof(m8_stage2_tiles) / sizeof(m8_stage2_tiles[0]));
         i++) {
        const int w = m8_stage2_tiles[i].w;
        const int h = m8_stage2_tiles[i].h;
        memset(src, 0, sizeof(src));
        m8_stage2_tiles[i].gen(src);
        const u32 len = gx_rgba8_size(w, h);
        if ((w == 16 && len != 1024u) || (w == 32 && len != 4096u))
            return fail("Stage 2 tile size mismatch");
        tile_rgba8(src, w, h, tiled);
        fprintf(f, "#define PLATFORM_TEX_%s_W %d\n#define PLATFORM_TEX_%s_H %d\n",
                m8_stage2_tiles[i].name, w, m8_stage2_tiles[i].name, h);
        emit_array(f, m8_stage2_tiles[i].arr, tiled, len);
    }

    fprintf(f, "#endif /* NF_PLATFORM_TEXTURES_DATA_H */\n");
    if (fflush(f) != 0)
        return fail("stdout flush failed");
    return 0;
}
