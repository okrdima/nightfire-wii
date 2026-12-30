/* test_m7_visual_identity.c — M7 host tests (contracts/core-api.md).
 *
 * Covers the pure-core visual modules: visual_theme, visual_motion,
 * decor_layout, pixel_font. No platform headers.
 */
#include "test_harness.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "decor_layout.h"
#include "pixel_font.h"
#include "visual_motion.h"
#include "visual_theme.h"

/* ---- visual_theme ------------------------------------------------------- */

TEST(test_palette_exact_values_and_pins) {
    ASSERT_EQ_INT(36, VISUAL_ROLE_COUNT);
    ASSERT_EQ_INT(144, (int)sizeof(VisualPalette));

    const VisualPalette *p = visual_palette();
    ASSERT_TRUE(p != NULL);
    ASSERT_TRUE(p == visual_palette());

    static const u32 expected[VISUAL_ROLE_COUNT] = {
        0x06090FFF, 0x0B1018FF, 0x1B2430FF, 0x7A3E1FFF,
        0xFF7A2FFF, 0xFFB347FF, 0xFFE08AFF, 0x6B4226FF,
        0x3B2416FF, 0x4A4F55FF, 0xE7834FFF, 0x090A12FF,
        0xFF5A2AFF, 0xF2E6C8FF, 0xE7834FFF, 0x0B1018D9,
        0x1B2430FF,
        0xD96B2BFF, 0xE8B56AFF, 0x4B4B33FF, 0x2B1D14FF,
        0x6E4B2AFF, 0xC9B48CFF, 0xC98F6BFF, 0x7E3A1CFF,
        0x2A2E3AFF, 0x161A24FF, 0x244230FF, 0x132A20FF,
        0x33241AFF, 0x1E1B1DFF, 0x6B707AFF,
        0x0E1A20FF, 0x1C3A2AFF, 0xE9D3A1FF, 0x8C4A28FF
    };
    for (int i = 0; i < VISUAL_ROLE_COUNT; i++) {
        ASSERT_EQ_U32(expected[i], p->rgba[i]);
        ASSERT_EQ_U32(expected[i], visual_color((VisualRole)i));
    }
    ASSERT_EQ_U32(0x06090FFF, (u32)visual_color(VISUAL_ROLE_NIGHT_VOID));
    ASSERT_EQ_U32(0xF2E6C8FF, (u32)visual_color(VISUAL_ROLE_UI_CREAM));
}

TEST(test_visual_color_invalid_returns_night_void) {
    ASSERT_EQ_U32(0x06090FFF, visual_color((VisualRole)VISUAL_ROLE_COUNT));
    ASSERT_EQ_U32(0x06090FFF, visual_color((VisualRole)999));
    ASSERT_EQ_U32(0x06090FFF, visual_color((VisualRole)-1));
}

TEST(test_visual_mix_rgba) {
    ASSERT_EQ_U32(0x11223344, visual_mix_rgba(0x11223344, 0xAABBCCDD, 0));
    ASSERT_EQ_U32(0xAABBCCDD, visual_mix_rgba(0x11223344, 0xAABBCCDD, 255));
    ASSERT_EQ_U32(0xAABBCCDD, visual_mix_rgba(0x11223344, 0xAABBCCDD, 256));
    ASSERT_EQ_U32(0xAABBCCDD, visual_mix_rgba(0x11223344, 0xAABBCCDD, 100000));
    ASSERT_EQ_U32(0x808080FF, visual_mix_rgba(0x000000FF, 0xFFFFFFFF, 128));
    ASSERT_EQ_U32(0x40404040, visual_mix_rgba(0x80808080, 0x00000000, 128));
    /* No channel overflow / bleed. */
    ASSERT_EQ_U32(0xFFFFFFFF, visual_mix_rgba(0xFFFFFFFF, 0xFFFFFFFF, 128));
    ASSERT_EQ_U32(0x00000000, visual_mix_rgba(0x00000000, 0x00000000, 200));
    ASSERT_EQ_U32(0x7F0080FF, visual_mix_rgba(0xFF0000FF, 0x0000FFFF, 128));
}

