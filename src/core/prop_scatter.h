/* prop_scatter.h — deterministic seeded prop scattering (M3, FR-015/FR-016).
 *
 * Hardware-free core module: standard C11 only, no heap, no globals, no
 * wall-clock access. Output depends solely on (world_seed, *cfg, half_size)
 * via CoreRng; identical inputs produce a bit-identical layout.
 *
 * FR-016: prop count, minimum spacing, campfire exclusion radius, log mix,
 * and the attempt budget all live in BalanceConfig (single source of truth;
 * no hard-coded literals in generation logic).
 */
#ifndef NF_CORE_PROP_SCATTER_H
#define NF_CORE_PROP_SCATTER_H

#include "balance_config.h"
#include "core_types.h"
#include "elephant_state.h" /* StaticProp, ElephantState, MAX_PROPS */

/* Pure generator (data-model §5). Fully initializes out[0..MAX_PROPS)
 * (deterministic zero-fill, then placement), then places
 * min(cfg->prop_count, MAX_PROPS) props via CoreRng seeded from world_seed.
 * Boundary-inclusive geometry: a prop is rejected iff strictly inside the
 * exclusion disc or strictly closer than min_spacing to an already-placed
 * prop. Attempt-budget exhaustion stops generation early. Returns the
 * number of props placed (0..MAX_PROPS). Never writes out[MAX_PROPS] or
 * beyond; touches no other memory. */
u32 prop_scatter_generate(StaticProp out[MAX_PROPS], u32 world_seed,
                          const BalanceConfig *cfg, f32 world_half_size);

/* Session-start entry point (Constitution I sanctioned writer). Regenerates
 * es->static_props from es->world_seed using es->balance (FR-016) and
 * es->balance.world_half_size. Writes ONLY es->static_props — every other
 * field is bit-unchanged. Deterministic; idempotent per seed. Must be called
 * after elephant_state_init(). */
void prop_scatter_apply(ElephantState *es);

#endif /* NF_CORE_PROP_SCATTER_H */
