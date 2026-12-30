/* decor_layout.c — deterministic decoration placement (M8/M9, data-model §9). */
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

static bool placement_blocked(const DecorInstance *out, u32 placed,
                              const StaticProp *props, u32 prop_count,
                              f32 x, f32 z) {
    for (u32 p = 0u; p < prop_count; p++) {
        if (!props[p].active)
            continue;
        const f32 dx = x - props[p].x;
        const f32 dz = z - props[p].z;
        if (dx * dx + dz * dz <
            DECOR_PROP_CLEARANCE * DECOR_PROP_CLEARANCE)
            return true;
    }
    for (u32 k = 0u; k < placed; k++) {
        if (!out[k].active)
            continue;
        /* Ridge silhouettes are exempt from non-ridge spacing/placement
         * rules (M9 data-model §9.3). */
        if (out[k].kind == (u8)DECOR_RIDGE)
            continue;
        const f32 dx = x - out[k].x;
        const f32 dz = z - out[k].z;
        if (dx * dx + dz * dz <
            DECOR_MIN_SPACING * DECOR_MIN_SPACING)
            return true;
    }
    return false;
}

static u8 pick_kind(u32 band, u32 h) {
    /* band: 0 = outer, 1 = mid, 2 = inner. */
    if (band == 2u) {
        /* Inner band excludes pines, logs, lanterns and tall clutter; M9
         * allows ferns and low rocks in addition to grass/mushrooms. */
        static const u8 inner_kinds[4] = {
            (u8)DECOR_GRASS, (u8)DECOR_FERN,
            (u8)DECOR_MUSHROOM, (u8)DECOR_ROCK
        };
        return inner_kinds[h % 4u];
    }
    if (band == 1u) {
        /* Mid band: no pines. */
        static const u8 mid_kinds[7] = {
            (u8)DECOR_BUSH, (u8)DECOR_ROCK, (u8)DECOR_FALLEN_LOG,
            (u8)DECOR_GRASS, (u8)DECOR_FERN, (u8)DECOR_MUSHROOM,
            (u8)DECOR_LANTERN
        };
        return mid_kinds[h % 7u];
    }
    static const u8 outer_kinds[8] = {
        (u8)DECOR_PINE, (u8)DECOR_BUSH, (u8)DECOR_ROCK,
        (u8)DECOR_FALLEN_LOG, (u8)DECOR_GRASS, (u8)DECOR_FERN,
        (u8)DECOR_MUSHROOM, (u8)DECOR_LANTERN
    };
    return outer_kinds[h % 8u];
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
    case (u8)DECOR_FALLEN_LOG:
        return lerp_f32(0.75f, 1.20f, t);
    case (u8)DECOR_FERN:
        return lerp_f32(0.55f, 0.95f, t);
    case (u8)DECOR_RIDGE:
        return lerp_f32(1.00f, 1.40f, t);
    case (u8)DECOR_LANTERN:
    default:
        return lerp_f32(0.80f, 1.15f, t);
    }
}

/* Phase A: deterministic angular-sector pine ring around the clearing. */
static u32 place_pine_ring(DecorInstance *out, u32 ring_slots,
                           u32 world_seed, f32 world_half_size, f32 limit,
                           const StaticProp *props, u32 prop_count) {
    const u64 full_turn = 0x100000000ULL;
    const u64 sector = full_turn / (u64)DECOR_PINE_RING_COUNT;
    const f32 lo = clamp_f32(0.70f * world_half_size,
                             DECOR_INNER_CLEAR_RADIUS, limit);
    const f32 hi = clamp_f32(DECOR_PINE_RING_MAX_FRAC * world_half_size,
                             lo, limit);
    u32 placed = 0u;

    for (u32 i = 0u; i < ring_slots; i++) {
        const u64 center = (u64)i * sector + sector / 2ULL;
        for (u32 attempt = 0u; attempt < (u32)DECOR_MAX_ATTEMPTS; attempt++) {
            const u32 salt = 0x3000u + i * 32u + attempt;
            const u32 hr = visual_hash2(world_seed, salt);
            const u32 ha = visual_hash2(world_seed, salt + 0x8000u);
            const u32 hy = visual_hash2(world_seed, salt + 0x18000u);
            const u32 hs = visual_hash2(world_seed, salt + 0x20000u);
            const u32 hv = visual_hash2(world_seed, salt + 0x28000u);

            /* Confine angular jitter to the central 30% of each sector so
             * neighbouring ring pines keep well over 1.6 units apart. */
            const s32 signed_j =
                (s32)(ha >> 16) - 32768; /* [-32768, 32767] */
            const long long jitter =
                ((long long)sector * (long long)signed_j * 15LL) /
                (100LL * 32768LL);
            const u32 phase = (u32)((long long)center + jitter);

            const f32 r = lerp_f32(lo, hi, visual_unit_f32(hr));
            if (r < DECOR_INNER_CLEAR_RADIUS || r > limit)
                continue;
            const f32 x = r * (f32)visual_cos_q15(phase) / 32768.0f;
            const f32 z = r * (f32)visual_sin_q15(phase) / 32768.0f;
            if (x < -limit || x > limit || z < -limit || z > limit)
                continue;
            if (x * x + z * z <
                DECOR_INNER_CLEAR_RADIUS * DECOR_INNER_CLEAR_RADIUS)
                continue;
            if (placement_blocked(out, placed, props, prop_count, x, z))
                continue;

            DecorInstance *d = &out[placed];
            d->x = x;
            d->z = z;
            d->yaw_deg = visual_unit_f32(hy) * 360.0f;
            d->scale = kind_scale((u8)DECOR_PINE, hs);
            d->kind = (u8)DECOR_PINE;
            d->variant = (u8)(hv & 3u);
            d->active = 1u;
            d->pad = 0u;
            placed++;
            break;
        }
    }
    return placed;
}

