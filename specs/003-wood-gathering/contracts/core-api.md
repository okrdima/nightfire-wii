# Contract: Core C API — `prop_scatter.h` (new module)

**Feature**: `003-wood-gathering` (lane: `feat/m3-scatter`) | **Date**: 2026-12-19
**Scope**: The public surface of the new hardware-free scatter module. Follows
the M1 core-api hard rules (`specs/001-engine-skeleton/contracts/core-api.md`):
standard C11 only, no hardware headers, no heap, no globals, no wall-clock,
every function deterministic (same inputs ⇒ bit-identical outputs).
Types are defined in [data-model.md](../data-model.md).

---

## `prop_scatter.h`

```c
#ifndef NF_CORE_PROP_SCATTER_H
#define NF_CORE_PROP_SCATTER_H

#include "core_types.h"
#include "elephant_state.h"   /* StaticProp, ElephantState, MAX_PROPS */

/* Frozen scatter tunables (research D2; data-model §2). Stack-local table,
 * never stored in ElephantState/GoldfishContext, never persisted. */
typedef struct ScatterConfig {
    u32 prop_count;             /* 32   desired count; clamped to MAX_PROPS */
    f32 min_spacing;            /* 2.0f minimum distance between props      */
    f32 exclusion_radius;       /* 4.0f keep-out disc around campfire (0,0) */
    f32 log_fraction;           /* 0.25f P(kind == 1) per accepted prop     */
    u32 max_attempts_per_prop;  /* 32   rejection budget; stop on exhaustion */
} ScatterConfig;

/* Returns the frozen default table (research D4). Pure, returns by value. */
ScatterConfig scatter_config_default(void);

/* Pure generator (data-model §5). Fully initializes out[0..MAX_PROPS)
 * (deterministic zero-fill, then placement), then places
 * min(cfg->prop_count, MAX_PROPS) props via CoreRng seeded from world_seed
 * (splitmix scramble; seed 0 valid). Boundary-inclusive geometry: a prop is
 * rejected iff strictly inside the exclusion disc or strictly closer than
 * min_spacing (research D6). Attempt-budget exhaustion stops generation
 * early. Returns the number of props placed (0..MAX_PROPS). Never writes
 * out[MAX_PROPS] or beyond; never reads/writes any other memory. */
u32 prop_scatter_generate(StaticProp out[MAX_PROPS], u32 world_seed,
                          const ScatterConfig *cfg, f32 world_half_size);

/* Session-start entry point (Constitution I sanctioned writer). Regenerates
 * es->static_props from es->world_seed using scatter_config_default() and
 * es->balance.world_half_size. Writes ONLY es->static_props — every other
 * field is bit-unchanged. Must be called after elephant_state_init()
 * (contracts/platform-interface.md). Deterministic; idempotent per seed. */
void prop_scatter_apply(ElephantState *es);

#endif /* NF_CORE_PROP_SCATTER_H */
```

## Determinism guarantee (binding)

For identical `(world_seed, *cfg, world_half_size)`, `prop_scatter_generate`
produces a bit-identical `out` array on every call and every build of the
same source: the draw sequence is source-pinned (research D8), all geometry
uses squared-distance comparisons (no transcendentals), and the host build
keeps `-ffp-contract=off`. Asserted by `memcmp`-based host tests
(FR-021 scatter slice, SC-009).

## Invariants (post-conditions, test-pinned)

Let `n = prop_scatter_generate(...)` return value:

1. `n <= MAX_PROPS` and `n <= cfg->prop_count`.
2. For `i < n`: `out[i].active == 1`; `out[i].kind ∈ {0, 1}`;
   `|out[i].x|, |out[i].z| <= world_half_size`;
   `out[i].x² + out[i].z² >= cfg->exclusion_radius²`;
   for all `j < i`: `(dx² + dz²) >= cfg->min_spacing²`.
3. For `n <= i < MAX_PROPS`: `out[i]` is entirely zero (`active == 0`).
4. `prop_scatter_apply(es)` post-state: `es->static_props` satisfies 1–3 with
   the frozen default config; all other `es` fields bit-identical to pre-call.

## Out of scope (deferred lanes — do not implement here)

- Pickup / carry / stoke transitions (US2, FR-017/018) — require `sim.c`
  wiring and a carry-count field; both read-only in this lane.
- Spark emission (US3, FR-019) — depends on US2.
- Rendering of props (platform) — no platform file is touched in this lane.
