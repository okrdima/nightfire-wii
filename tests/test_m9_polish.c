/* test_m9_polish.c — M9 host tests (contracts/core-api.md).
 *
 * Pure-core only: palette extension, decor layers, balance/pacing, bundle
 * mapping, interaction target, enemy catch/theft and feedback. No platform
 * headers.
 */
#include "test_harness.h"

#include <stddef.h>
#include <math.h>
#include <string.h>

#include "audio.h"
#include "balance_config.h"
#include "core_types.h"
#include "decor_layout.h"
#include "elephant_state.h"
#include "enemy.h"
#include "game_flow.h"
#include "game_mode.h"
#include "goldfish_ctx.h"
#include "sim.h"
#include "theft.h"
#include "visual_motion.h"
#include "visual_theme.h"
#include "wood_gathering.h"

/* ---- palette extension (36 roles / 144 bytes) --------------------------- */

static const u32 k_m9_roles[36] = {
    0x06090FFF, /* NIGHT_VOID         */
    0x0B1018FF, /* GROUND_SHADOW      */
    0x1B2430FF, /* AMBIENT_NIGHT      */
    0x7A3E1FFF, /* FIRELIT_GROUND     */
    0xFF7A2FFF, /* FIRE_ORANGE        */
    0xFFB347FF, /* FIRE_AMBER         */
    0xFFE08AFF, /* FIRE_CORE          */
    0x6B4226FF, /* WOOD               */
    0x3B2416FF, /* WOOD_DARK          */
    0x4A4F55FF, /* STONE              */
    0xE7834FFF, /* PLAYER             */
    0x090A12FF, /* ENEMY_BODY         */
    0xFF5A2AFF, /* ENEMY_EYES         */
    0xF2E6C8FF, /* UI_CREAM           */
    0xE7834FFF, /* UI_ACCENT          */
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
};

TEST(test_m9_palette_36_roles_exact) {
    ASSERT_EQ_INT(36, VISUAL_ROLE_COUNT);
    ASSERT_EQ_INT(144, (int)sizeof(VisualPalette));
    ASSERT_EQ_INT(32, (int)VISUAL_ROLE_FOREST_RIDGE);
    ASSERT_EQ_INT(33, (int)VISUAL_ROLE_UNDERSTORY);
    ASSERT_EQ_INT(34, (int)VISUAL_ROLE_PICKUP_CUE);
    ASSERT_EQ_INT(35, (int)VISUAL_ROLE_UI_PANEL_EDGE);

    const VisualPalette *p = visual_palette();
    ASSERT_TRUE(p != NULL);
    ASSERT_TRUE(p == visual_palette());
    for (int i = 0; i < 36; i++) {
        ASSERT_EQ_U32(k_m9_roles[i], p->rgba[i]);
        ASSERT_EQ_U32(k_m9_roles[i], visual_color((VisualRole)i));
    }
    /* Invalid-role behavior unchanged. */
    ASSERT_EQ_U32(0x06090FFF, visual_color((VisualRole)VISUAL_ROLE_COUNT));
    ASSERT_EQ_U32(0x06090FFF, visual_color((VisualRole)-1));
    ASSERT_EQ_U32(0x06090FFF, visual_color((VisualRole)999));
}

/* ---- Stage 1 decor extension (192/180/9, ridge, mid wall, ferns) -------- */

static StaticProp m9_prop(f32 x, f32 z, u16 kind, u8 active) {
    StaticProp p;
    p.x = x;
    p.z = z;
    p.kind = kind;
    p.active = active;
    p.respawn_timer = 0u;
    return p;
}

static bool m9_is_inner_kind(u8 kind) {
    return kind == (u8)DECOR_GRASS || kind == (u8)DECOR_FERN ||
           kind == (u8)DECOR_MUSHROOM || kind == (u8)DECOR_ROCK;
}

static int m9_sector40(f32 x, f32 z) {
    const f32 tau = 6.283185307179586f;
    f32 a = atan2f(z, x);
    if (a < 0.0f)
        a += tau;
    int s = (int)floorf(a / (tau / 40.0f));
    if (s < 0)
        s = 0;
    if (s > 39)
        s = 39;
    return s;
}

static bool m9_sector_skipped(int s) {
    return s == 0 || s == 10 || s == 20 || s == 30;
}

TEST(test_m9_decor_pins_and_determinism) {
    ASSERT_EQ_INT(192, MAX_DECOR);
    ASSERT_EQ_INT(180, DECOR_TARGET_COUNT);
    ASSERT_EQ_INT(9, DECOR_KIND_COUNT);
    ASSERT_EQ_INT(7, (int)DECOR_FERN);
    ASSERT_EQ_INT(8, (int)DECOR_RIDGE);
    ASSERT_EQ_INT(48, DECOR_PINE_RING_COUNT);
    ASSERT_EQ_F(0.68, DECOR_PINE_RING_MIN_FRAC);
    ASSERT_EQ_F(0.94, DECOR_PINE_RING_MAX_FRAC);
    ASSERT_EQ_INT(36, DECOR_MID_PINE_COUNT);
    ASSERT_EQ_F(0.42, DECOR_MID_PINE_MIN_FRAC);
    ASSERT_EQ_F(0.68, DECOR_MID_PINE_MAX_FRAC);
    ASSERT_EQ_INT(24, DECOR_RIDGE_COUNT);
    ASSERT_EQ_F(0.98, DECOR_RIDGE_MIN_FRAC);
    ASSERT_EQ_F(1.35, DECOR_RIDGE_MAX_FRAC);
    ASSERT_EQ_F(3.0, DECOR_RIDGE_MIN_SPACING);
    ASSERT_EQ_INT(20, (int)sizeof(DecorInstance));
    ASSERT_EQ_F(6.0, DECOR_INNER_CLEAR_RADIUS);
    ASSERT_EQ_F(2.5, DECOR_PROP_CLEARANCE);
    ASSERT_EQ_F(1.6, DECOR_MIN_SPACING);
    ASSERT_EQ_F(1.0, DECOR_EDGE_MARGIN);
    ASSERT_EQ_INT(24, DECOR_MAX_ATTEMPTS);

    static DecorInstance a[MAX_DECOR];
    static DecorInstance b[MAX_DECOR];
    static DecorInstance c[MAX_DECOR];
    const f32 half = 30.0f;
    const u32 seed = 0x4E465749u;
    const u32 na = decor_layout_generate(a, MAX_DECOR, seed, half, NULL, 0u);
    const u32 nb = decor_layout_generate(b, MAX_DECOR, seed, half, NULL, 0u);
    ASSERT_EQ_U32(na, nb);
    ASSERT_TRUE(na >= 108u);
    ASSERT_TRUE(na <= (u32)DECOR_TARGET_COUNT);
    ASSERT_MEM_EQ(a, b, sizeof(a));

    /* props==NULL treats prop_count as zero. */
    const u32 nn = decor_layout_generate(c, MAX_DECOR, seed, half, NULL,
                                         999u);
    ASSERT_EQ_U32(na, nn);
    ASSERT_MEM_EQ(a, c, sizeof(a));

    /* Different seed varies deterministically. */
    const u32 nc = decor_layout_generate(c, MAX_DECOR, seed + 1u, half,
                                         NULL, 0u);
    ASSERT_TRUE(nc > 0u);
    ASSERT_TRUE(memcmp(a, c, sizeof(a)) != 0);
}