TEST(test_visual_scale_rgba) {
    ASSERT_EQ_U32(0x11223344, visual_scale_rgba(0x11223344, 255));
    ASSERT_EQ_U32(0x11223344, visual_scale_rgba(0x11223344, 300));
    ASSERT_EQ_U32(0x00000000, visual_scale_rgba(0x11223344, 0));
    ASSERT_EQ_U32(0x80808080, visual_scale_rgba(0xFFFFFFFF, 128));
    ASSERT_EQ_U32(0xF2E6C8FF, visual_scale_rgba(0xF2E6C8FF, 255));
    ASSERT_EQ_U32(0x000000FF, visual_scale_rgba(0x000000FF, 255));
    ASSERT_EQ_U32(0x80808080, visual_scale_rgba(0xFFFFFFFF, 128));
    /* Half of 0x7F -> 63 (truncated toward zero, no flood). */
    ASSERT_EQ_U32(0x3F3F3F3F, visual_scale_rgba(0x7F7F7F7F, 128));
}

/* ---- visual_motion ------------------------------------------------------ */

TEST(test_visual_hash_determinism_and_mix) {
    ASSERT_EQ_U32(visual_hash32(0u), visual_hash32(0u));
    ASSERT_EQ_U32(visual_hash32(0x4E465749u), visual_hash32(0x4E465749u));
    ASSERT_TRUE(visual_hash32(0u) != visual_hash32(1u));
    ASSERT_TRUE(visual_hash32(1u) != visual_hash32(2u));

    u32 h0 = visual_hash32(0u);
    u32 h1 = visual_hash32(1u);
    u32 diff = h0 ^ h1;
    int bits = 0;
    for (int i = 0; i < 32; i++)
        bits += (int)((diff >> i) & 1u);
    ASSERT_TRUE(bits >= 8);
    ASSERT_TRUE(bits <= 24);

    ASSERT_EQ_U32(visual_hash2(1u, 2u), visual_hash2(1u, 2u));
    ASSERT_TRUE(visual_hash2(1u, 2u) != visual_hash2(2u, 1u));
    ASSERT_TRUE(visual_hash2(0u, 0u) != visual_hash2(0u, 1u));
}

TEST(test_visual_unit_f32) {
    ASSERT_EQ_F(0.0, visual_unit_f32(0u));
    ASSERT_EQ_F(1.0 / 16777216.0, visual_unit_f32(1u << 8));
    ASSERT_TRUE(visual_unit_f32(0xFFFFFFFFu) < 1.0f);
    ASSERT_NEAR(1.0, visual_unit_f32(0xFFFFFFFFu), 1e-6);
    ASSERT_TRUE(visual_unit_f32(0xFFFFFFFFu) >= 0.0f);
    for (u32 i = 0; i < 1000u; i++) {
        f32 v = visual_unit_f32(visual_hash32(i));
        ASSERT_TRUE(v >= 0.0f && v < 1.0f);
    }
}

TEST(test_visual_flicker_bounds_and_determinism) {
    f32 prev = visual_flicker01(0u, 77u);
    ASSERT_TRUE(prev >= 0.0f && prev <= 1.0f);
    ASSERT_EQ_F(visual_flicker01(1234u, 9u), visual_flicker01(1234u, 9u));

    for (u32 t = 1u; t < 10000u; t++) {
        f32 v = visual_flicker01(t, 77u);
        ASSERT_TRUE(v >= 0.0f && v <= 1.0f);
        f32 d = v - prev;
        if (d < 0.0f)
            d = -d;
        ASSERT_TRUE(d <= 0.125f + 1e-5f);
        prev = v;
    }
    ASSERT_TRUE(visual_flicker01(500u, 1u) != visual_flicker01(500u, 2u));
}

