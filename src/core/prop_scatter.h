/* prop_scatter.h — deterministic seeded prop scattering (M3, FR-015/FR-016).
 *
 * Hardware-free core module: standard C11 only, no heap, no globals, no
 * wall-clock access. Output depends solely on (world_seed, *cfg, half_size)
 * via CoreRng; identical inputs produce a bit-identical layout.
 *
 * Tunables live in the frozen ScatterConfig table (research D2): the
 * read-only BalanceConfig header has no scatter fields in this lane, so the
 * table preserves FR-016's intent (single source of truth, no hard-coded
 * literals in generation logic).
 */
#ifndef NF_CORE_PROP_SCATTER_H
#define NF_CORE_PROP_SCATTER_H

#include "core_types.h"
#include "elephant_state.h" /* StaticProp, ElephantState, MAX_PROPS */

typedef struct ScatterConfig {
    u32 prop_count;             /* 32    desired count; clamped to MAX_PROPS */
    f32 min_spacing;            /* 2.0f  minimum distance between props      */
    f32 exclusion_radius;       /* 4.0f  keep-out disc around campfire (0,0) */
    f32 log_fraction;           /* 0.25f P(kind == 1) per accepted prop      */
    u32 max_attempts_per_prop;  /* 32    rejection budget; stop on exhaustion */
} ScatterConfig;

/* Returns the frozen default table (research D4). Pure, returns by value. */
ScatterConfig scatter_config_default(void);

/* Pure generator (data-model §5). Fully initializes out[0..MAX_PROPS)
 * (deterministic zero-fill, then placement), then places
 * min(cfg->prop_count, MAX_PROPS) props via CoreRng seeded from world_seed.
 * Boundary-inclusive geometry: a prop is rejected iff strictly inside the
 * exclusion disc or strictly closer than min_spacing to an already-placed
 * prop. Attempt-budget exhaustion stops generation early. Returns the
 * number of props placed (0..MAX_PROPS). Never writes out[MAX_PROPS] or
 * beyond; touches no other memory. */
u32 prop_scatter_generate(StaticProp out[MAX_PROPS], u32 world_seed,
                          const ScatterConfig *cfg, f32 world_half_size);

/* Session-start entry point (Constitution I sanctioned writer). Regenerates
 * es->static_props from es->world_seed using scatter_config_default() and
 * es->balance.world_half_size. Writes ONLY es->static_props — every other
 * field is bit-unchanged. Deterministic; idempotent per seed. Must be called
 * after elephant_state_init(). */
void prop_scatter_apply(ElephantState *es);

#endif /* NF_CORE_PROP_SCATTER_H */