TEST(test_m9_decor_phases_rings_ridge_lane_gaps) {
    static DecorInstance d[MAX_DECOR];
    const f32 half = 30.0f;
    const f32 limit = half - DECOR_EDGE_MARGIN;
    const u32 n = decor_layout_generate(d, MAX_DECOR, 0x4E465749u, half,
                                        NULL, 0u);
    ASSERT_TRUE(n >= 108u);
    ASSERT_TRUE(n <= (u32)DECOR_TARGET_COUNT);

    /* Phase A: complete 48-pine outer ring in slots 0..47. */
    for (u32 i = 0u; i < (u32)DECOR_PINE_RING_COUNT; i++) {
        ASSERT_EQ_INT(1, (int)d[i].active);
        ASSERT_EQ_INT((int)DECOR_PINE, (int)d[i].kind);
        const f32 r = sqrtf(d[i].x * d[i].x + d[i].z * d[i].z);
        ASSERT_TRUE(r >= DECOR_PINE_RING_MIN_FRAC * half - 1e-3f);
        ASSERT_TRUE(r <= DECOR_PINE_RING_MAX_FRAC * half + 1e-3f);
    }

    /* Phase B: 36 mid-wall pines in slots 48..83, 40 sectors minus
     * cardinal lanes 0/10/20/30. */
    for (u32 i = (u32)DECOR_PINE_RING_COUNT;
         i < (u32)(DECOR_PINE_RING_COUNT + DECOR_MID_PINE_COUNT); i++) {
        ASSERT_EQ_INT(1, (int)d[i].active);
        ASSERT_EQ_INT((int)DECOR_PINE, (int)d[i].kind);
        const f32 r = sqrtf(d[i].x * d[i].x + d[i].z * d[i].z);
        ASSERT_TRUE(r >= DECOR_MID_PINE_MIN_FRAC * half - 1e-3f);
        ASSERT_TRUE(r <= DECOR_MID_PINE_MAX_FRAC * half + 1e-3f);
        const int s = m9_sector40(d[i].x, d[i].z);
        ASSERT_TRUE(!m9_sector_skipped(s));
    }

    /* Phase C: 24 ridge silhouettes in slots 84..107, annulus
     * [0.98,1.35]*half with pair spacing >= 3.0. */
    const u32 ridge_start =
        (u32)(DECOR_PINE_RING_COUNT + DECOR_MID_PINE_COUNT);
    for (u32 i = ridge_start; i < ridge_start + (u32)DECOR_RIDGE_COUNT;
         i++) {
        ASSERT_EQ_INT(1, (int)d[i].active);
        ASSERT_EQ_INT((int)DECOR_RIDGE, (int)d[i].kind);
        const f32 r = sqrtf(d[i].x * d[i].x + d[i].z * d[i].z);
        ASSERT_TRUE(r >= DECOR_RIDGE_MIN_FRAC * half - 1e-3f);
        ASSERT_TRUE(r <= DECOR_RIDGE_MAX_FRAC * half + 1e-3f);
        ASSERT_TRUE(d[i].yaw_deg >= 0.0f && d[i].yaw_deg <= 360.0f);
        ASSERT_TRUE(d[i].scale >= 0.5f - 1e-5f &&
                    d[i].scale <= 1.4f + 1e-5f);
        for (u32 k = ridge_start; k < i; k++) {
            ASSERT_EQ_INT(1, (int)d[k].active);
            const f32 dx = d[i].x - d[k].x;
            const f32 dz = d[i].z - d[k].z;
            ASSERT_TRUE(dx * dx + dz * dz >=
                        DECOR_RIDGE_MIN_SPACING * DECOR_RIDGE_MIN_SPACING -
                            1e-3f);
        }
    }

    /* Phase D: scatter slots after ridge, never ridge; ferns allowed. */
    u32 active = 0u;
    u32 ferns = 0u;
    for (u32 i = 0u; i < n; i++) {
        if (!d[i].active)
            continue;
        active++;
        if (d[i].kind == (u8)DECOR_FERN)
            ferns++;
        if (i >= ridge_start + (u32)DECOR_RIDGE_COUNT)
            ASSERT_TRUE(d[i].kind != (u8)DECOR_RIDGE);
        /* Only ridge may lie outside playable bounds. */
        const bool outside = d[i].x < -limit - 1e-4f ||
                             d[i].x > limit + 1e-4f ||
                             d[i].z < -limit - 1e-4f ||
                             d[i].z > limit + 1e-4f;
        if (outside)
            ASSERT_EQ_INT((int)DECOR_RIDGE, (int)d[i].kind);
    }
    ASSERT_EQ_U32(n, active);
    ASSERT_TRUE(ferns > 0u);
}

TEST(test_m9_decor_nonridge_invariants_kinds_and_fern_inner) {
    StaticProp props[MAX_PROPS];
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++)
        props[i] = m9_prop(0.0f, 0.0f, 0u, 0u);
    for (u32 i = 0u; i < 24u; i++) {
        const f32 ang = (f32)i * 0.2617994f;
        props[i] = m9_prop(cosf(ang) * 14.0f, sinf(ang) * 14.0f,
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
    for (u32 i = 0u; i < n; i++) {
        if (!d[i].active)
            continue;
        active++;
        ASSERT_TRUE(d[i].kind < (u8)DECOR_KIND_COUNT);
        ASSERT_TRUE(d[i].variant <= 3u);
        ASSERT_TRUE(d[i].yaw_deg >= 0.0f && d[i].yaw_deg <= 360.0f);
        ASSERT_TRUE(d[i].scale >= 0.5f - 1e-5f &&
                    d[i].scale <= 1.4f + 1e-5f);
        const f32 r2 = d[i].x * d[i].x + d[i].z * d[i].z;
        const f32 r = sqrtf(r2);
        if (d[i].kind == (u8)DECOR_RIDGE) {
            ASSERT_TRUE(r >= DECOR_RIDGE_MIN_FRAC * half - 1e-3f);
            ASSERT_TRUE(r <= DECOR_RIDGE_MAX_FRAC * half + 1e-3f);
            for (u32 k = 0u; k < i; k++) {
                if (!d[k].active || d[k].kind != (u8)DECOR_RIDGE)
                    continue;
                const f32 dx = d[i].x - d[k].x;
                const f32 dz = d[i].z - d[k].z;
                ASSERT_TRUE(dx * dx + dz * dz >=
                            DECOR_RIDGE_MIN_SPACING *
                                DECOR_RIDGE_MIN_SPACING - 1e-3f);
            }
            continue;
        }
        ASSERT_TRUE(d[i].x >= -limit - 1e-4f && d[i].x <= limit + 1e-4f);
        ASSERT_TRUE(d[i].z >= -limit - 1e-4f && d[i].z <= limit + 1e-4f);
        ASSERT_TRUE(r2 >= DECOR_INNER_CLEAR_RADIUS *
                              DECOR_INNER_CLEAR_RADIUS - 1e-4f);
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
        if (d[i].kind == (u8)DECOR_LANTERN)
            lanterns++;
        if (r < 0.38f * half) {
            ASSERT_TRUE(m9_is_inner_kind(d[i].kind));
            if (d[i].kind == (u8)DECOR_ROCK)
                ASSERT_TRUE(d[i].scale <= 0.95f + 1e-5f);
        }
        if (d[i].kind == (u8)DECOR_FALLEN_LOG)
            ASSERT_TRUE(r >= 0.38f * half - 1e-3f);
        if (d[i].kind == (u8)DECOR_PINE)
            ASSERT_TRUE(r >= DECOR_MID_PINE_MIN_FRAC * half - 1e-3f);
    }
    ASSERT_EQ_U32(n, active);
    ASSERT_TRUE(lanterns <= 4u);

    /* Inner-band rules hold across seeds; ferns can appear in the inner band. */
    bool inner_fern = false;
    for (u32 seed = 1u; seed <= 64u && !inner_fern; seed++) {
        static DecorInstance s[MAX_DECOR];
        const u32 sn = decor_layout_generate(s, MAX_DECOR, seed * 977u,
                                             half, NULL, 0u);
        ASSERT_TRUE(sn <= (u32)DECOR_TARGET_COUNT);
        u32 slanterns = 0u;
        for (u32 i = 0u; i < sn; i++) {
            if (!s[i].active)
                continue;
            if (s[i].kind == (u8)DECOR_RIDGE)
                continue;
            const f32 r = sqrtf(s[i].x * s[i].x + s[i].z * s[i].z);
            if (r < 0.38f * half) {
                ASSERT_TRUE(m9_is_inner_kind(s[i].kind));
                if (s[i].kind == (u8)DECOR_ROCK)
                    ASSERT_TRUE(s[i].scale <= 0.95f + 1e-5f);
                if (s[i].kind == (u8)DECOR_FERN)
                    inner_fern = true;
            }
            if (s[i].kind == (u8)DECOR_LANTERN)
                slanterns++;
        }
        ASSERT_TRUE(slanterns <= 4u);
    }
    ASSERT_TRUE(inner_fern);
}

TEST(test_m9_decor_capacity_edges_no_outside_writes) {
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
            ASSERT_TRUE(box.data[i].active == 0u ||
                        box.data[i].active == 1u);
            if (box.data[i].active)
                continue;
            ASSERT_EQ_F(0.0, box.data[i].x);
            ASSERT_EQ_F(0.0, box.data[i].z);
            ASSERT_EQ_F(0.0, box.data[i].yaw_deg);
            ASSERT_EQ_F(0.0, box.data[i].scale);
            ASSERT_EQ_INT(0, (int)box.data[i].kind);
            ASSERT_EQ_INT(0, (int)box.data[i].variant);
            ASSERT_EQ_INT(0, (int)box.data[i].pad);
        }
        if (cap < (u32)MAX_DECOR) {
            ASSERT_EQ_INT(0xA5, (int)((const u8 *)&box.data[cap])[0]);
        }
        if (cap == 48u) {
            for (u32 i = 0u; i < 48u; i++) {
                ASSERT_EQ_INT(1, (int)box.data[i].active);
                ASSERT_EQ_INT((int)DECOR_PINE, (int)box.data[i].kind);
            }
        }
        if (cap == (u32)MAX_DECOR) {
            for (u32 i = (u32)DECOR_TARGET_COUNT; i < (u32)MAX_DECOR;
                 i++) {
                ASSERT_EQ_INT(0, (int)box.data[i].active);
                ASSERT_EQ_F(0.0, box.data[i].x);
                ASSERT_EQ_F(0.0, box.data[i].z);
                ASSERT_EQ_F(0.0, box.data[i].scale);
            }
        }
    }
    ASSERT_EQ_U32(0u, decor_layout_generate(NULL, 10u, 1u, 30.0f, NULL, 0u));
    ASSERT_EQ_U32(0u, decor_layout_generate(box.data, 0u, 1u, 30.0f,
                                            NULL, 0u));
}

