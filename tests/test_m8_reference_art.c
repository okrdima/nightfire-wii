/* test_m8_reference_art.c — M8 host tests (contracts/core-api.md).
 *
 * Pure-core only: palette extension, carried-bundle helper, and decor
 * layout extension. No platform headers.
 */
#include "test_harness.h"

#include <stddef.h>
#include <math.h>
#include <string.h>

#include "decor_layout.h"
#include "visual_motion.h"
#include "visual_theme.h"

/* ---- palette extension -------------------------------------------------- */

static const u32 k_m8_m7_roles[17] = {
    0x06090FFF, 0x0B1018FF, 0x1B2430FF, 0x7A3E1FFF,
    0xFF7A2FFF, 0xFFB347FF, 0xFFE08AFF, 0x6B4226FF,
    0x3B2416FF, 0x4A4F55FF, 0xE7834FFF, 0x090A12FF,
    0xFF5A2AFF, 0xF2E6C8FF, 0xE7834FFF, 0x0B1018D9,
    0x1B2430FF
};

static const u32 k_m8_new_roles[15] = {
    0xD96B2BFF, 0xE8B56AFF, 0x4B4B33FF, 0x2B1D14FF,
    0x6E4B2AFF, 0xC9B48CFF, 0xC98F6BFF, 0x7E3A1CFF,
    0x2A2E3AFF, 0x161A24FF, 0x244230FF, 0x132A20FF,
    0x33241AFF, 0x1E1B1DFF, 0x6B707AFF
};

TEST(test_m8_palette_roles_and_m7_stability) {
    ASSERT_EQ_INT(36, VISUAL_ROLE_COUNT);
    ASSERT_EQ_INT(144, (int)sizeof(VisualPalette));
    const VisualPalette *p = visual_palette();
    ASSERT_TRUE(p != NULL);
    for (int i = 0; i < 17; i++) {
        ASSERT_EQ_U32(k_m8_m7_roles[i], p->rgba[i]);
        ASSERT_EQ_U32(k_m8_m7_roles[i], visual_color((VisualRole)i));
    }
    for (int i = 0; i < 15; i++) {
        ASSERT_EQ_U32(k_m8_new_roles[i], p->rgba[17 + i]);
        ASSERT_EQ_U32(k_m8_new_roles[i], visual_color((VisualRole)(17 + i)));
    }
    ASSERT_EQ_U32(0xD96B2BFF, visual_color(VISUAL_ROLE_HERO_PARKA));
    ASSERT_EQ_U32(0xE8B56AFF, visual_color(VISUAL_ROLE_HERO_COLLAR));
    ASSERT_EQ_U32(0x4B4B33FF, visual_color(VISUAL_ROLE_HERO_TROUSER));
    ASSERT_EQ_U32(0x2B1D14FF, visual_color(VISUAL_ROLE_HERO_BOOT));
    ASSERT_EQ_U32(0x6E4B2AFF, visual_color(VISUAL_ROLE_HERO_PACK));
    ASSERT_EQ_U32(0xC9B48CFF, visual_color(VISUAL_ROLE_HERO_BEDROLL));
    ASSERT_EQ_U32(0xC98F6BFF, visual_color(VISUAL_ROLE_HERO_SKIN));
    ASSERT_EQ_U32(0x7E3A1CFF, visual_color(VISUAL_ROLE_HERO_CAP));
    ASSERT_EQ_U32(0x2A2E3AFF, visual_color(VISUAL_ROLE_ENEMY_STONE));
    ASSERT_EQ_U32(0x161A24FF, visual_color(VISUAL_ROLE_ENEMY_STONE_DARK));
    ASSERT_EQ_U32(0x244230FF, visual_color(VISUAL_ROLE_PINE_LIGHT));
    ASSERT_EQ_U32(0x132A20FF, visual_color(VISUAL_ROLE_PINE_DARK));
    ASSERT_EQ_U32(0x33241AFF, visual_color(VISUAL_ROLE_BARK));
    ASSERT_EQ_U32(0x1E1B1DFF, visual_color(VISUAL_ROLE_ASH));
    ASSERT_EQ_U32(0x6B707AFF, visual_color(VISUAL_ROLE_SMOKE));
    /* M9 appended 4 roles (32..35); M7/M8 values above unchanged. */
    ASSERT_EQ_U32(0x0E1A20FF, visual_color(VISUAL_ROLE_FOREST_RIDGE));
    ASSERT_EQ_U32(0x1C3A2AFF, visual_color(VISUAL_ROLE_UNDERSTORY));
    ASSERT_EQ_U32(0xE9D3A1FF, visual_color(VISUAL_ROLE_PICKUP_CUE));
    ASSERT_EQ_U32(0x8C4A28FF, visual_color(VISUAL_ROLE_UI_PANEL_EDGE));
    /* Invalid-role behavior unchanged. */
    ASSERT_EQ_U32(0x06090FFF, visual_color((VisualRole)VISUAL_ROLE_COUNT));
    ASSERT_EQ_U32(0x06090FFF, visual_color((VisualRole)-1));
}