/* Phase B: mid pine wall over 40 angular sectors, skipping the four cardinal
 * sectors (indices 0, 10, 20, 30) so lane windows stay open. Writes starting
 * at out[placed] and respects all non-ridge placement rules. */
static u32 place_mid_pines(DecorInstance *out, u32 placed, u32 target,
                           u32 world_seed, f32 world_half_size, f32 limit,
                           const StaticProp *props, u32 prop_count) {
    const u64 full_turn = 0x100000000ULL;
    const u64 sector = full_turn / 40ULL;
    const f32 lo = clamp_f32(DECOR_MID_PINE_MIN_FRAC * world_half_size,
                             DECOR_INNER_CLEAR_RADIUS, limit);
    const f32 hi = clamp_f32(DECOR_MID_PINE_MAX_FRAC * world_half_size,
                             lo, limit);

    for (u32 k = 0u; k < (u32)DECOR_MID_PINE_COUNT && placed < target; k++) {
        /* Map k -> sector index skipping 0, 10, 20, 30:
         * 1..9, 11..19, 21..29, 31..39. */
        const u32 group = k / 9u;
        const u32 within = k % 9u;
        const u32 sector_idx = group * 10u + 1u + within;
        const u64 center = (u64)sector_idx * sector + sector / 2ULL;

        for (u32 attempt = 0u; attempt < (u32)DECOR_MAX_ATTEMPTS; attempt++) {
            const u32 salt = 0x9000u + k * 32u + attempt;
            const u32 hr = visual_hash2(world_seed, salt);
            const u32 ha = visual_hash2(world_seed, salt + 0x8000u);
            const u32 hy = visual_hash2(world_seed, salt + 0x18000u);
            const u32 hs = visual_hash2(world_seed, salt + 0x20000u);
            const u32 hv = visual_hash2(world_seed, salt + 0x28000u);

            const s32 signed_j = (s32)(ha >> 16) - 32768;
            const long long jitter =
                ((long long)sector * (long long)signed_j * 15LL) /
                (100LL * 32768LL);
            const u32 phase = (u32)((long long)center + jitter);

            const f32 r = lerp_f32(lo, hi, visual_unit_f32(hr));
            if (r < DECOR_INNER_CLEAR_RADIUS || r > limit)
                continue;
            const f32 x = r * (f32)visual_cos_q15(phase) / 32768.0f;
            const f32 z = r * (f32)visual_sin_q15(phase) / 32768.0f;
            if (x < -limit || x > limit || z < -limit || z > limit)
                continue;
            if (x * x + z * z <
                DECOR_INNER_CLEAR_RADIUS * DECOR_INNER_CLEAR_RADIUS)
                continue;
            if (placement_blocked(out, placed, props, prop_count, x, z))
                continue;

            DecorInstance *d = &out[placed];
            d->x = x;
            d->z = z;
            d->yaw_deg = visual_unit_f32(hy) * 360.0f;
            d->scale = kind_scale((u8)DECOR_PINE, hs);
            d->kind = (u8)DECOR_PINE;
            d->variant = (u8)(hv & 3u);
            d->active = 1u;
            d->pad = 0u;
            placed++;
            break;
        }
    }
    return placed;
}

/* Phase C: distant ridge silhouettes around the full circle in
 * [0.98,1.35]*half with own pair spacing >= 3.0. Exempt from playable
 * bounds/fire keep-out/prop clearance/1.6 spacing. */