/* ---- Stage 2 carried bundle mapping (contract core-api §7) -------------- */

TEST(test_m9_visual_bundle_sticks_mapping) {
    static const u32 k_limit8[9] = { 0u, 1u, 1u, 1u, 2u, 2u, 3u, 3u, 4u };
    static const u32 k_limit3[5] = { 0u, 1u, 2u, 3u, 3u };
    static const u32 k_limit4[6] = { 0u, 1u, 2u, 3u, 4u, 4u };

    /* Zero on either argument => hidden. */
    ASSERT_EQ_U32(0u, visual_bundle_sticks(0u, 8u));
    ASSERT_EQ_U32(0u, visual_bundle_sticks(0u, 3u));
    ASSERT_EQ_U32(0u, visual_bundle_sticks(5u, 0u));
    ASSERT_EQ_U32(0u, visual_bundle_sticks(0u, 0u));

    /* Default carry_limit 3 shows the exact 0/1/2/3 count, clamped. */
    for (u32 c = 0u; c <= 4u; c++) {
        ASSERT_EQ_U32(k_limit3[c], visual_bundle_sticks(c, 3u));
        ASSERT_EQ_U32(k_limit3[c], visual_bundle_sticks(c, 3u));
    }
    ASSERT_EQ_U32(3u, visual_bundle_sticks(99u, 3u));

    /* Limits <= 4: exact count = min(clamp(carried, limit), 4). */
    for (u32 limit = 1u; limit <= 4u; limit++) {
        for (u32 c = 0u; c <= limit + 3u; c++) {
            const u32 expected = (c < limit) ? c : limit;
            ASSERT_EQ_U32(expected, visual_bundle_sticks(c, limit));
        }
    }
    for (u32 c = 0u; c <= 5u; c++)
        ASSERT_EQ_U32(k_limit4[c], visual_bundle_sticks(c, 4u));

    /* Limits > 4: proportional 1..4 mapping; limit 8 table pinned. */
    for (u32 c = 0u; c <= 8u; c++)
        ASSERT_EQ_U32(k_limit8[c], visual_bundle_sticks(c, 8u));
    ASSERT_EQ_U32(4u, visual_bundle_sticks(99u, 8u));
    ASSERT_EQ_U32(1u, visual_bundle_sticks(1u, 16u));
    ASSERT_EQ_U32(4u, visual_bundle_sticks(16u, 16u));
    ASSERT_EQ_U32(4u, visual_bundle_sticks(9999u, 16u));

    /* Every result is in [0,4], deterministic, and non-decreasing in carried
     * within each limit 1..16. */
    for (u32 limit = 1u; limit <= 16u; limit++) {
        u32 prev = 0u;
        for (u32 c = 0u; c <= limit + 2u; c++) {
            const u32 s = visual_bundle_sticks(c, limit);
            ASSERT_TRUE(s <= 4u);
            ASSERT_TRUE(s >= prev);
            ASSERT_EQ_U32(s, visual_bundle_sticks(c, limit));
            prev = s;
        }
    }
}

/* ---- Stage 3 balance defaults, presets and mode pacing ------------------ */

static SimInput m9_zero_input(void) {
    SimInput in;
    memset(&in, 0, sizeof in);
    return in;
}

static void m9_start_mode(ElephantState *es, GoldfishContext *gc,
                          GameMode mode, u32 seed) {
    elephant_state_init(es, seed);
    goldfish_ctx_init(gc);
    game_flow_start_session(es, gc, mode);
}

static void m9_clear_props(ElephantState *es) {
    memset(es->static_props, 0, sizeof es->static_props);
}

TEST(test_m9_balance_defaults_presets_and_unchanged) {
    ASSERT_EQ_INT(220, (int)sizeof(BalanceConfig));
    ASSERT_EQ_INT(24, (int)sizeof(FeedbackState));
    ASSERT_EQ_INT(6016, (int)sizeof(GoldfishContext));
    ASSERT_EQ_INT(16, (int)sizeof(EnemyTickResult));
    /* ElephantState embeds BalanceConfig (212 -> 220), so its actual size is
     * 1276; the save codec/version/layout are unchanged (only best_times is
     * serialized). Recorded as an arithmetic correction in evidence.md. */
    ASSERT_EQ_INT(1276, (int)sizeof(ElephantState));

    const BalanceConfig base = balance_config_default();
    /* M9 changed defaults. */
    ASSERT_EQ_F(0.85f, base.base_drain_per_sec);
    ASSERT_EQ_F(0.035f, base.difficulty_factor);
    ASSERT_EQ_U32(4u, base.enemy_count);
    ASSERT_EQ_F(0.20f, base.enemy_approach_rate_min);
    ASSERT_EQ_F(2.20f, base.enemy_approach_rate_max);
    ASSERT_EQ_U32(120u, base.theft_protection_ticks);
    ASSERT_EQ_U32(30u, base.feedback_flash_ticks);

    /* M9 unchanged tunables (documented exhaustive spot check). */
    ASSERT_EQ_U32(60u, base.tick_hz);
    ASSERT_EQ_F(0.15f, base.analog_deadzone);
    ASSERT_EQ_F(8.0f, base.player_speed_units_per_sec);
    ASSERT_EQ_F(30.0f, base.world_half_size);
    ASSERT_EQ_F(100.0f, base.fuel_start);
    ASSERT_EQ_F(0.0f, base.fuel_min);
    ASSERT_EQ_F(100.0f, base.fuel_max);
    ASSERT_EQ_F(18.0f, base.campfire_light_radius_max);
    ASSERT_EQ_F(1.0f, base.campfire_light_intensity_max);
    ASSERT_EQ_U32(3u, base.carry_limit);
    ASSERT_EQ_F(15.0f, base.stoke_min);
    ASSERT_EQ_F(30.0f, base.stoke_max);
    ASSERT_EQ_F(2.5f, base.pickup_range);
    ASSERT_EQ_F(3.0f, base.stoke_range);
    ASSERT_EQ_F(0.10f, base.carry_slow_per_prop);
    ASSERT_EQ_U32(32u, base.prop_count);
    ASSERT_EQ_F(2.0f, base.prop_min_spacing);
    ASSERT_EQ_F(4.0f, base.prop_exclusion_radius);
    ASSERT_EQ_F(0.25f, base.prop_log_fraction);
    ASSERT_EQ_U32(32u, base.prop_max_attempts);
    ASSERT_EQ_U32(16u, base.spark_burst_count);
    ASSERT_EQ_F(0.25f, base.spark_life_min_sec);
    ASSERT_EQ_F(0.60f, base.spark_life_max_sec);
    ASSERT_EQ_F(1.5f, base.spark_speed_min);
    ASSERT_EQ_F(4.0f, base.spark_speed_max);
    ASSERT_EQ_F(9.0f, base.spark_gravity);
    ASSERT_EQ_F(0.35f, base.spark_spawn_radius);
    ASSERT_EQ_F(0.30f, base.spark_spawn_y);
    ASSERT_EQ_F(20.0f, base.enemy_spawn_min_radius);
    ASSERT_EQ_F(28.0f, base.enemy_spawn_max_radius);
    ASSERT_EQ_F(1.5f, base.enemy_reach_radius);
    ASSERT_EQ_U32(0u, base.enemy_light_mode);
    ASSERT_EQ_F(60.0f, base.enemy_worst_case_sec);
    ASSERT_EQ_F(14.0f, base.flashlight_range);
    ASSERT_EQ_F(0.9063078f, base.flashlight_cos_half_angle);
    ASSERT_EQ_F(4.0f, base.flashlight_repel_speed);
    ASSERT_EQ_F(70.0f, base.audio_threshold_high);
    ASSERT_EQ_F(40.0f, base.audio_threshold_mid);
    ASSERT_EQ_F(15.0f, base.audio_threshold_low);
    ASSERT_EQ_U32(180u, base.audio_cue_interval_ticks);
    ASSERT_EQ_U32(60u, base.audio_cue_min_interval_ticks);
    ASSERT_EQ_F(0.35f, base.audio_ambience_intensity);
    ASSERT_EQ_F(2.0f, base.dash_distance);
    ASSERT_EQ_F(6.0f, base.dash_repel_radius);
    ASSERT_EQ_F(3.0f, base.dash_repel_push);
    ASSERT_EQ_U32(120u, base.dash_cooldown_ticks);
    ASSERT_EQ_F(1.6f, base.swing_accel_threshold_g);
    ASSERT_EQ_U32(18u, base.swing_debounce_ticks);

    /* Presets override exactly the documented fields and inherit the rest. */
    const BalanceConfig survival =
        balance_config_for_mode(GAME_MODE_SURVIVAL);
    ASSERT_MEM_EQ(&base, &survival, sizeof base);

    const BalanceConfig chill = balance_config_for_mode(GAME_MODE_CHILL);
    BalanceConfig exp_chill = base;
    exp_chill.base_drain_per_sec = 0.40f;
    exp_chill.difficulty_factor = 0.020f;
    exp_chill.enemy_count = 0u;
    ASSERT_MEM_EQ(&exp_chill, &chill, sizeof exp_chill);
    ASSERT_EQ_U32(0u, chill.enemy_count);

    const BalanceConfig hard = balance_config_for_mode(GAME_MODE_HARDCORE);
    BalanceConfig exp_hard = base;
    exp_hard.base_drain_per_sec = 1.60f;
    exp_hard.difficulty_factor = 0.090f;
    exp_hard.enemy_count = 10u;
    exp_hard.enemy_approach_rate_min = 0.35f;
    exp_hard.enemy_approach_rate_max = 2.80f;
    ASSERT_MEM_EQ(&exp_hard, &hard, sizeof exp_hard);

    const BalanceConfig invalid = balance_config_for_mode((GameMode)77);
    ASSERT_MEM_EQ(&base, &invalid, sizeof base);

    /* Chill is enemy-free end-to-end. */
    ElephantState es;
    GoldfishContext gc;
    m9_start_mode(&es, &gc, GAME_MODE_CHILL, 0x4E465749u);
    ASSERT_EQ_U32(0u, es.enemy_count);
    for (u32 i = 0u; i < (u32)MAX_ENEMIES; i++)
        ASSERT_EQ_INT(0, (int)es.enemies[i].alive);
    Enemy spawned[MAX_ENEMIES];
    memset(spawned, 0xA5, sizeof spawned);
    ASSERT_EQ_U32(0u, enemy_spawn_generate(spawned, 42u, &chill, 18.0f));
    Enemy zero_enemies[MAX_ENEMIES];
    memset(zero_enemies, 0, sizeof zero_enemies);
    ASSERT_MEM_EQ(zero_enemies, spawned, sizeof spawned);
}