/* ---- carried bundle ----------------------------------------------------- */

TEST(test_m8_visual_bundle_sticks) {
    ASSERT_EQ_U32(0u, visual_bundle_sticks(0u, 8u));
    ASSERT_EQ_U32(1u, visual_bundle_sticks(1u, 8u));
    ASSERT_EQ_U32(2u, visual_bundle_sticks(4u, 8u));
    ASSERT_EQ_U32(4u, visual_bundle_sticks(8u, 8u));
    ASSERT_EQ_U32(4u, visual_bundle_sticks(99u, 8u));
    ASSERT_EQ_U32(0u, visual_bundle_sticks(0u, 0u));
    ASSERT_EQ_U32(0u, visual_bundle_sticks(5u, 0u));
    ASSERT_EQ_U32(1u, visual_bundle_sticks(1u, 1u));
    /* M9: default limit 3 now shows the exact carried count. */
    ASSERT_EQ_U32(0u, visual_bundle_sticks(0u, 3u));
    ASSERT_EQ_U32(1u, visual_bundle_sticks(1u, 3u));
    ASSERT_EQ_U32(2u, visual_bundle_sticks(2u, 3u));
    ASSERT_EQ_U32(3u, visual_bundle_sticks(3u, 3u));
    ASSERT_EQ_U32(3u, visual_bundle_sticks(99u, 3u));

    for (u32 limit = 1u; limit <= 16u; limit++) {
        u32 prev = 0u;
        for (u32 carried = 0u; carried <= limit + 2u; carried++) {
            const u32 sticks = visual_bundle_sticks(carried, limit);
            ASSERT_TRUE(sticks <= 4u);
            ASSERT_TRUE(sticks >= prev);
            ASSERT_EQ_U32(sticks, visual_bundle_sticks(carried, limit));
            prev = sticks;
        }
        /* M9: limits <= 4 map exactly (limit sticks); larger limits reach 4. */
        if (limit <= 4u)
            ASSERT_EQ_U32(limit, visual_bundle_sticks(limit, limit));
        else
            ASSERT_EQ_U32(4u, visual_bundle_sticks(limit, limit));
    }
}


/* ---- Stage 2 decor layout extension ------------------------------------ */

static StaticProp m8_prop(f32 x, f32 z, u16 kind, u8 active) {
    StaticProp p;
    p.x = x;
    p.z = z;
    p.kind = kind;
    p.active = active;
    p.respawn_timer = 0u;
    return p;
}

static bool m8_is_inner_kind(u8 kind) {
    return kind == (u8)DECOR_GRASS || kind == (u8)DECOR_FERN ||
           kind == (u8)DECOR_MUSHROOM || kind == (u8)DECOR_ROCK;
}

TEST(test_m8_decor_pins_and_menu_pine_ring) {
    ASSERT_EQ_INT(192, MAX_DECOR);
    ASSERT_EQ_INT(180, DECOR_TARGET_COUNT);
    ASSERT_EQ_INT(9, DECOR_KIND_COUNT);
    ASSERT_EQ_INT(48, DECOR_PINE_RING_COUNT);
    ASSERT_EQ_F(0.68, DECOR_PINE_RING_MIN_FRAC);
    ASSERT_EQ_F(0.94, DECOR_PINE_RING_MAX_FRAC);
    ASSERT_EQ_F(6.0, DECOR_INNER_CLEAR_RADIUS);

    static DecorInstance a[MAX_DECOR];
    static DecorInstance b[MAX_DECOR];
    const f32 half = 30.0f;
    const u32 seed = 0x4E465749u;
    const u32 na = decor_layout_generate(a, MAX_DECOR, seed, half, NULL, 0u);
    const u32 nb = decor_layout_generate(b, MAX_DECOR, seed, half, NULL, 0u);
    ASSERT_EQ_U32(na, nb);
    ASSERT_MEM_EQ(a, b, sizeof(a));
    ASSERT_TRUE(na >= (u32)DECOR_PINE_RING_COUNT);
    ASSERT_TRUE(na <= (u32)DECOR_TARGET_COUNT);

    static DecorInstance c[MAX_DECOR];
    const u32 nc = decor_layout_generate(c, MAX_DECOR, seed + 1u, half,
                                         NULL, 0u);
    ASSERT_TRUE(nc > 0u);
    ASSERT_TRUE(memcmp(a, c, sizeof(a)) != 0);

    /* First 48 slots form the active outer pine ring, all quadrants. */
    int quad[4] = { 0, 0, 0, 0 };
    for (u32 i = 0u; i < (u32)DECOR_PINE_RING_COUNT; i++) {
        ASSERT_EQ_INT(1, (int)a[i].active);
        ASSERT_EQ_INT((int)DECOR_PINE, (int)a[i].kind);
        const f32 r = sqrtf(a[i].x * a[i].x + a[i].z * a[i].z);
        ASSERT_TRUE(r >= DECOR_PINE_RING_MIN_FRAC * half - 1e-3f);
        ASSERT_TRUE(r <= DECOR_PINE_RING_MAX_FRAC * half + 1e-3f);
        const int qi = (a[i].x >= 0.0f ? 1 : 0) +
                       (a[i].z >= 0.0f ? 2 : 0);
        quad[qi]++;
    }
    for (int q = 0; q < 4; q++)
        ASSERT_TRUE(quad[q] > 0);

    /* Unused entries beyond target are zeroed/inactive. */
    for (u32 i = (u32)DECOR_TARGET_COUNT; i < (u32)MAX_DECOR; i++) {
        ASSERT_EQ_INT(0, (int)a[i].active);
        ASSERT_EQ_F(0.0, a[i].x);
        ASSERT_EQ_F(0.0, a[i].z);
        ASSERT_EQ_F(0.0, a[i].scale);
    }
}