TEST(test_visual_sine_table) {
    ASSERT_EQ_INT(0, visual_sin_q15(0u));
    ASSERT_EQ_INT(32767, visual_sin_q15(0x40000000u));
    ASSERT_EQ_INT(0, visual_sin_q15(0x80000000u));
    ASSERT_EQ_INT(-32767, visual_sin_q15(0xC0000000u));

    for (u32 i = 0; i < 256u; i++) {
        s32 v = visual_sin_q15(i << 24);
        ASSERT_TRUE(v >= -32767 && v <= 32767);
        ASSERT_EQ_INT(v, visual_cos_q15((u32)((i << 24) - 0x40000000u)));
        /* sin(x + pi) == -sin(x) */
        ASSERT_EQ_INT(-v, visual_sin_q15((u32)((i << 24) + 0x80000000u)));
    }
    /* First quadrant monotonic non-decreasing. */
    s32 last = visual_sin_q15(0u);
    for (u32 i = 1u; i <= 64u; i++) {
        s32 v = visual_sin_q15(i << 24);
        ASSERT_TRUE(v >= last);
        last = v;
    }
    ASSERT_EQ_INT(visual_sin_q15(0x12345678u),
                  visual_cos_q15((u32)(0x12345678u - 0x40000000u)));
}

TEST(test_visual_orbit) {
    for (u32 t = 0u; t < 200u; t += 7u) {
        f32 x = 0.0f, z = 0.0f;
        visual_orbit_xz(t, 11.0f, 0x00355555u, &x, &z);
        f32 r = sqrtf(x * x + z * z);
        ASSERT_NEAR(11.0, r, 0.01);
    }
    f32 x1 = 0.0f, z1 = 0.0f;
    f32 x2 = 0.0f, z2 = 0.0f;
    visual_orbit_xz(42u, 11.0f, 0x00355555u, &x1, &z1);
    visual_orbit_xz(42u, 11.0f, 0x00355555u, &x2, &z2);
    ASSERT_EQ_F(x1, x2);
    ASSERT_EQ_F(z1, z2);

    /* NULL outputs are ignored. */
    visual_orbit_xz(5u, 4.0f, 0x00100000u, &x1, NULL);
    visual_orbit_xz(5u, 4.0f, 0x00100000u, NULL, &z1);
    ASSERT_TRUE(x1 >= -4.001f && x1 <= 4.001f);
    ASSERT_TRUE(z1 >= -4.001f && z1 <= 4.001f);
}

TEST(test_visual_approach) {
    ASSERT_EQ_F(3.0, visual_approach(3.0f, 10.0f, 0u));
    ASSERT_EQ_F(10.0, visual_approach(3.0f, 10.0f, 256u));
    ASSERT_EQ_F(10.0, visual_approach(3.0f, 10.0f, 9999u));
    ASSERT_EQ_F(5.0, visual_approach(0.0f, 10.0f, 128u));
    ASSERT_EQ_F(7.5, visual_approach(10.0f, 0.0f, 64u));

    f32 cur = 0.0f;
    for (int i = 0; i < 100; i++) {
        f32 next = visual_approach(cur, 10.0f, 31u);
        ASSERT_TRUE(next >= cur);
        ASSERT_TRUE(next <= 10.0f + 1e-5f);
        cur = next;
    }
    ASSERT_NEAR(10.0, cur, 0.01);
}