TEST(test_m9_mode_pacing_no_input) {
    static const f32 k_idle60[GAME_MODE_COUNT] = {
        99.132797f, 99.590172f, 98.355751f
    };
    static const u32 k_enemies[GAME_MODE_COUNT] = { 4u, 0u, 10u };
    static const f32 k_analytic_sec[GAME_MODE_COUNT] = { 55.1f, 82.0f, 32.6f };

    /* Analytic ordering (Chill longest, Hardcore shortest) matches pins. */
    ASSERT_TRUE(k_analytic_sec[GAME_MODE_CHILL] >
                k_analytic_sec[GAME_MODE_SURVIVAL]);
    ASSERT_TRUE(k_analytic_sec[GAME_MODE_SURVIVAL] >
                k_analytic_sec[GAME_MODE_HARDCORE]);

    for (u32 m = 0u; m < (u32)GAME_MODE_COUNT; m++) {
        ElephantState es;
        GoldfishContext gc;
        m9_start_mode(&es, &gc, (GameMode)m, 0x4E465749u);
        ASSERT_EQ_U32(k_enemies[m], es.enemy_count);
        SimInput in = m9_zero_input();
        for (u32 t = 0u; t < 60u; t++)
            sim_tick(&es, &gc, &in);
        ASSERT_NEAR(k_idle60[m], es.campfire_fuel, 1e-4f);
    }

    /* Deterministic no-input run to game over: seeded enemies, same inputs. */
    u32 ticks[GAME_MODE_COUNT];
    for (u32 m = 0u; m < (u32)GAME_MODE_COUNT; m++) {
        ElephantState es;
        GoldfishContext gc;
        m9_start_mode(&es, &gc, (GameMode)m, 0x4E465749u);
        SimInput in = m9_zero_input();
        u32 t = 0u;
        const u32 limit = 12000u;
        while (gc.flow.screen != (u32)GAME_SCREEN_GAME_OVER && t < limit) {
            sim_tick(&es, &gc, &in);
            t++;
        }
        ASSERT_EQ_U32((u32)GAME_SCREEN_GAME_OVER, gc.flow.screen);
        ASSERT_TRUE(t < limit);
        ASSERT_EQ_F(0.0f, es.campfire_fuel);
        ticks[m] = t;
    }
    ASSERT_TRUE(ticks[GAME_MODE_HARDCORE] < ticks[GAME_MODE_SURVIVAL]);
    ASSERT_TRUE(ticks[GAME_MODE_SURVIVAL] < ticks[GAME_MODE_CHILL]);
    ASSERT_TRUE(ticks[GAME_MODE_CHILL] > 4500u);
    ASSERT_TRUE(ticks[GAME_MODE_CHILL] < 5500u);
}

TEST(test_m9_mode_pacing_scripted_stoke_evade) {
    /* Same deterministic script for all modes: bounce in a small square near
     * the campfire (evade input) and press A in pickup/stoke pairs every
     * 600 ticks (10s) with controlled props at the fire. Start fuel 50 so
     * the mode drain differences are not hidden by the 100 clamp. */
    f32 final_fuel[GAME_MODE_COUNT];
    bool saw_stoke[GAME_MODE_COUNT];
    bool saw_evade[GAME_MODE_COUNT];

    for (u32 m = 0u; m < (u32)GAME_MODE_COUNT; m++) {
        ElephantState es;
        GoldfishContext gc;
        m9_start_mode(&es, &gc, (GameMode)m, 0x4E465749u);
        m9_clear_props(&es);
        for (u32 i = 0u; i < 8u; i++) {
            es.static_props[i].x = 0.0f;
            es.static_props[i].z = 0.0f;
            es.static_props[i].kind = WOOD_KIND_BRANCH;
            es.static_props[i].active = 1u;
        }
        es.campfire_fuel = 50.0f;

        bool stoked = false;
        bool evaded = false;
        for (u32 t = 0u; t < 1800u; t++) {
            SimInput in = m9_zero_input();
            /* Bounce around the fire within pickup/stoke range. */
            in.move_x = (gc.player.pos_x > 0.7f) ? -1.0f : 1.0f;
            in.move_z = (gc.player.pos_z > 0.7f) ? -1.0f : 1.0f;
            if ((t % 600u) == 0u || (t % 600u) == 10u)
                in.buttons_down = SIM_BUTTON_INTERACT;
            sim_tick(&es, &gc, &in);
            if (gc.feedback.stoke_flash_ticks > 0u)
                stoked = true;
            if (fabsf(gc.player.pos_x) > 0.5f ||
                fabsf(gc.player.pos_z) > 0.5f)
                evaded = true;
        }
        final_fuel[m] = es.campfire_fuel;
        saw_stoke[m] = stoked;
        saw_evade[m] = evaded;
        ASSERT_TRUE(stoked);
        ASSERT_TRUE(evaded);
    }

    /* Chill longest, Survival baseline, Hardcore harshest under the same
     * deterministic stoke/evade script. */
    ASSERT_TRUE(final_fuel[GAME_MODE_CHILL] >
                final_fuel[GAME_MODE_SURVIVAL]);
    ASSERT_TRUE(final_fuel[GAME_MODE_SURVIVAL] >
                final_fuel[GAME_MODE_HARDCORE]);
    ASSERT_TRUE(final_fuel[GAME_MODE_CHILL] > 50.0f); /* stokes took effect */
    (void)saw_stoke;
    (void)saw_evade;
}

/* ---- Stage 3 enemy catch, feedback shape, theft and audio (T028/T029) --- */

static EnemyTickResult m9_catch_result(u8 player_catch, u32 catch_slot) {
    EnemyTickResult er;
    memset(&er, 0, sizeof er);
    er.catch_slot = catch_slot;
    er.player_catch = player_catch;
    return er;
}