TEST(test_m8_decor_invariants_and_kind_ranges) {
    StaticProp props[MAX_PROPS];
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++)
        props[i] = m8_prop(0.0f, 0.0f, 0u, 0u);
    for (u32 i = 0u; i < 24u; i++) {
        const f32 ang = (f32)i * 0.2617994f;
        props[i] = m8_prop(cosf(ang) * 14.0f, sinf(ang) * 14.0f,
                          (u16)(i & 1u), 1u);
    }

    static DecorInstance d[MAX_DECOR];
    const f32 half = 30.0f;
    const f32 limit = half - DECOR_EDGE_MARGIN;
    const u32 n = decor_layout_generate(d, MAX_DECOR, 12345u, half,
                                        props, (u32)MAX_PROPS);
    ASSERT_TRUE(n > 0u && n <= (u32)DECOR_TARGET_COUNT);

    u32 active = 0u;
    u32 lanterns = 0u;
    u32 fallen_logs = 0u;
    for (u32 i = 0u; i < (u32)MAX_DECOR; i++) {
        ASSERT_TRUE(d[i].kind < (u8)DECOR_KIND_COUNT);
        ASSERT_TRUE(d[i].variant <= 3u);
        ASSERT_TRUE(d[i].active == 0u || d[i].active == 1u);
        if (!d[i].active) {
            if (i >= n) {
                ASSERT_EQ_F(0.0, d[i].x);
                ASSERT_EQ_F(0.0, d[i].z);
                ASSERT_EQ_F(0.0, d[i].scale);
            }
            continue;
        }
        active++;
        const f32 r2 = d[i].x * d[i].x + d[i].z * d[i].z;
        const f32 r = sqrtf(r2);
        ASSERT_TRUE(d[i].yaw_deg >= 0.0f && d[i].yaw_deg <= 360.0f);
        ASSERT_TRUE(d[i].scale >= 0.5f - 1e-5f &&
                    d[i].scale <= 1.4f + 1e-5f);
        if (d[i].kind == (u8)DECOR_LANTERN)
            lanterns++;
        /* M9: ridge is outside playable bounds and exempt from non-ridge
         * placement invariants (covered in test_m9_polish). */
        if (d[i].kind == (u8)DECOR_RIDGE)
            continue;
        ASSERT_TRUE(d[i].x >= -limit - 1e-4f && d[i].x <= limit + 1e-4f);
        ASSERT_TRUE(d[i].z >= -limit - 1e-4f && d[i].z <= limit + 1e-4f);
        ASSERT_TRUE(r2 >= DECOR_INNER_CLEAR_RADIUS * DECOR_INNER_CLEAR_RADIUS -
                             1e-4f);
        for (u32 p = 0u; p < 24u; p++) {
            if (!props[p].active)
                continue;
            const f32 dx = d[i].x - props[p].x;
            const f32 dz = d[i].z - props[p].z;
            ASSERT_TRUE(dx * dx + dz * dz >=
                        DECOR_PROP_CLEARANCE * DECOR_PROP_CLEARANCE - 1e-3f);
        }
        for (u32 k = 0u; k < i; k++) {
            if (!d[k].active || d[k].kind == (u8)DECOR_RIDGE)
                continue;
            const f32 dx = d[i].x - d[k].x;
            const f32 dz = d[i].z - d[k].z;
            ASSERT_TRUE(dx * dx + dz * dz >=
                        DECOR_MIN_SPACING * DECOR_MIN_SPACING - 1e-3f);
        }
        if (d[i].kind == (u8)DECOR_FALLEN_LOG) {
            fallen_logs++;
            ASSERT_TRUE(r >= 0.38f * half - 1e-3f);
        }
        if (r < 0.38f * half)
            ASSERT_TRUE(m8_is_inner_kind(d[i].kind));
        if (d[i].kind == (u8)DECOR_PINE)
            ASSERT_TRUE(r >= 0.42f * half - 1e-3f);
    }
    ASSERT_EQ_U32(n, active);
    ASSERT_TRUE(lanterns <= 4u);

    /* Fallen logs appear across seeds (always outside the inner band). */
    u32 log_seeds = 0u;
    for (u32 seed = 1u; seed <= 12u; seed++) {
        static DecorInstance s[MAX_DECOR];
        const u32 sn = decor_layout_generate(s, MAX_DECOR, seed * 977u,
                                             half, NULL, 0u);
        ASSERT_TRUE(sn <= (u32)DECOR_TARGET_COUNT);
        bool found = false;
        for (u32 i = 0u; i < sn; i++) {
            if (!s[i].active)
                continue;
            if (s[i].kind == (u8)DECOR_FALLEN_LOG) {
                const f32 r = sqrtf(s[i].x * s[i].x + s[i].z * s[i].z);
                ASSERT_TRUE(r >= 0.38f * half - 1e-3f);
                found = true;
            }
            if (sqrtf(s[i].x * s[i].x + s[i].z * s[i].z) < 0.38f * half)
                ASSERT_TRUE(m8_is_inner_kind(s[i].kind));
        }
        if (found)
            log_seeds++;
    }
    ASSERT_TRUE(log_seeds > 0u);
    (void)fallen_logs;
}

