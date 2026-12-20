# Contract: Platform Interface — session-start scatter wiring (deferred)

**Feature**: `003-wood-gathering` (lane: `feat/m3-scatter`) | **Date**: 2026-12-19
**Status**: **Wired on `master` post-merge (2026-12-20).** `src/platform/main.c`
now calls `prop_scatter_apply(&g_elephant)` after `elephant_state_init()` and
before the frame loop, exactly as specified below. The call is one-shot and
never inside the loop; the platform never writes `static_props` directly.

## Current session start (`src/platform/main.c`, M1, unchanged)

```c
elephant_state_init(&g_elephant, M1_WORLD_SEED);
goldfish_ctx_init(&g_goldfish);
```

## Required wiring (follow-up lane)

Exactly one new call, after `elephant_state_init()` (it reads
`g_elephant.balance.world_half_size`, installed by init) and before the frame
loop:

```c
#include "prop_scatter.h"   /* added to main.c includes */

elephant_state_init(&g_elephant, M1_WORLD_SEED);
prop_scatter_apply(&g_elephant);   /* NEW: deterministic seeded layout */
goldfish_ctx_init(&g_goldfish);
```

Rules for the wiring lane (Constitution I/IV):

1. The platform calls **only** `prop_scatter_apply()` — it must never write
   `static_props` fields directly, never seed or call `CoreRng` itself.
2. Re-seeding a session (new `world_seed`) must re-run
   `elephant_state_init` → `prop_scatter_apply` in that order; re-`apply`
   alone is idempotent per seed and safe.
3. The call is one-shot at session start, never inside the frame loop
   (session-start cost is bounded per research D4; per-tick cost is zero).
4. Rendering props (GRRLIB billboards/primitives reading
   `g_elephant.static_props[i].active/x/z/kind`) is a platform-lane concern
   and out of scope for both this lane and the wiring note beyond: the
   render path consumes `ElephantState` read-only, as M2's HUD does.

## Verification hook for the wiring lane

`make all` (devkitPPC) must stay green, and a Dolphin run with the fixed
`M1_WORLD_SEED` must show the same prop layout every boot (SC-009 on
hardware). Host-side proof already exists in this lane: the determinism
suite covers bit-identical layouts for the same seed.
