/* prop_scatter.c — deterministic seeded prop scattering (M3, FR-015/FR-016).
 *
 * Bounded rejection sampling on CoreRng (research D1): candidates are drawn
 * uniformly from the clearing, rejected when strictly inside the campfire
 * exclusion disc or strictly closer than min_spacing to a placed prop, and
 * each prop gets a fixed attempt budget. Pure w.r.t. its arguments: no heap,
 * no globals, no wall-clock access; identical inputs produce a bit-identical
 * output array.
 */
#include "prop_scatter.h"

#include <stdbool.h>
#include <string.h>

#include "rng.h"

ScatterConfig scatter_config_default(void) {
    ScatterConfig cfg;
    cfg.prop_count = 32u;
    cfg.min_spacing = 2.0f;
    cfg.exclusion_radius = 4.0f;
    cfg.log_fraction = 0.25f;
    cfg.max_attempts_per_prop = 32u;
    return cfg;
}

/* Map a CoreRng f32 in [0,1) onto the clearing span [-half, +half). */
static f32 nf_scatter_span(f32 unit, f32 half) {
    return (unit * 2.0f - 1.0f) * half;
}

u32 prop_scatter_generate(StaticProp out[MAX_PROPS], u32 world_seed,
                          const ScatterConfig *cfg, f32 world_half_size) {
    /* Deterministic full initialization: slots beyond the count stay zeroed
     * (including struct padding) regardless of prior array contents. */
    memset(out, 0, (size_t)MAX_PROPS * sizeof *out);

    CoreRng rng;
    core_rng_seed(&rng, world_seed);

    const u32 want = (cfg->prop_count < (u32)MAX_PROPS) ? cfg->prop_count
                                                        : (u32)MAX_PROPS;
    const f32 excl2 = cfg->exclusion_radius * cfg->exclusion_radius;
    const f32 spacing2 = cfg->min_spacing * cfg->min_spacing;

    u32 placed = 0u;
    while (placed < want) {
        bool accepted = false;
        f32 x = 0.0f;
        f32 z = 0.0f;
        for (u32 attempt = 0u; attempt < cfg->max_attempts_per_prop; attempt++) {
            x = nf_scatter_span(core_rng_next_f32(&rng), world_half_size);
            z = nf_scatter_span(core_rng_next_f32(&rng), world_half_size);
            if (x * x + z * z < excl2)
                continue; /* strictly inside the campfire keep-out disc */
            bool clear = true;
            for (u32 j = 0u; j < placed; j++) {
                const f32 dx = x - out[j].x;
                const f32 dz = z - out[j].z;
                if (dx * dx + dz * dz < spacing2) {
                    clear = false;
                    break;
                }
            }
            if (clear) {
                accepted = true;
                break;
            }
        }
        if (!accepted)
            break; /* attempt budget exhausted: stop generation early */
        out[placed].x = x;
        out[placed].z = z;
        out[placed].kind =
            (core_rng_next_f32(&rng) < cfg->log_fraction) ? 1u : 0u;
        out[placed].active = 1u;
        placed++;
    }
    return placed;
}

void prop_scatter_apply(ElephantState *es) {
    const ScatterConfig cfg = scatter_config_default();
    (void)prop_scatter_generate(es->static_props, es->world_seed, &cfg,
                                es->balance.world_half_size);
}
