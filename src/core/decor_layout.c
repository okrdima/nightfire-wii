/* decor_layout.c — deterministic decoration placement (M7, research D10). */
#include "decor_layout.h"

#include <stdbool.h>

#include "visual_motion.h"

static void decor_zero(DecorInstance *out, u32 cap) {
    for (u32 i = 0u; i < cap; i++) {
        out[i].x = 0.0f;
        out[i].z = 0.0f;
        out[i].yaw_deg = 0.0f;
        out[i].scale = 0.0f;
        out[i].kind = 0u;
        out[i].variant = 0u;
        out[i].active = 0u;
        out[i].pad = 0u;
    }
}

static f32 lerp_f32(f32 a, f32 b, f32 t) {
    return a + (b - a) * t;
}

static f32 clamp_f32(f32 v, f32 lo, f32 hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

static u8 pick_kind(u32 band, u32 h) {
    /* band: 0 = outer, 1 = mid, 2 = inner. */
    if (band == 2u) {
        /* Inner band excludes pines and lanterns. */
        static const u8 inner_kinds[3] = {
            (u8)DECOR_GRASS, (u8)DECOR_MUSHROOM, (u8)DECOR_ROCK
        };
        return inner_kinds[h % 3u];
    }
    static const u8 outer_kinds[6] = {
        (u8)DECOR_PINE, (u8)DECOR_BUSH, (u8)DECOR_ROCK,
        (u8)DECOR_GRASS, (u8)DECOR_MUSHROOM, (u8)DECOR_LANTERN
    };
    return outer_kinds[h % 6u];
}

static f32 kind_scale(u8 kind, u32 h) {
    const f32 t = visual_unit_f32(h);
    switch (kind) {
    case (u8)DECOR_PINE:
        return lerp_f32(0.90f, 1.40f, t);
    case (u8)DECOR_BUSH:
        return lerp_f32(0.65f, 1.05f, t);
    case (u8)DECOR_ROCK:
        return lerp_f32(0.55f, 0.95f, t);
    case (u8)DECOR_GRASS:
        return lerp_f32(0.50f, 0.85f, t);
    case (u8)DECOR_MUSHROOM:
        return lerp_f32(0.50f, 0.80f, t);
    case (u8)DECOR_LANTERN:
    default:
        return lerp_f32(0.80f, 1.15f, t);
    }
}

u32 decor_layout_generate(DecorInstance *out, u32 cap,
                          u32 world_seed, f32 world_half_size,
                          const StaticProp *props, u32 prop_count) {
    if (out == (DecorInstance *)0 || cap == 0u)
        return 0u;
    decor_zero(out, cap);
    if (world_half_size <= 0.0f)
        return 0u;

    const f32 limit = world_half_size - DECOR_EDGE_MARGIN;
    if (limit < DECOR_INNER_CLEAR_RADIUS)
        return 0u;

    if (props == (const StaticProp *)0)
        prop_count = 0u;
    if (prop_count > (u32)MAX_PROPS)
        prop_count = (u32)MAX_PROPS;

    const u32 target = (cap < (u32)DECOR_TARGET_COUNT) ? cap
                                                       : (u32)DECOR_TARGET_COUNT;
    u32 placed = 0u;
    u32 lanterns = 0u;

    for (u32 i = 0u; i < target; i++) {
        const u32 h_band = visual_hash2(world_seed, 0x1000u + i);
        const u32 band_roll = h_band % 100u;
        const u32 band = (band_roll < 60u) ? 0u : (band_roll < 90u) ? 1u : 2u;

        for (u32 attempt = 0u; attempt < (u32)DECOR_MAX_ATTEMPTS; attempt++) {
            const u32 salt = 0x2000u + i * 64u + attempt;
            const u32 hr = visual_hash2(world_seed, salt);
            const u32 ha = visual_hash2(world_seed, salt + 0x8000u);
            const u32 hk = visual_hash2(world_seed, salt + 0x10000u);
            const u32 hy = visual_hash2(world_seed, salt + 0x18000u);
            const u32 hs = visual_hash2(world_seed, salt + 0x20000u);
            const u32 hv = visual_hash2(world_seed, salt + 0x28000u);

            f32 lo;
            f32 hi;
            if (band == 0u) {
                lo = 0.62f * world_half_size;
                hi = 0.94f * world_half_size;
            } else if (band == 1u) {
                lo = 0.38f * world_half_size;
                hi = 0.62f * world_half_size;
            } else {
                lo = 0.20f * world_half_size;
                hi = 0.38f * world_half_size;
            }

            f32 r = lerp_f32(lo, hi, visual_unit_f32(hr));
            r = clamp_f32(r, DECOR_INNER_CLEAR_RADIUS, limit);
            if (r < DECOR_INNER_CLEAR_RADIUS)
                continue;

            const u32 phase = ha;
            const f32 x = r * (f32)visual_cos_q15(phase) / 32768.0f;
            const f32 z = r * (f32)visual_sin_q15(phase) / 32768.0f;

            if (x < -limit || x > limit || z < -limit || z > limit)
                continue;
            if (x * x + z * z <
                DECOR_INNER_CLEAR_RADIUS * DECOR_INNER_CLEAR_RADIUS)
                continue;

            bool blocked = false;
            for (u32 p = 0u; p < prop_count; p++) {
                if (!props[p].active)
                    continue;
                const f32 dx = x - props[p].x;
                const f32 dz = z - props[p].z;
                if (dx * dx + dz * dz <
                    DECOR_PROP_CLEARANCE * DECOR_PROP_CLEARANCE) {
                    blocked = true;
                    break;
                }
            }
            if (blocked)
                continue;

            for (u32 k = 0u; k < placed; k++) {
                if (!out[k].active)
                    continue;
                const f32 dx = x - out[k].x;
                const f32 dz = z - out[k].z;
                if (dx * dx + dz * dz <
                    DECOR_MIN_SPACING * DECOR_MIN_SPACING) {
                    blocked = true;
                    break;
                }
            }
            if (blocked)
                continue;

            u8 kind = pick_kind(band, hk);
            if (kind == (u8)DECOR_LANTERN) {
                if (lanterns >= 4u)
                    kind = (u8)DECOR_BUSH;
                else
                    lanterns++;
            }

            DecorInstance *d = &out[placed];
            d->x = x;
            d->z = z;
            d->yaw_deg = visual_unit_f32(hy) * 360.0f;
            d->scale = kind_scale(kind, hs);
            d->kind = kind;
            d->variant = (u8)(hv & 3u);
            d->active = 1u;
            d->pad = 0u;
            placed++;
            break;
        }
    }
    return placed;
}
