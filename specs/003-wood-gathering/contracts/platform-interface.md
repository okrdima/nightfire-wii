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


---

## Post-merge platform completion (2026-12-20)

With US2/US3 implemented on `master`, the platform layer adds:

- **Input:** `platform_input_poll()` already copies `WPAD_ButtonsDown(0)` into
  `SimInput.buttons_down`; `WPAD_BUTTON_A` (0x0008) matches core's
  `SIM_BUTTON_INTERACT`, so no platform input change was needed.
- **3D props:** `platform_render_frame()` iterates `es->static_props` and draws
  active props as low-poly cubes (branch `PLATFORM_PROP_BRANCH_SIZE = 0.50`,
  `BRANCH_COLOR`; log `PLATFORM_PROP_LOG_SIZE = 0.70`, `LOG_COLOR`).
- **3D sparks:** iterates `gc->sparks`, drawing active particles as warm cubes
  (`PLATFORM_SPARK_SIZE = 0.12`, `SPARK_COLOR`) under the same lighting/camera.
- **HUD carried:** bottom-left `C/L` line at `PLATFORM_HUD_CARRIED_Y = 438`
  from `HudSnapshot.carried_text` (`hud_snapshot_build_gc`).
- Rendering remains read-only; no gameplay math or state writes in
  `platform_render.c`.

Dolphin check (master build): props visible at boot, HUD `0/3`; scripted
pickup shows `1/3`; stoke shows a visible spark burst and returns `0/3`.
