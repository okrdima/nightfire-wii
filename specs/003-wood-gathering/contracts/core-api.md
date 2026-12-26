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


---

## Post-merge master delta (2026-12-20) — FR-016 fold + US2/US3

The lane-local `ScatterConfig` API above is **superseded** on `master` (kept
here as lane history). Actual core surface now:

### `balance_config.h` (extended; FR-016 literal)

```c
/* ... M2 fields unchanged ... */
f32 pickup_range;          /* 2.5f  */
f32 stoke_range;           /* 3.0f  */
f32 carry_slow_per_prop;   /* 0.10f */
u32 prop_count;            /* 32    */
f32 prop_min_spacing;      /* 2.0f  */
f32 prop_exclusion_radius; /* 4.0f  */
f32 prop_log_fraction;     /* 0.25f */
u32 prop_max_attempts;     /* 32    */
u32 spark_burst_count;     /* 16    */
f32 spark_life_min_sec;    /* 0.25f */
f32 spark_life_max_sec;    /* 0.60f */
f32 spark_speed_min;       /* 1.5f  */
f32 spark_speed_max;       /* 4.0f  */
f32 spark_gravity;         /* 9.0f  */
f32 spark_spawn_radius;    /* 0.35f */
f32 spark_spawn_y;         /* 0.30f */
```

### `prop_scatter.h` (signature updated)

```c
u32 prop_scatter_generate(StaticProp out[MAX_PROPS], u32 world_seed,
                          const BalanceConfig *cfg, f32 world_half_size);
void prop_scatter_apply(ElephantState *es);
```

`ScatterConfig` / `scatter_config_default()` were removed. Defaults are
unchanged, so US1's bit-identical layout is preserved.

### `wood_gathering.h` (new, US2)

```c
#define WOOD_KIND_BRANCH 0u
#define WOOD_KIND_LOG    1u
#define WOOD_RESPAWN_TICKS (3u * (u32)TICK_HZ) /* 180 ticks = 3 s */

u32  wood_pickup(ElephantState *es, GoldfishContext *gc, f32 player_x, f32 player_z);
u32  wood_respawn_tick(ElephantState *es);
f32  wood_stoke(ElephantState *es, GoldfishContext *gc, f32 player_x, f32 player_z);
void wood_handle_interact(ElephantState *es, GoldfishContext *gc, f32 player_x, f32 player_z);
bool wood_near_campfire(const ElephantState *es, f32 player_x, f32 player_z);
```

- Pickup: nearest active prop with `dist² <= pickup_range²` (inclusive; lowest
  index wins ties); rejected when `carried_count >= min(carry_limit,
  MAX_CARRIED)`; sets `static_props[i].active = 0` and starts its deterministic
  `respawn_timer = WOOD_RESPAWN_TICKS`; pushes kind onto the Goldfish carried
  stack; fuel untouched.
- Respawn: `wood_respawn_tick(es)` runs once per playing tick (after
  `elephant_state_tick`, skipped when paused/flow-frozen); each inactive prop
  with a nonzero timer decrements once and becomes active again at its
  original x/z/kind when the timer hits 0. `StaticProp.respawn_timer` uses the
  existing trailing padding byte, so `sizeof(StaticProp)` stays 12 and
  `sizeof(ElephantState)` stays 1268.
- Stoke: requires `carried_count > 0` and `dist² <= stoke_range²`; pops one
  carried prop (LIFO); branch adds `stoke_min`, log adds `stoke_max`, clamped
  to `[fuel_min, fuel_max]`; emits a spark burst; returns fuel actually added.
- `wood_handle_interact`: stoke when near fire with carried wood, else pickup.
  Called by `sim_tick` on `input->buttons_down & SIM_BUTTON_INTERACT`
  (`0x0008`, mirrors `WPAD_BUTTON_A`).

### `spark.h` (new, US3, Goldfish-only)

```c
void spark_emit_burst(GoldfishContext *gc, const BalanceConfig *cfg);
void spark_update(GoldfishContext *gc, const BalanceConfig *cfg);
u32  spark_active_count(const GoldfishContext *gc);
```

Ring pool wraps modulo `MAX_PARTICLES`; count/lifetimes from `BalanceConfig`;
no function takes `ElephantState` (FR-019).

### `goldfish_ctx.h` (extended)

```c
#define MAX_CARRIED 8
/* appended to GoldfishContext: */
u16 carried_kinds[MAX_CARRIED];
u32 carried_count;
```

Transient only; zeroed by `goldfish_ctx_init`. `sizeof(GoldfishContext)`
= 5152.

### `hud_format.h` (extended, M2 signature preserved)

```c
#define HUD_TEXT_CARRIED 12
/* HudSnapshot gains: char carried_text[HUD_TEXT_CARRIED]; */
void hud_format_carried(u32 carried, u32 limit, char *out, u32 cap);
void hud_snapshot_build_gc(const ElephantState *es, const GoldfishContext *gc,
                           HudSnapshot *out);
```

`hud_snapshot_build(es, out)` keeps its M2 signature and sets `carried_text`
to `"0/<limit>"`; the platform uses `hud_snapshot_build_gc` for the live
`C/L` readout.

### `sim.h` / `sim.c` (M3 order delta)

`SIM_BUTTON_INTERACT` added. Fixed tick order becomes:

```
1.  elephant_state_tick()
1a. wood_respawn_tick() (respawn timers; deterministic)
1b. campfire_light = f(post-tick fuel)
2.  input_history push
3.  player movement (carry speed penalty) + aim
3c. spark_update()
3d. A-press → wood_handle_interact()
3e. campfire_light = f(fuel after possible stoke)   (same-tick relight)
4.  visible set
5.  telemetry
```
