/* CoreRng — deterministic xorshift32 PRNG (research D8).
 *
 * Output depends solely on world_seed and call order. Seed 0 is valid: a
 * splitmix-style finalizer scrambles the seed first and the state is forced
 * non-zero (the only fixed point of xorshift32).
 */
#ifndef NF_CORE_RNG_H
#define NF_CORE_RNG_H

#include "core_types.h"

typedef struct CoreRng { u32 state; } CoreRng;

void core_rng_seed(CoreRng *rng, u32 world_seed); /* splitmix-style scramble first */
u32  core_rng_next_u32(CoreRng *rng);             /* xorshift32 step               */
f32  core_rng_next_f32(CoreRng *rng);             /* [0,1), 24-bit mantissa        */

#endif /* NF_CORE_RNG_H */