static u32 m9_events(const GoldfishContext *gc, AudioEvent *out, u32 cap) {
    return audio_events_after(gc, 0u, out, cap);
}

TEST(test_m9_enemy_catch_detection) {
    BalanceConfig cfg = balance_config_default();
    cfg.enemy_approach_rate_min = 0.0f;
    cfg.enemy_approach_rate_max = 0.0f;
    cfg.enemy_reach_radius = 1.5f;
    cfg.enemy_light_mode = ENEMY_LIGHT_MODE_REPEL;

    Enemy e[MAX_ENEMIES];
    memset(e, 0, sizeof e);
    e[0].x = 1.5f; /* inclusive boundary */
    e[0].z = 0.0f;
    e[0].alive = 1u;
    EnemyTickResult r = enemy_update(e, 1u, 100.0f, 0.0f, NULL, &cfg,
                                     0.0f, 0.0f);
    ASSERT_EQ_U32(1u, r.alive_count);
    ASSERT_EQ_U32(1u, r.harass_count);
    ASSERT_EQ_U32(0u, r.contact);
    ASSERT_EQ_INT(1, (int)r.player_catch);
    ASSERT_EQ_U32(0u, r.catch_slot);
    ASSERT_EQ_INT(0, (int)r.pad[0]);
    ASSERT_EQ_INT(0, (int)r.pad[1]);

    /* Just outside reach: no catch sentinel (not even harness padding). */
    e[0].x = 1.5001f;
    r = enemy_update(e, 1u, 100.0f, 0.0f, NULL, &cfg, 0.0f, 0.0f);
    ASSERT_EQ_U32(0u, r.harass_count);
    ASSERT_EQ_INT(0, (int)r.player_catch);
    ASSERT_EQ_U32(0xFFFFFFFFu, r.catch_slot);
    ASSERT_EQ_INT(0, (int)r.pad[0]);
    ASSERT_EQ_INT(0, (int)r.pad[1]);

    /* Early/no-enemy paths also return the no-catch sentinel and zero pad. */
    r = enemy_update(NULL, 1u, 100.0f, 0.0f, NULL, &cfg, 0.0f, 0.0f);
    ASSERT_EQ_INT(0, (int)r.player_catch);
    ASSERT_EQ_U32(0xFFFFFFFFu, r.catch_slot);
    ASSERT_EQ_INT(0, (int)r.pad[0]);
    ASSERT_EQ_INT(0, (int)r.pad[1]);
    r = enemy_update(e, 0u, 100.0f, 0.0f, NULL, &cfg, 0.0f, 0.0f);
    ASSERT_EQ_INT(0, (int)r.player_catch);
    ASSERT_EQ_U32(0xFFFFFFFFu, r.catch_slot);

    /* Catch is independent of fuel and of campfire contact. At fuel 0 an
     * enemy far from the campfire but on the player still catches; contact
     * stays 0; at fuel 100 contact also stays 0. */
    memset(e, 0, sizeof e);
    e[0].x = 10.0f;
    e[0].z = 0.0f;
    e[0].alive = 1u;
    r = enemy_update(e, 1u, 0.0f, 0.0f, NULL, &cfg, 10.5f, 0.0f);
    ASSERT_EQ_U32(0u, r.contact);
    ASSERT_EQ_INT(1, (int)r.player_catch);
    ASSERT_EQ_U32(0u, r.catch_slot);
    ASSERT_EQ_U32(1u, r.harass_count);
    r = enemy_update(e, 1u, 100.0f, 0.0f, NULL, &cfg, 10.5f, 0.0f);
    ASSERT_EQ_U32(0u, r.contact);
    ASSERT_EQ_INT(1, (int)r.player_catch);
    ASSERT_EQ_U32(0u, r.catch_slot);

    /* Lowest alive slot wins with overlapping enemies; dead slot skipped. */
    memset(e, 0, sizeof e);
    e[0].alive = 0u;
    e[0].x = 10.0f;
    e[1].x = 10.0f; e[1].alive = 1u;
    e[2].x = 10.2f; e[2].z = 0.1f; e[2].alive = 1u;
    e[3].x = 0.0f; e[3].z = 0.0f; e[3].alive = 1u; /* also within reach at fuel 0 */
    /* Fuel 0: e[3] is within reach of the campfire AND player (10.5): no, far
     * from player (distance 10.5). Contact only checks campfire. */
    r = enemy_update(e, 4u, 0.0f, 0.0f, NULL, &cfg, 10.5f, 0.0f);
    ASSERT_EQ_U32(1u, r.contact); /* e[3] at campfire, fuel 0 */
    ASSERT_EQ_U32(3u, r.alive_count);
    ASSERT_EQ_U32(2u, r.harass_count);
    ASSERT_EQ_INT(1, (int)r.player_catch);
    ASSERT_EQ_U32(1u, r.catch_slot);

    /* Light-destroyed slots are excluded from catch. */
    cfg.enemy_light_mode = ENEMY_LIGHT_MODE_DESTROY;
    memset(e, 0, sizeof e);
    e[0].alive = 0u;
    e[1].x = 4.0f; e[1].alive = 1u; /* inside light radius 5 -> destroyed */
    e[2].x = 10.0f; e[2].alive = 1u;
    e[3].x = 10.5f; e[3].alive = 1u;
    r = enemy_update(e, 4u, 50.0f, 5.0f, NULL, &cfg, 10.0f, 0.0f);
    ASSERT_EQ_U32(0u, e[1].alive);
    ASSERT_EQ_U32(2u, r.alive_count);
    ASSERT_EQ_U32(2u, r.harass_count);
    ASSERT_EQ_INT(1, (int)r.player_catch);
    ASSERT_EQ_U32(2u, r.catch_slot);
}

