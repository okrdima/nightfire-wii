/* visual_motion.h — deterministic presentation math (M7, contracts/core-api.md
 * §2, research D3/D4/D5/D11/D12).
 *
 * Hardware-free core: standard C11 only, no heap, no mutable globals, no wall
 * clock, no CoreRng use. All functions are pure.
 */
#ifndef NF_CORE_VISUAL_MOTION_H
#define NF_CORE_VISUAL_MOTION_H

#include "core_types.h"

typedef struct VisualCompass {
    f32 dir_x;
    f32 dir_z;
    f32 intensity;
    u8  visible;
    u8  pad[3];
} VisualCompass;

/* Murmur3-style integer finalizer; identical on every platform. */
u32 visual_hash32(u32 x);
u32 visual_hash2(u32 a, u32 b);

/* (f32)(h >> 8) * 2^-24; always in [0, 1). */
f32 visual_unit_f32(u32 h);

/* Deterministic smooth flicker in [0, 1]; 8-tick keyframes. */
f32 visual_flicker01(u32 tick, u32 salt);

/* 256-entry quarter-referenced fixed-point sine/cosine, [-32767, 32767]. */
s32 visual_sin_q15(u32 phase);
s32 visual_cos_q15(u32 phase);

/* XZ offset on a circle of `radius` at tick * phase_step. */
void visual_orbit_xz(u32 tick, f32 radius, u32 phase_step,
                     f32 *out_x, f32 *out_z);

/* Frame-rate independent approach: current + (target-current) * factor/256. */
f32 visual_approach(f32 current, f32 target, u32 factor_q8);

/* Direction/intensity toward the campfire from the player position. */
VisualCompass visual_compass(f32 player_x, f32 player_z,
                             f32 fire_x, f32 fire_z,
                             f32 near_radius, f32 far_radius);

/* Presentation fade-in: clamp(tick / duration, 0, 1); duration 0 -> 1. */
f32 visual_fade_in(u32 tick, u32 duration_ticks);

/* Number of visible carried-wood stick segments (0..4). Pure. */
u32 visual_bundle_sticks(u32 carried_count, u32 carry_limit);

#endif /* NF_CORE_VISUAL_MOTION_H */
