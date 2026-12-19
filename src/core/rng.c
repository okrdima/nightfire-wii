/* CoreRng — deterministic xorshift32 PRNG (research D8). */
#include "rng.h"

/* splitmix32-style finalizer: bijective 32-bit scramble of the seed. */
static u32 nf_scramble_seed(u32 x) {
    x += 0x9E3779B9u;
    x = (x ^ (x >> 16)) * 0x85EBCA6Bu;
    x = (x ^ (x >> 13)) * 0xC2B2AE35u;
    x ^= x >> 16;
    return x;
}

void core_rng_seed(CoreRng *rng, u32 world_seed) {
    u32 state = nf_scramble_seed(world_seed);
    if (state == 0u)
        state = 0x9E3779B9u; /* xorshift32 requires a non-zero state */
    rng->state = state;
}

u32 core_rng_next_u32(CoreRng *rng) {
    u32 x = rng->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

f32 core_rng_next_f32(CoreRng *rng) {
    /* [0,1) with a 24-bit mantissa (research D8). */
    return (f32)(core_rng_next_u32(rng) >> 8) * (1.0f / 16777216.0f);
}