TEST(test_visual_compass) {
    ASSERT_EQ_INT(16, (int)sizeof(VisualCompass));

    VisualCompass c = visual_compass(0.0f, 0.0f, 0.0f, 0.0f, 8.0f, 18.0f);
    ASSERT_EQ_INT(0, c.visible);
    ASSERT_EQ_F(0.0, c.intensity);
    ASSERT_EQ_F(0.0, c.dir_x);
    ASSERT_EQ_F(0.0, c.dir_z);

    /* Hidden strictly inside near radius. */
    c = visual_compass(3.0f, 0.0f, 0.0f, 0.0f, 8.0f, 18.0f);
    ASSERT_EQ_INT(0, c.visible);
    ASSERT_EQ_F(0.0, c.intensity);
    ASSERT_EQ_F(0.0, c.dir_x);
    ASSERT_EQ_F(0.0, c.dir_z);

    /* At exactly near radius: visible with zero intensity. */
    c = visual_compass(8.0f, 0.0f, 0.0f, 0.0f, 8.0f, 18.0f);
    ASSERT_EQ_INT(1, c.visible);
    ASSERT_EQ_F(0.0, c.intensity);
    ASSERT_NEAR(-1.0, c.dir_x, 1e-6);
    ASSERT_NEAR(0.0, c.dir_z, 1e-6);

    /* Partial mid ramp. */
    c = visual_compass(10.0f, 0.0f, 0.0f, 0.0f, 8.0f, 18.0f);
    ASSERT_EQ_INT(1, c.visible);
    ASSERT_NEAR(0.2, c.intensity, 1e-6);
    ASSERT_NEAR(-1.0, c.dir_x, 1e-6);
    ASSERT_NEAR(0.0, c.dir_z, 1e-6);

    /* Full far ramp. */
    c = visual_compass(30.0f, 0.0f, 0.0f, 0.0f, 8.0f, 18.0f);
    ASSERT_EQ_INT(1, c.visible);
    ASSERT_EQ_F(1.0, c.intensity);
    ASSERT_NEAR(-1.0, c.dir_x, 1e-6);

    /* Normalized diagonal direction (3-4-5 triangle). */
    c = visual_compass(3.0f, 4.0f, 0.0f, 0.0f, 1.0f, 10.0f);
    ASSERT_EQ_INT(1, c.visible);
    ASSERT_NEAR(-0.6, c.dir_x, 1e-6);
    ASSERT_NEAR(-0.8, c.dir_z, 1e-6);
    ASSERT_NEAR(4.0 / 9.0, c.intensity, 1e-6);
    ASSERT_TRUE(c.dir_x * c.dir_x + c.dir_z * c.dir_z <= 1.00001f);

    /* Zero distance (near <= 0) is safe: no NaN/Inf. */
    c = visual_compass(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f);
    ASSERT_TRUE(c.dir_x == c.dir_x && c.dir_z == c.dir_z);
    ASSERT_TRUE(c.intensity == c.intensity);
    ASSERT_EQ_INT(0, c.visible);
    ASSERT_EQ_INT(0, (int)c.pad[0]);
    ASSERT_EQ_INT(0, (int)c.pad[1]);
    ASSERT_EQ_INT(0, (int)c.pad[2]);

    /* Invalid ranges: near <= 0 -> near=0, far=max(far,1). */
    c = visual_compass(10.0f, 0.0f, 0.0f, 0.0f, -1.0f, 5.0f);
    ASSERT_EQ_INT(1, c.visible);
    ASSERT_EQ_F(1.0, c.intensity);
    ASSERT_NEAR(-1.0, c.dir_x, 1e-6);

    /* far <= near -> near=0, far=max(far,1). */
    c = visual_compass(10.0f, 0.0f, 0.0f, 0.0f, 5.0f, 3.0f);
    ASSERT_EQ_INT(1, c.visible);
    ASSERT_EQ_F(1.0, c.intensity);

    c = visual_compass(10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    ASSERT_EQ_INT(1, c.visible);
    ASSERT_EQ_F(1.0, c.intensity);
}

TEST(test_visual_fade_in) {
    ASSERT_EQ_F(1.0, visual_fade_in(0u, 0u));
    ASSERT_EQ_F(1.0, visual_fade_in(99u, 0u));
    ASSERT_EQ_F(0.0, visual_fade_in(0u, 60u));
    ASSERT_EQ_F(0.5, visual_fade_in(30u, 60u));
    ASSERT_EQ_F(1.0, visual_fade_in(60u, 60u));
    ASSERT_EQ_F(1.0, visual_fade_in(120u, 60u));
}

/* ---- decor_layout ------------------------------------------------------- */

static StaticProp make_prop(f32 x, f32 z, u16 kind, u8 active) {
    StaticProp p;
    p.x = x;
    p.z = z;
    p.kind = kind;
    p.active = active;
    return p;
}

TEST(test_decor_pins_and_determinism) {
    ASSERT_EQ_INT(192, MAX_DECOR);
    ASSERT_EQ_INT(180, DECOR_TARGET_COUNT);
    ASSERT_EQ_INT(9, DECOR_KIND_COUNT);
    ASSERT_EQ_INT(20, (int)sizeof(DecorInstance));
    ASSERT_EQ_F(6.0, DECOR_INNER_CLEAR_RADIUS);
    ASSERT_EQ_F(2.5, DECOR_PROP_CLEARANCE);
    ASSERT_EQ_F(1.6, DECOR_MIN_SPACING);
    ASSERT_EQ_F(1.0, DECOR_EDGE_MARGIN);
    ASSERT_EQ_INT(24, DECOR_MAX_ATTEMPTS);

    static DecorInstance a[MAX_DECOR];
    static DecorInstance b[MAX_DECOR];
    u32 na = decor_layout_generate(a, MAX_DECOR, 0x4E465749u, 30.0f, NULL, 0u);
    u32 nb = decor_layout_generate(b, MAX_DECOR, 0x4E465749u, 30.0f, NULL, 0u);
    ASSERT_EQ_U32(na, nb);
    ASSERT_TRUE(na > 0u && na <= DECOR_TARGET_COUNT);
    ASSERT_MEM_EQ(a, b, sizeof(a));

    u32 nc = decor_layout_generate(b, MAX_DECOR, 0x4E46574Au, 30.0f, NULL, 0u);
    ASSERT_TRUE(nc > 0u);
    ASSERT_TRUE(memcmp(a, b, sizeof(a)) != 0);
}

TEST(test_decor_invariants_bounds_props_spacing) {
    StaticProp props[MAX_PROPS];
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++)
        props[i] = make_prop(0.0f, 0.0f, 0u, 0u);
    /* Active props scattered in the ring and near the edge. */
    for (u32 i = 0u; i < 16u; i++) {
        f32 ang = (f32)i * 0.3927f;
        props[i] = make_prop(cosf(ang) * 12.0f, sinf(ang) * 12.0f,
                             (u16)(i & 1u), 1u);
    }

    static DecorInstance d[MAX_DECOR];
    const f32 half = 30.0f;
    const f32 limit = half - DECOR_EDGE_MARGIN;
    u32 n = decor_layout_generate(d, MAX_DECOR, 12345u, half, props,
                                  (u32)MAX_PROPS);
    ASSERT_TRUE(n > 0u);
    ASSERT_TRUE(n <= DECOR_TARGET_COUNT);

    u32 active_count = 0u;
    for (u32 i = 0u; i < (u32)MAX_DECOR; i++) {
        ASSERT_TRUE(d[i].kind < (u8)DECOR_KIND_COUNT);
        ASSERT_TRUE(d[i].variant <= 3u);
        ASSERT_TRUE(d[i].active == 0u || d[i].active == 1u);
        if (!d[i].active)
            continue;
        active_count++;
        /* Yaw 0..360 and scale 0.5..1.4 (ridge included). */
        ASSERT_TRUE(d[i].yaw_deg >= 0.0f && d[i].yaw_deg <= 360.0f);
        ASSERT_TRUE(d[i].scale >= 0.5f - 1e-5f &&
                    d[i].scale <= 1.4f + 1e-5f);
        /* M9: distant ridge silhouettes are intentionally outside playable
         * bounds and exempt from keep-out/prop-clearance/1.6 spacing; their
         * own annulus/3.0-spacing invariants are covered by test_m9_polish. */
        if (d[i].kind == (u8)DECOR_RIDGE)
            continue;
        /* Bounds. */
        ASSERT_TRUE(d[i].x >= -limit - 1e-4f && d[i].x <= limit + 1e-4f);
        ASSERT_TRUE(d[i].z >= -limit - 1e-4f && d[i].z <= limit + 1e-4f);
        /* Fire keep-out. */
        ASSERT_TRUE(d[i].x * d[i].x + d[i].z * d[i].z >=
                    DECOR_INNER_CLEAR_RADIUS * DECOR_INNER_CLEAR_RADIUS -
                        1e-4f);
        /* Prop clearance. */
        for (u32 p = 0u; p < 16u; p++) {
            if (!props[p].active)
                continue;
            f32 dx = d[i].x - props[p].x;
            f32 dz = d[i].z - props[p].z;
            ASSERT_TRUE(dx * dx + dz * dz >=
                        DECOR_PROP_CLEARANCE * DECOR_PROP_CLEARANCE - 1e-3f);
        }
        /* Spacing against every earlier active non-ridge instance. */
        for (u32 k = 0u; k < i; k++) {
            if (!d[k].active || d[k].kind == (u8)DECOR_RIDGE)
                continue;
            f32 dx = d[i].x - d[k].x;
            f32 dz = d[i].z - d[k].z;
            ASSERT_TRUE(dx * dx + dz * dz >=
                        DECOR_MIN_SPACING * DECOR_MIN_SPACING - 1e-3f);
        }
    }
    ASSERT_EQ_U32(n, active_count);
    /* Lantern cap. */
    u32 lanterns = 0u;
    for (u32 i = 0u; i < (u32)MAX_DECOR; i++)
        if (d[i].active && d[i].kind == (u8)DECOR_LANTERN)
            lanterns++;
    ASSERT_TRUE(lanterns <= 4u);
}