static u32 place_ridge(DecorInstance *out, u32 placed, u32 target,
                       u32 world_seed, f32 world_half_size) {
    const u64 full_turn = 0x100000000ULL;
    const u64 sector = full_turn / (u64)DECOR_RIDGE_COUNT;
    const f32 lo = DECOR_RIDGE_MIN_FRAC * world_half_size;
    const f32 hi = DECOR_RIDGE_MAX_FRAC * world_half_size;

    for (u32 i = 0u; i < (u32)DECOR_RIDGE_COUNT && placed < target; i++) {
        const u64 center = (u64)i * sector + sector / 2ULL;
        for (u32 attempt = 0u; attempt < (u32)DECOR_MAX_ATTEMPTS; attempt++) {
            const u32 salt = 0xA000u + i * 32u + attempt;
            const u32 hr = visual_hash2(world_seed, salt);
            const u32 ha = visual_hash2(world_seed, salt + 0x8000u);
            const u32 hy = visual_hash2(world_seed, salt + 0x18000u);
            const u32 hs = visual_hash2(world_seed, salt + 0x20000u);
            const u32 hv = visual_hash2(world_seed, salt + 0x28000u);

            const s32 signed_j = (s32)(ha >> 16) - 32768;
            const long long jitter =
                ((long long)sector * (long long)signed_j * 15LL) /
                (100LL * 32768LL);
            const u32 phase = (u32)((long long)center + jitter);

            const f32 r = lerp_f32(lo, hi, visual_unit_f32(hr));
            const f32 x = r * (f32)visual_cos_q15(phase) / 32768.0f;
            const f32 z = r * (f32)visual_sin_q15(phase) / 32768.0f;

            bool blocked = false;
            for (u32 k = 0u; k < placed; k++) {
                if (!out[k].active ||
                    out[k].kind != (u8)DECOR_RIDGE)
                    continue;
                const f32 dx = x - out[k].x;
                const f32 dz = z - out[k].z;
                if (dx * dx + dz * dz <
                    DECOR_RIDGE_MIN_SPACING * DECOR_RIDGE_MIN_SPACING) {
                    blocked = true;
                    break;
                }
            }
            if (blocked)
                continue;

            DecorInstance *d = &out[placed];
            d->x = x;
            d->z = z;
            d->yaw_deg = visual_unit_f32(hy) * 360.0f;
            d->scale = kind_scale((u8)DECOR_RIDGE, hs);
            d->kind = (u8)DECOR_RIDGE;
            d->variant = (u8)(hv & 3u);
            d->active = 1u;
            d->pad = 0u;
            placed++;
            break;
        }
    }
    return placed;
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

    /* Phase A — outer pine ring in fixed angular sectors. */
    const u32 ring_slots = (target < (u32)DECOR_PINE_RING_COUNT)
                               ? target
                               : (u32)DECOR_PINE_RING_COUNT;
    placed = place_pine_ring(out, ring_slots, world_seed, world_half_size,
                             limit, props, prop_count);

    /* Phase B — mid pine wall with cardinal lane windows. */
    placed = place_mid_pines(out, placed, target, world_seed,
                             world_half_size, limit, props, prop_count);

    /* Phase C — distant ridge silhouettes (outside playable bounds). */
    placed = place_ridge(out, placed, target, world_seed, world_half_size);

    /* Phase D — mixed outer/mid/inner scatter up to target. */
    const u32 scatter_slots = (target > placed) ? (target - placed) : 0u;
    for (u32 i = 0u; i < scatter_slots && placed < target; i++) {
        const u32 h_band = visual_hash2(world_seed, 0x1000u + i);
        const u32 band_roll = h_band % 100u;
        const u32 band = (band_roll < 60u) ? 0u : (band_roll < 90u) ? 1u : 2u;

        for (u32 attempt = 0u; attempt < (u32)DECOR_MAX_ATTEMPTS; attempt++) {
            const u32 salt = 0x4000u + i * 64u + attempt;
            const u32 hr = visual_hash2(world_seed, salt);
            const u32 ha = visual_hash2(world_seed, salt + 0x8000u);
            const u32 hk = visual_hash2(world_seed, salt + 0x10000u);
            const u32 hy = visual_hash2(world_seed, salt + 0x18000u);
            const u32 hs = visual_hash2(world_seed, salt + 0x20000u);
            const u32 hv = visual_hash2(world_seed, salt + 0x28000u);

            f32 lo;
            f32 hi;
            if (band == 0u) {
                lo = 0.63f * world_half_size;
                hi = 0.94f * world_half_size;
            } else if (band == 1u) {
                lo = 0.39f * world_half_size;
                hi = 0.61f * world_half_size;
            } else {
                lo = 0.20f * world_half_size;
                hi = 0.37f * world_half_size;
            }
            lo = clamp_f32(lo, DECOR_INNER_CLEAR_RADIUS, limit);
            hi = clamp_f32(hi, lo, limit);

            f32 r = lerp_f32(lo, hi, visual_unit_f32(hr));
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
            if (placement_blocked(out, placed, props, prop_count, x, z))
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
