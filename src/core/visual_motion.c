/* visual_motion.c — deterministic presentation math (M7, research D4/D5). */
#include "visual_motion.h"

#include <math.h>

static const s16 k_sin_q15[256] = {
         0,    804,   1608,   2410,   3212,   4011,   4808,   5602,
      6393,   7179,   7962,   8739,   9512,  10278,  11039,  11793,
     12539,  13279,  14010,  14732,  15446,  16151,  16846,  17530,
     18204,  18868,  19519,  20159,  20787,  21403,  22005,  22594,
     23170,  23731,  24279,  24811,  25329,  25832,  26319,  26790,
     27245,  27683,  28105,  28510,  28898,  29268,  29621,  29956,
     30273,  30571,  30852,  31113,  31356,  31580,  31785,  31971,
     32137,  32285,  32412,  32521,  32609,  32678,  32728,  32757,
     32767,  32757,  32728,  32678,  32609,  32521,  32412,  32285,
     32137,  31971,  31785,  31580,  31356,  31113,  30852,  30571,
     30273,  29956,  29621,  29268,  28898,  28510,  28105,  27683,
     27245,  26790,  26319,  25832,  25329,  24811,  24279,  23731,
     23170,  22594,  22005,  21403,  20787,  20159,  19519,  18868,
     18204,  17530,  16846,  16151,  15446,  14732,  14010,  13279,
     12539,  11793,  11039,  10278,   9512,   8739,   7962,   7179,
      6393,   5602,   4808,   4011,   3212,   2410,   1608,    804,
         0,   -804,  -1608,  -2410,  -3212,  -4011,  -4808,  -5602,
     -6393,  -7179,  -7962,  -8739,  -9512, -10278, -11039, -11793,
    -12539, -13279, -14010, -14732, -15446, -16151, -16846, -17530,
    -18204, -18868, -19519, -20159, -20787, -21403, -22005, -22594,
    -23170, -23731, -24279, -24811, -25329, -25832, -26319, -26790,
    -27245, -27683, -28105, -28510, -28898, -29268, -29621, -29956,
    -30273, -30571, -30852, -31113, -31356, -31580, -31785, -31971,
    -32137, -32285, -32412, -32521, -32609, -32678, -32728, -32757,
    -32767, -32757, -32728, -32678, -32609, -32521, -32412, -32285,
    -32137, -31971, -31785, -31580, -31356, -31113, -30852, -30571,
    -30273, -29956, -29621, -29268, -28898, -28510, -28105, -27683,
    -27245, -26790, -26319, -25832, -25329, -24811, -24279, -23731,
    -23170, -22594, -22005, -21403, -20787, -20159, -19519, -18868,
    -18204, -17530, -16846, -16151, -15446, -14732, -14010, -13279,
    -12539, -11793, -11039, -10278,  -9512,  -8739,  -7962,  -7179,
     -6393,  -5602,  -4808,  -4011,  -3212,  -2410,  -1608,   -804
};

u32 visual_hash32(u32 x) {
    x ^= x >> 16;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;
    return x;
}

u32 visual_hash2(u32 a, u32 b) {
    return visual_hash32(a ^ visual_hash32(b + 0x9E3779B9u));
}

f32 visual_unit_f32(u32 h) {
    return (f32)(h >> 8) * (1.0f / 16777216.0f);
}

f32 visual_flicker01(u32 tick, u32 salt) {
    const u32 k = tick >> 3;
    const u32 f = tick & 7u;
    const f32 a = visual_unit_f32(visual_hash2(k, salt));
    const f32 b = visual_unit_f32(visual_hash2(k + 1u, salt));
    return a + (b - a) * ((f32)f / 8.0f);
}

s32 visual_sin_q15(u32 phase) {
    return (s32)k_sin_q15[(phase >> 24) & 0xFFu];
}

s32 visual_cos_q15(u32 phase) {
    return visual_sin_q15(phase + 0x40000000u);
}

void visual_orbit_xz(u32 tick, f32 radius, u32 phase_step,
                     f32 *out_x, f32 *out_z) {
    const u32 phase = (u32)((u64)tick * (u64)phase_step);
    if (out_x != (f32 *)0)
        *out_x = radius * (f32)visual_cos_q15(phase) / 32768.0f;
    if (out_z != (f32 *)0)
        *out_z = radius * (f32)visual_sin_q15(phase) / 32768.0f;
}

f32 visual_approach(f32 current, f32 target, u32 factor_q8) {
    if (factor_q8 == 0u)
        return current;
    if (factor_q8 >= 256u)
        return target;
    return current + (target - current) * ((f32)factor_q8 / 256.0f);
}

VisualCompass visual_compass(f32 player_x, f32 player_z,
                             f32 fire_x, f32 fire_z,
                             f32 near_radius, f32 far_radius) {
    VisualCompass out;
    out.dir_x = 0.0f;
    out.dir_z = 0.0f;
    out.intensity = 0.0f;
    out.visible = 0u;
    out.pad[0] = 0u;
    out.pad[1] = 0u;
    out.pad[2] = 0u;

    f32 near = near_radius;
    f32 far = far_radius;
    if (near <= 0.0f || far <= near) {
        near = 0.0f;
        far = (far_radius > 1.0f) ? far_radius : 1.0f;
    }

    const f32 dx = fire_x - player_x;
    const f32 dz = fire_z - player_z;
    const f32 d2 = dx * dx + dz * dz;
    if (d2 < near * near)
        return out;

    const f32 d = sqrtf(d2);
    if (d <= 0.0f)
        return out;

    out.dir_x = dx / d;
    out.dir_z = dz / d;
    f32 t = (d - near) / (far - near);
    if (t < 0.0f)
        t = 0.0f;
    else if (t > 1.0f)
        t = 1.0f;
    out.intensity = t;
    out.visible = 1u;
    return out;
}

f32 visual_fade_in(u32 tick, u32 duration_ticks) {
    if (duration_ticks == 0u)
        return 1.0f;
    f32 t = (f32)tick / (f32)duration_ticks;
    if (t < 0.0f)
        t = 0.0f;
    else if (t > 1.0f)
        t = 1.0f;
    return t;
}

u32 visual_bundle_sticks(u32 carried_count, u32 carry_limit) {
    if (carried_count == 0u || carry_limit == 0u)
        return 0u;
    const u32 carried = (carried_count < carry_limit) ? carried_count
                                                       : carry_limit;
    /* M9 (contract core-api §7): carry limits up to 4 show the exact stick
     * count (default limit 3 -> 0/1/2/3); larger limits map 1..4. */
    if (carry_limit <= 4u)
        return carried;
    const u64 num = (u64)(carried - 1u) * 3u;
    return 1u + (u32)(num / (u64)(carry_limit - 1u));
}