TEST(test_decor_cap_edges_no_out_of_range_writes) {
    struct {
        u32 before;
        DecorInstance data[MAX_DECOR];
        u32 after;
    } box;
    box.before = 0xDEADBEEFu;
    box.after = 0xCAFEBABEu;

    static const u32 caps[] = { 0u, 1u, 8u, (u32)MAX_DECOR };
    for (u32 ci = 0u; ci < (u32)(sizeof(caps) / sizeof(caps[0])); ci++) {
        memset(box.data, 0xA5, sizeof(box.data));
        u32 cap = caps[ci];
        u32 n = decor_layout_generate(box.data, cap, 777u, 30.0f, NULL, 0u);
        ASSERT_TRUE(n <= cap);
        ASSERT_TRUE(n <= DECOR_TARGET_COUNT);
        ASSERT_EQ_U32(0xDEADBEEFu, box.before);
        ASSERT_EQ_U32(0xCAFEBABEu, box.after);
        if (cap < MAX_DECOR) {
            /* Bytes just past out[0..cap) are untouched. */
            ASSERT_EQ_INT(0xA5, (int)((const u8 *)&box.data[cap])[0]);
        }
    }
    ASSERT_EQ_U32(0u, decor_layout_generate(NULL, 10u, 1u, 30.0f, NULL, 0u));
    ASSERT_EQ_U32(0u, decor_layout_generate(box.data, 0u, 1u, 30.0f, NULL, 0u));
}