TEST(test_m9_feedback_layout_init_freeze_restart) {
    ASSERT_EQ_INT(24, (int)sizeof(FeedbackState));
    ASSERT_EQ_INT(0, (int)offsetof(FeedbackState, theft_cooldown_ticks));
    ASSERT_EQ_INT(4, (int)offsetof(FeedbackState, theft_flash_ticks));
    ASSERT_EQ_INT(8, (int)offsetof(FeedbackState, pickup_flash_ticks));
    ASSERT_EQ_INT(12, (int)offsetof(FeedbackState, stoke_flash_ticks));
    ASSERT_EQ_INT(16, (int)offsetof(FeedbackState, total_stolen));
    ASSERT_EQ_INT(20, (int)offsetof(FeedbackState, last_theft_enemy));
    ASSERT_EQ_INT(5980, (int)offsetof(GoldfishContext, controls));
    ASSERT_EQ_INT(5988, (int)offsetof(GoldfishContext, feedback));
    ASSERT_EQ_INT(6016, (int)sizeof(GoldfishContext));

    /* Init clears every byte, including tail padding, except the documented
     * last_theft_enemy sentinel. */
    GoldfishContext gc;
    memset(&gc, 0xA5, sizeof gc);
    goldfish_ctx_init(&gc);
    unsigned char raw[sizeof gc];
    memcpy(raw, &gc, sizeof gc);
    for (size_t i = 0u; i < sizeof gc; i++) {
        const bool is_last = (i >= offsetof(GoldfishContext, feedback) +
                                       offsetof(FeedbackState, last_theft_enemy) &&
                              i < offsetof(GoldfishContext, feedback) +
                                      offsetof(FeedbackState, last_theft_enemy) +
                                      4u);
        if (is_last)
            ASSERT_EQ_INT(0xFF, (int)raw[i]);
        else
            ASSERT_EQ_INT(0, (int)raw[i]);
    }
    ASSERT_EQ_U32(0xFFFFFFFFu, gc.feedback.last_theft_enemy);

    /* Timers decrement by exactly 1 per PLAYING tick and floor at zero. */
    ElephantState es;
    m9_start_mode(&es, &gc, GAME_MODE_CHILL, 0x4E465749u);
    gc.feedback.theft_cooldown_ticks = 3u;
    gc.feedback.theft_flash_ticks = 2u;
    gc.feedback.pickup_flash_ticks = 1u;
    gc.feedback.stoke_flash_ticks = 1u;
    gc.feedback.total_stolen = 7u;
    gc.feedback.last_theft_enemy = 2u;
    SimInput in = m9_zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(2u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(1u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(7u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(2u, gc.feedback.last_theft_enemy);
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.theft_flash_ticks);
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(0u, gc.feedback.theft_cooldown_ticks);
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(0u, gc.feedback.theft_cooldown_ticks);

    /* Pause freezes timers/feedback; resume decrements again. */
    gc.feedback.theft_cooldown_ticks = 9u;
    gc.feedback.theft_flash_ticks = 5u;
    gc.feedback.pickup_flash_ticks = 4u;
    gc.feedback.stoke_flash_ticks = 3u;
    SimInput pause = m9_zero_input();
    pause.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &pause);
    ASSERT_EQ_U32((u32)GAME_SCREEN_PAUSED, gc.flow.screen);
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(9u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(5u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(4u, gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(3u, gc.feedback.stoke_flash_ticks);

    /* Game-over freezes timers/feedback too. */
    gc.flow.screen = (u32)GAME_SCREEN_GAME_OVER;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(9u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(5u, gc.feedback.theft_flash_ticks);

    /* Restart resets all feedback state through goldfish_ctx_init. */
    game_flow_start_session(&es, &gc, GAME_MODE_SURVIVAL);
    ASSERT_EQ_U32(0u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(0xFFFFFFFFu, gc.feedback.last_theft_enemy);
    ASSERT_EQ_U32(0u, gc.carried_count);
}

TEST(test_m9_audio_theft_enum_and_emission) {
    ASSERT_EQ_INT(0, (int)AUDIO_CUE_ENEMY_HISS);
    ASSERT_EQ_INT(1, (int)AUDIO_CUE_PICKUP);
    ASSERT_EQ_INT(2, (int)AUDIO_CUE_STOKE);
    ASSERT_EQ_INT(3, (int)AUDIO_CUE_FIRE_OUT);
    ASSERT_EQ_INT(4, (int)AUDIO_CUE_THEFT);
    ASSERT_EQ_INT(5, (int)AUDIO_CUE_COUNT);

    ElephantState es;
    elephant_state_init(&es, 0x4E465749u);
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    gc.carried_count = 1u;
    gc.carried_kinds[0] = WOOD_KIND_BRANCH;
    const EnemyTickResult er = m9_catch_result(1u, 2u);

    /* Rejected paths emit nothing. */
    EnemyTickResult no_catch = m9_catch_result(0u, 0xFFFFFFFFu);
    theft_step(&es, &gc, &no_catch);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);
    gc.feedback.theft_cooldown_ticks = 1u;
    theft_step(&es, &gc, &er);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);
    gc.feedback.theft_cooldown_ticks = 0u;
    gc.carried_count = 0u;
    theft_step(&es, &gc, &er);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);
    gc.carried_count = 1u;
    gc.session_over = 1u;
    theft_step(&es, &gc, &er);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);
    gc.session_over = 0u;
    theft_step(NULL, &gc, &er);
    theft_step(&es, NULL, &er);
    theft_step(&es, &gc, NULL);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);

    /* Successful theft emits exactly one THEFT event at intensity 1.0. */
    theft_timers_tick(NULL);
    gc.feedback.theft_cooldown_ticks = 0u;
    gc.carried_count = 1u;
    gc.telemetry.tick_index = 42u;
    theft_step(&es, &gc, &er);
    AudioEvent ev[MAX_AUDIO_EVENTS];
    u32 n = m9_events(&gc, ev, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(1u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_THEFT, ev[0].cue);
    ASSERT_EQ_F(1.0f, ev[0].intensity);
    ASSERT_EQ_U32(42u, (u32)ev[0].tick);
    ASSERT_EQ_U32(1u, ev[0].seq);
    ASSERT_EQ_U32(120u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.carried_count);
    /* No second emission without a successful theft. */
    theft_step(&es, &gc, &er);
    ASSERT_EQ_U32(1u, gc.audio_event_seq);
}

TEST(test_m9_theft_rule_table_and_cooldown) {
    ElephantState es;
    elephant_state_init(&es, 0x4E465749u);
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    gc.telemetry.tick_index = 100u;
    const EnemyTickResult er = m9_catch_result(1u, 3u);

    /* Row 1: null guards leave state untouched. */
    gc.carried_count = 2u;
    gc.carried_kinds[0] = WOOD_KIND_BRANCH;
    gc.carried_kinds[1] = WOOD_KIND_LOG;
    GoldfishContext before = gc;
    ElephantState es_before = es;
    theft_step(NULL, &gc, &er);
    theft_step(&es, NULL, &er);
    theft_step(&es, &gc, NULL);
    ASSERT_MEM_EQ(&before, &gc, sizeof gc);
    ASSERT_MEM_EQ(&es_before, &es, sizeof es);

    /* Row 2: session_over/contact-latch tick never steals. */
    gc.session_over = 1u;
    GoldfishContext latch_before = gc;
    theft_step(&es, &gc, &er);
    ASSERT_MEM_EQ(&latch_before, &gc, sizeof gc);
    gc.session_over = 0u;

    /* Row 3: player_catch == 0 never steals. */
    const EnemyTickResult no_catch = m9_catch_result(0u, 0u);
    theft_step(&es, &gc, &no_catch);
    ASSERT_MEM_EQ(&before, &gc, sizeof gc);

    /* Row 4: active cooldown blocks theft, re-arm and feedback. */
    gc.feedback.theft_cooldown_ticks = 5u;
    GoldfishContext cd_before = gc;
    theft_step(&es, &gc, &er);
    ASSERT_MEM_EQ(&cd_before, &gc, sizeof gc);
    ASSERT_EQ_U32(5u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(0xFFFFFFFFu, gc.feedback.last_theft_enemy);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);
    gc.feedback.theft_cooldown_ticks = 0u;

    /* Row 5: zero carried steals nothing: no feedback, cooldown or counter. */
    gc.carried_count = 0u;
    gc.carried_kinds[0] = 0u;
    gc.carried_kinds[1] = 0u;
    GoldfishContext empty_before = gc;
    theft_step(&es, &gc, &er);
    ASSERT_MEM_EQ(&empty_before, &gc, sizeof gc);
    ASSERT_EQ_U32(0u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(0xFFFFFFFFu, gc.feedback.last_theft_enemy);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);

    /* Row 6: successful theft pops exactly one LIFO stick and arms timers. */
    gc.carried_count = 2u;
    gc.carried_kinds[0] = WOOD_KIND_BRANCH;
    gc.carried_kinds[1] = WOOD_KIND_LOG;
    theft_step(&es, &gc, &er);
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32((u32)WOOD_KIND_BRANCH, gc.carried_kinds[0]);
    ASSERT_EQ_U32(0u, gc.carried_kinds[1]);
    ASSERT_EQ_U32(es.balance.theft_protection_ticks, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(120u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(es.balance.feedback_flash_ticks, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(30u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(1u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(3u, gc.feedback.last_theft_enemy);
    ASSERT_EQ_U32(1u, gc.audio_event_seq);

    /* Cooldown boundary: blocked at T+119, allowed at T+120; overlapping
     * enemies cannot steal faster than one per window. */
    for (u32 dt = 1u; dt < 120u; dt++) {
        theft_timers_tick(&gc);
        ASSERT_EQ_U32(120u - dt, gc.feedback.theft_cooldown_ticks);
        const u32 count_before = gc.carried_count;
        const u32 total_before = gc.feedback.total_stolen;
        theft_step(&es, &gc, &er);
        ASSERT_EQ_U32(count_before, gc.carried_count);
        ASSERT_EQ_U32(total_before, gc.feedback.total_stolen);
        ASSERT_EQ_U32(120u - dt, gc.feedback.theft_cooldown_ticks);
    }
    /* At dt=120: cooldown decrements 1 -> 0 before theft, so it succeeds. */
    theft_timers_tick(&gc);
    ASSERT_EQ_U32(0u, gc.feedback.theft_cooldown_ticks);
    theft_step(&es, &gc, &er);
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_U32(0u, gc.carried_kinds[0]);
    ASSERT_EQ_U32(2u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(120u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(30u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(2u, gc.audio_event_seq);

    /* N=1 reaches zero and never goes negative; zero-carried cannot steal. */
    GoldfishContext gc2;
    goldfish_ctx_init(&gc2);
    gc2.carried_count = 1u;
    gc2.carried_kinds[0] = WOOD_KIND_BRANCH;
    theft_step(&es, &gc2, &er);
    ASSERT_EQ_U32(0u, gc2.carried_count);
    ASSERT_EQ_U32(0u, gc2.carried_kinds[0]);
    gc2.feedback.theft_cooldown_ticks = 0u;
    theft_step(&es, &gc2, &er);
    ASSERT_EQ_U32(0u, gc2.carried_count);
    ASSERT_EQ_U32(1u, gc2.feedback.total_stolen);
    ASSERT_EQ_U32(1u, gc2.audio_event_seq);

    /* Non-zero timers decrement independently and floor at zero. */
    gc2.feedback.theft_cooldown_ticks = 2u;
    gc2.feedback.theft_flash_ticks = 1u;
    gc2.feedback.pickup_flash_ticks = 4u;
    gc2.feedback.stoke_flash_ticks = 3u;
    gc2.feedback.total_stolen = 9u;
    gc2.feedback.last_theft_enemy = 5u;
    theft_timers_tick(&gc2);
    ASSERT_EQ_U32(1u, gc2.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc2.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(3u, gc2.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(2u, gc2.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(9u, gc2.feedback.total_stolen);
    ASSERT_EQ_U32(5u, gc2.feedback.last_theft_enemy);
    theft_timers_tick(&gc2);
    theft_timers_tick(&gc2);
    ASSERT_EQ_U32(0u, gc2.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(1u, gc2.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(0u, gc2.feedback.stoke_flash_ticks);
}

TEST(test_m9_theft_sim_tick_order_and_freeze) {
    /* Pickup (step 3e) -> THEFT (step 3g) -> FIRE_OUT from audio_update (3h),
     * all on one playing tick; the just-picked stick is stolen. */
    ElephantState es;
    GoldfishContext gc;
    m9_start_mode(&es, &gc, GAME_MODE_SURVIVAL, 0x4E465749u);
    es.balance.enemy_count = 0u; /* suppress proximity hiss for exact order */
    es.balance.enemy_approach_rate_min = 0.0f;
    es.balance.enemy_approach_rate_max = 0.0f;
    m9_clear_props(&es);
    es.static_props[0].x = 10.0f;
    es.static_props[0].z = 10.0f;
    es.static_props[0].kind = WOOD_KIND_BRANCH;
    es.static_props[0].active = 1u;
    for (u32 i = 0u; i < (u32)MAX_ENEMIES; i++) {
        es.enemies[i].alive = 0u;
    }
    es.enemy_count = 1u;
    es.enemies[0].x = 10.0f;
    es.enemies[0].z = 10.0f;
    es.enemies[0].alive = 1u;
    gc.player.pos_x = 10.0f;
    gc.player.pos_z = 10.0f;
    es.campfire_fuel = 0.0f;

    SimInput in = m9_zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    AudioEvent ev[MAX_AUDIO_EVENTS];
    u32 n = m9_events(&gc, ev, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(3u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_PICKUP, ev[0].cue);
    ASSERT_EQ_F(1.0f, ev[0].intensity);
    ASSERT_EQ_U32((u32)AUDIO_CUE_THEFT, ev[1].cue);
    ASSERT_EQ_F(1.0f, ev[1].intensity);
    ASSERT_EQ_U32((u32)AUDIO_CUE_FIRE_OUT, ev[2].cue);
    ASSERT_TRUE(ev[0].seq < ev[1].seq && ev[1].seq < ev[2].seq);
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_U32(1u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(0u, gc.feedback.last_theft_enemy);
    ASSERT_EQ_U32(0u, es.static_props[0].active);
    ASSERT_EQ_U32((u32)GAME_SCREEN_GAME_OVER, gc.flow.screen);

    /* Stoke count is seen by theft in the same tick: carry 2, stoke one
     * (STOKE event), then enemy catches and steals the remaining stick
     * (THEFT event), then audio_update emits FIRE_OUT. stoke_min/max set to 0
     * keeps fuel/light at 0 so the nearby enemy is not repelled. */
    m9_start_mode(&es, &gc, GAME_MODE_SURVIVAL, 0x4E465749u);
    es.balance.enemy_count = 0u;
    es.balance.enemy_approach_rate_min = 0.0f;
    es.balance.enemy_approach_rate_max = 0.0f;
    es.balance.stoke_min = 0.0f;
    es.balance.stoke_max = 0.0f;
    m9_clear_props(&es);
    gc.carried_count = 2u;
    gc.carried_kinds[0] = WOOD_KIND_BRANCH;
    gc.carried_kinds[1] = WOOD_KIND_LOG;
    gc.player.pos_x = 2.0f;
    gc.player.pos_z = 0.0f;
    for (u32 i = 0u; i < (u32)MAX_ENEMIES; i++) {
        es.enemies[i].alive = 0u;
    }
    es.enemy_count = 1u;
    es.enemies[0].x = 2.0f;
    es.enemies[0].z = 0.0f;
    es.enemies[0].alive = 1u;
    es.campfire_fuel = 0.0f;

    in = m9_zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    n = m9_events(&gc, ev, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(3u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_STOKE, ev[0].cue);
    ASSERT_EQ_U32((u32)AUDIO_CUE_THEFT, ev[1].cue);
    ASSERT_EQ_U32((u32)AUDIO_CUE_FIRE_OUT, ev[2].cue);
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_U32(1u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(29u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(30u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.pickup_flash_ticks);

    /* Pause freezes cooldown/theft/feedback; resume continues timers. */
    m9_start_mode(&es, &gc, GAME_MODE_CHILL, 0x4E465749u);
    gc.carried_count = 1u;
    gc.carried_kinds[0] = WOOD_KIND_BRANCH;
    gc.feedback.theft_cooldown_ticks = 7u;
    gc.feedback.theft_flash_ticks = 5u;
    gc.feedback.pickup_flash_ticks = 3u;
    gc.feedback.stoke_flash_ticks = 4u;
    gc.feedback.total_stolen = 2u;
    gc.feedback.last_theft_enemy = 1u;
    SimInput pause = m9_zero_input();
    pause.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &pause);
    ASSERT_EQ_U32((u32)GAME_SCREEN_PAUSED, gc.flow.screen);
    in = m9_zero_input();
    for (int i = 0; i < 5; i++)
        sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(7u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(5u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(3u, gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(4u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32(2u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(1u, gc.feedback.last_theft_enemy);

    /* Game-over freezes timers and carried state too. */
    gc.flow.screen = (u32)GAME_SCREEN_GAME_OVER;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(7u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(5u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(1u, gc.carried_count);

    /* Restart resets every feedback/carried field via goldfish_ctx_init. */
    game_flow_start_session(&es, &gc, GAME_MODE_CHILL);
    ASSERT_EQ_U32(0u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(0xFFFFFFFFu, gc.feedback.last_theft_enemy);
    ASSERT_EQ_U32(0u, gc.carried_count);
}

/* ---- Stage 3 wood interaction target and flash hooks (T035) ------------- */

TEST(test_m9_wood_interact_target_rules_and_purity) {
    ElephantState es;
    GoldfishContext gc;
    m9_start_mode(&es, &gc, GAME_MODE_SURVIVAL, 0x4E465749u);
    m9_clear_props(&es);
    gc.player.pos_x = 0.0f;
    gc.player.pos_z = 0.0f;

    /* Default initialization / null safety. */
    WoodInteractTarget t;
    memset(&t, 0xA5, sizeof t);
    wood_interact_target(NULL, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_NONE, t.action);
    ASSERT_EQ_U32(WOOD_NO_PROP_INDEX, t.prop_index);
    ASSERT_EQ_F(0.0f, t.x);
    ASSERT_EQ_F(0.0f, t.z);
    ASSERT_TRUE(t.prompt == NULL);
    memset(&t, 0xA5, sizeof t);
    wood_interact_target(&es, NULL, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_NONE, t.action);
    ASSERT_EQ_U32(WOOD_NO_PROP_INDEX, t.prop_index);
    ASSERT_TRUE(t.prompt == NULL);
    wood_interact_target(&es, &gc, 0.0f, 0.0f, NULL); /* no crash */
    memset(&t, 0xA5, sizeof t);
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_NONE, t.action);
    ASSERT_EQ_U32(WOOD_NO_PROP_INDEX, t.prop_index);
    ASSERT_FALSE(t.prompt != NULL);

    /* At the campfire with no carried wood: no STOKE, prop in range picks. */
    es.static_props[0].x = 1.0f;
    es.static_props[0].z = 0.0f;
    es.static_props[0].kind = WOOD_KIND_BRANCH;
    es.static_props[0].active = 1u;
    ElephantState es_copy = es;
    GoldfishContext gc_copy = gc;
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_PICKUP, t.action);
    ASSERT_EQ_U32(0u, t.prop_index);
    ASSERT_EQ_F(1.0f, t.x);
    ASSERT_EQ_F(0.0f, t.z);
    ASSERT_TRUE(t.prompt != NULL && strcmp(t.prompt, "A: PICK UP") == 0);
    ASSERT_MEM_EQ(&es_copy, &es, sizeof es);
    ASSERT_MEM_EQ(&gc_copy, &gc, sizeof gc);

    /* STOKE precedence when carried_count > 0 and near the campfire,
     * inclusive stoke_range boundary, even with an active prop in range. */
    gc.carried_count = 1u;
    gc.carried_kinds[0] = WOOD_KIND_BRANCH;
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_STOKE, t.action);
    ASSERT_EQ_U32(WOOD_NO_PROP_INDEX, t.prop_index);
    ASSERT_EQ_F(0.0f, t.x);
    ASSERT_EQ_F(0.0f, t.z);
    ASSERT_TRUE(t.prompt != NULL && strcmp(t.prompt, "A: STOKE") == 0);
    wood_interact_target(&es, &gc, 3.0f, 0.0f, &t); /* inclusive */
    ASSERT_EQ_U32((u32)WOOD_ACTION_STOKE, t.action);
    wood_interact_target(&es, &gc, 3.0001f, 0.0f, &t);
    ASSERT_TRUE(t.action != (u32)WOOD_ACTION_STOKE);
    gc.carried_count = 0u;

    /* Inclusive pickup_range boundary -> PICKUP; outside -> NONE. */
    m9_clear_props(&es);
    es.static_props[0].x = 2.5f;
    es.static_props[0].z = 0.0f;
    es.static_props[0].active = 1u;
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_PICKUP, t.action);
    ASSERT_EQ_U32(0u, t.prop_index);
    ASSERT_EQ_F(2.5f, t.x);
    ASSERT_EQ_F(0.0f, t.z);
    es.static_props[0].x = 2.5001f;
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_NONE, t.action);
    ASSERT_EQ_U32(WOOD_NO_PROP_INDEX, t.prop_index);
    ASSERT_TRUE(t.prompt == NULL);
    es.static_props[0].x = -2.5f; /* inclusive on the other side too */
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_PICKUP, t.action);

    /* Nearest active prop wins; inactive props are ignored. */
    m9_clear_props(&es);
    es.static_props[0].x = 2.0f;
    es.static_props[0].z = 0.0f;
    es.static_props[0].active = 1u;
    es.static_props[1].x = 0.5f;
    es.static_props[1].z = 0.0f;
    es.static_props[1].active = 0u;
    es.static_props[2].x = 0.0f;
    es.static_props[2].z = 1.0f;
    es.static_props[2].active = 1u;
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_PICKUP, t.action);
    ASSERT_EQ_U32(2u, t.prop_index);
    ASSERT_EQ_F(0.0f, t.x);
    ASSERT_EQ_F(1.0f, t.z);

    /* Equal-distance tie: lowest index wins. */
    m9_clear_props(&es);
    es.static_props[0].active = 0u;
    es.static_props[1].x = 1.0f; es.static_props[1].z = 0.0f;
    es.static_props[1].active = 1u;
    es.static_props[3].x = -1.0f; es.static_props[3].z = 0.0f;
    es.static_props[3].active = 1u;
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_PICKUP, t.action);
    ASSERT_EQ_U32(1u, t.prop_index);
    ASSERT_EQ_F(1.0f, t.x);

    /* At the effective carry cap (away from the campfire so STOKE does not
     * take precedence): action NONE, prop still selected with position,
     * prompt "CARRY FULL". Effective cap is min(carry_limit, MAX_CARRIED). */
    es.static_props[3].active = 0u;
    es.static_props[1].x = 11.0f;
    es.static_props[1].z = 0.0f;
    gc.carried_count = 3u; /* default carry_limit 3 */
    wood_interact_target(&es, &gc, 10.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_NONE, t.action);
    ASSERT_EQ_U32(1u, t.prop_index);
    ASSERT_EQ_F(11.0f, t.x);
    ASSERT_EQ_F(0.0f, t.z);
    ASSERT_TRUE(t.prompt != NULL && strcmp(t.prompt, "CARRY FULL") == 0);

    ElephantState es_limit = es;
    GoldfishContext gc_limit = gc;
    es_limit.balance.carry_limit = 99u;
    gc_limit.carried_count = 8u; /* MAX_CARRIED */
    wood_interact_target(&es_limit, &gc_limit, 10.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_NONE, t.action);
    ASSERT_EQ_U32(1u, t.prop_index);
    ASSERT_TRUE(t.prompt != NULL && strcmp(t.prompt, "CARRY FULL") == 0);

    /* Under the cap and near the fire: STOKE precedence still wins. */
    gc.carried_count = 2u;
    wood_interact_target(&es, &gc, 0.0f, 0.0f, &t);
    ASSERT_EQ_U32((u32)WOOD_ACTION_STOKE, t.action);
}

TEST(test_m9_wood_flash_hooks_only_on_success) {
    ElephantState es;
    GoldfishContext gc;
    m9_start_mode(&es, &gc, GAME_MODE_SURVIVAL, 0x4E465749u);
    m9_clear_props(&es);

    /* Rejected pickup (no prop) does not touch any flash timer. */
    gc.feedback.pickup_flash_ticks = 7u;
    gc.feedback.stoke_flash_ticks = 6u;
    ASSERT_EQ_U32(0u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_U32(7u, gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(6u, gc.feedback.stoke_flash_ticks);

    /* Successful pickup sets pickup_flash_ticks to feedback_flash_ticks and
     * leaves stoke flash untouched. */
    es.static_props[0].x = 1.0f;
    es.static_props[0].z = 0.0f;
    es.static_props[0].kind = WOOD_KIND_LOG;
    es.static_props[0].active = 1u;
    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_U32(es.balance.feedback_flash_ticks,
                  gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(30u, gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(6u, gc.feedback.stoke_flash_ticks);

    /* Rejected pickup at carry cap leaves existing pickup flash untouched. */
    gc.feedback.pickup_flash_ticks = 4u;
    es.static_props[1].x = 1.0f;
    es.static_props[1].z = 0.0f;
    es.static_props[1].active = 1u;
    gc.carried_count = 3u;
    ASSERT_EQ_U32(0u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_U32(4u, gc.feedback.pickup_flash_ticks);

    /* Rejected stoke (out of range) leaves existing stoke flash untouched,
     * even with wood carried. */
    gc.feedback.stoke_flash_ticks = 5u;
    ASSERT_EQ_F(0.0f, wood_stoke(&es, &gc, 10.0f, 0.0f));
    ASSERT_EQ_U32(5u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(3u, gc.carried_count);

    /* Successful stoke sets stoke_flash_ticks; clamped-at-max stoke also
     * counts as success and sets flash. */
    es.campfire_fuel = 95.0f;
    gc.carried_count = 1u;
    gc.carried_kinds[0] = (u16)WOOD_KIND_LOG; /* +30 clamps to 100 (+5) */
    const f32 added = wood_stoke(&es, &gc, 0.0f, 0.0f);
    ASSERT_EQ_F(5.0f, added);
    ASSERT_EQ_F(100.0f, es.campfire_fuel);
    ASSERT_EQ_U32(es.balance.feedback_flash_ticks,
                  gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(30u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(4u, gc.feedback.pickup_flash_ticks); /* untouched */
    /* Pickup flash untouched by stoke success. */
    gc.feedback.pickup_flash_ticks = 9u;
    es.campfire_fuel = 20.0f;
    gc.carried_count = 1u;
    gc.carried_kinds[0] = (u16)WOOD_KIND_BRANCH;
    ASSERT_EQ_F(15.0f, wood_stoke(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_U32(30u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(9u, gc.feedback.pickup_flash_ticks);

    /* Rejected stoke with zero carried leaves flash untouched. */
    gc.feedback.stoke_flash_ticks = 11u;
    ASSERT_EQ_F(0.0f, wood_stoke(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_U32(11u, gc.feedback.stoke_flash_ticks);
}

void nf_suite_m9_polish_run(void) {
    printf("M9 polish:\n");
    RUN_TEST(test_m9_palette_36_roles_exact);
    RUN_TEST(test_m9_decor_pins_and_determinism);
    RUN_TEST(test_m9_decor_phases_rings_ridge_lane_gaps);
    RUN_TEST(test_m9_decor_nonridge_invariants_kinds_and_fern_inner);
    RUN_TEST(test_m9_decor_capacity_edges_no_outside_writes);
    RUN_TEST(test_m9_visual_bundle_sticks_mapping);
    RUN_TEST(test_m9_balance_defaults_presets_and_unchanged);
    RUN_TEST(test_m9_mode_pacing_no_input);
    RUN_TEST(test_m9_mode_pacing_scripted_stoke_evade);
    RUN_TEST(test_m9_enemy_catch_detection);
    RUN_TEST(test_m9_feedback_layout_init_freeze_restart);
    RUN_TEST(test_m9_audio_theft_enum_and_emission);
    RUN_TEST(test_m9_theft_rule_table_and_cooldown);
    RUN_TEST(test_m9_theft_sim_tick_order_and_freeze);
    RUN_TEST(test_m9_wood_interact_target_rules_and_purity);
    RUN_TEST(test_m9_wood_flash_hooks_only_on_success);
}