TEST(test_m8_decor_capacity_edges_and_no_outside_writes) {
    struct {
        u32 before;
        DecorInstance data[MAX_DECOR];
        u32 after;
    } box;
    box.before = 0xDEADBEEFu;
    box.after = 0xCAFEBABEu;

    static const u32 caps[] = { 0u, 1u, 8u, 48u, (u32)MAX_DECOR };
    for (u32 ci = 0u; ci < (u32)(sizeof(caps) / sizeof(caps[0])); ci++) {
        memset(box.data, 0xA5, sizeof(box.data));
        const u32 cap = caps[ci];
        const u32 n = decor_layout_generate(box.data, cap, 0x4E465749u,
                                            30.0f, NULL, 0u);
        ASSERT_TRUE(n <= cap);
        ASSERT_TRUE(n <= (u32)DECOR_TARGET_COUNT);
        ASSERT_EQ_U32(0xDEADBEEFu, box.before);
        ASSERT_EQ_U32(0xCAFEBABEu, box.after);
        for (u32 i = 0u; i < cap; i++) {
            if (box.data[i].active)
                continue;
            ASSERT_EQ_F(0.0, box.data[i].x);
            ASSERT_EQ_F(0.0, box.data[i].z);
            ASSERT_EQ_F(0.0, box.data[i].scale);
            ASSERT_EQ_INT(0, (int)box.data[i].kind);
            ASSERT_EQ_INT(0, (int)box.data[i].variant);
            ASSERT_EQ_INT(0, (int)box.data[i].pad);
        }
        if (cap < (u32)MAX_DECOR) {
            ASSERT_EQ_INT(0xA5,
                          (int)((const u8 *)&box.data[cap])[0]);
        }
        if (cap == 48u) {
            for (u32 i = 0u; i < 48u; i++) {
                ASSERT_EQ_INT(1, (int)box.data[i].active);
                ASSERT_EQ_INT((int)DECOR_PINE, (int)box.data[i].kind);
            }
        }
    }
    ASSERT_EQ_U32(0u, decor_layout_generate(NULL, 10u, 1u, 30.0f, NULL, 0u));
    ASSERT_EQ_U32(0u, decor_layout_generate(box.data, 0u, 1u, 30.0f,
                                            NULL, 0u));
}

void nf_suite_m8_reference_art_run(void) {
    printf("M8 reference art:\n");
    RUN_TEST(test_m8_palette_roles_and_m7_stability);
    RUN_TEST(test_m8_visual_bundle_sticks);
    RUN_TEST(test_m8_decor_pins_and_menu_pine_ring);
    RUN_TEST(test_m8_decor_invariants_and_kind_ranges);
    RUN_TEST(test_m8_decor_capacity_edges_and_no_outside_writes);
}