TEST(test_decor_menu_props_null) {
    static DecorInstance d[MAX_DECOR];
    u32 n = decor_layout_generate(d, MAX_DECOR, 0x4E465749u, 30.0f, NULL, 0u);
    ASSERT_TRUE(n > 0u && n <= DECOR_TARGET_COUNT);
}

/* ---- pixel_font --------------------------------------------------------- */

TEST(test_pixel_font_pins_and_coverage) {
    ASSERT_EQ_INT(95, PIXEL_FONT_GLYPH_COUNT);
    ASSERT_EQ_INT(5, PIXEL_FONT_GLYPH_W);
    ASSERT_EQ_INT(7, PIXEL_FONT_GLYPH_H);
    ASSERT_EQ_INT(16, PIXEL_FONT_ATLAS_COLS);
    ASSERT_EQ_INT(6, PIXEL_FONT_ATLAS_ROWS);
    ASSERT_EQ_INT(0x20, PIXEL_FONT_FIRST);
    ASSERT_EQ_INT(0x7E, PIXEL_FONT_LAST);

    for (int code = PIXEL_FONT_FIRST; code <= PIXEL_FONT_LAST; code++) {
        const u8 *g = pixel_font_glyph((char)code);
        ASSERT_TRUE(g != NULL);
        int bits = 0;
        for (int r = 0; r < PIXEL_FONT_GLYPH_H; r++) {
            ASSERT_TRUE((g[r] & 0xE0u) == 0u);
            for (int b = 0; b < 8; b++)
                bits += (int)((g[r] >> b) & 1u);
        }
        ASSERT_TRUE(bits > 0);
    }
}

TEST(test_pixel_font_fallback_and_indices) {
    const u8 *q = pixel_font_glyph('?');
    ASSERT_TRUE(q != NULL);
    ASSERT_EQ_INT((int)('?' - 0x20), (int)pixel_font_glyph_index('?'));
    ASSERT_EQ_INT(0, (int)pixel_font_glyph_index(' '));
    ASSERT_EQ_INT(94, (int)pixel_font_glyph_index('~'));

    ASSERT_MEM_EQ(q, pixel_font_glyph('\x01'), PIXEL_FONT_GLYPH_H);
    ASSERT_MEM_EQ(q, pixel_font_glyph((char)0x1F), PIXEL_FONT_GLYPH_H);
    ASSERT_MEM_EQ(q, pixel_font_glyph((char)0x7F), PIXEL_FONT_GLYPH_H);
    ASSERT_MEM_EQ(q, pixel_font_glyph((char)0x80), PIXEL_FONT_GLYPH_H);
    ASSERT_EQ_INT(31, (int)pixel_font_glyph_index((char)0x01));
    ASSERT_EQ_INT(31, (int)pixel_font_glyph_index((char)0x7F));
    ASSERT_EQ_INT(31, (int)pixel_font_glyph_index((char)0xFF));
}

TEST(test_pixel_font_metrics) {
    ASSERT_EQ_INT(0, pixel_font_advance(0u, 1u));
    ASSERT_EQ_INT(5, pixel_font_advance(1u, 0u));
    ASSERT_EQ_INT(6, pixel_font_advance(1u, 1u));
    ASSERT_EQ_INT(12, pixel_font_advance(2u, 1u));
    ASSERT_EQ_INT(13, pixel_font_advance(1u, 20u)); /* tracking clamps to 8 */

    ASSERT_EQ_INT(0, pixel_font_text_width("", 1u, 1u));
    ASSERT_EQ_INT(0, pixel_font_text_width(NULL, 1u, 1u));
    ASSERT_EQ_INT(0, pixel_font_text_width("A", 0u, 1u));
    ASSERT_EQ_INT(5, pixel_font_text_width("A", 1u, 1u));
    ASSERT_EQ_INT(10, pixel_font_text_width("A", 2u, 1u));
    ASSERT_EQ_INT(11, pixel_font_text_width("AB", 1u, 1u));
    ASSERT_EQ_INT(22, pixel_font_text_width("AB", 2u, 1u));
    ASSERT_EQ_INT(10, pixel_font_text_width("AB", 1u, 0u));
    ASSERT_EQ_INT(18, pixel_font_text_width("AB", 1u, 20u));

    ASSERT_EQ_INT(0, pixel_font_text_height(0u));
    ASSERT_EQ_INT(7, pixel_font_text_height(1u));
    ASSERT_EQ_INT(14, pixel_font_text_height(2u));
    ASSERT_EQ_INT(28, pixel_font_text_height(4u));
}

void nf_suite_m7_visual_identity_run(void) {
    printf("M7 visual identity:\n");
    RUN_TEST(test_palette_exact_values_and_pins);
    RUN_TEST(test_visual_color_invalid_returns_night_void);
    RUN_TEST(test_visual_mix_rgba);
    RUN_TEST(test_visual_scale_rgba);
    RUN_TEST(test_visual_hash_determinism_and_mix);
    RUN_TEST(test_visual_unit_f32);
    RUN_TEST(test_visual_flicker_bounds_and_determinism);
    RUN_TEST(test_visual_sine_table);
    RUN_TEST(test_visual_orbit);
    RUN_TEST(test_visual_approach);
    RUN_TEST(test_visual_compass);
    RUN_TEST(test_visual_fade_in);
    RUN_TEST(test_decor_pins_and_determinism);
    RUN_TEST(test_decor_invariants_bounds_props_spacing);
    RUN_TEST(test_decor_cap_edges_no_out_of_range_writes);
    RUN_TEST(test_decor_menu_props_null);
    RUN_TEST(test_pixel_font_pins_and_coverage);
    RUN_TEST(test_pixel_font_fallback_and_indices);
    RUN_TEST(test_pixel_font_metrics);
}
