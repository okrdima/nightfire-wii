# Core API Contract: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Feature**: `specs/009-mood-ui-gameplay-polish`
**Scope**: Core gameplay/visual modules in `src/core/` extended for M9:
`balance_config`, `game_mode`, `enemy`, new `theft.*`, `goldfish_ctx`,
`wood_gathering`, `visual_motion`, `visual_theme`, `decor_layout`,
`audio_events`, and the `sim.c` tick-order wiring.

This contract layers on top of
`specs/008-reference-art-upgrade/contracts/core-api.md` and
`specs/007-visual-identity-pass/contracts/core-api.md`. All prior core
contracts remain in force unless explicitly extended or superseded below. All
modules remain hardware-free standard C11 (no `ogc`/`gccore.h`/`wiiuse`/
`grrlib.h`), no heap, no mutable globals, no wall-clock access, no `CoreRng`
outside deterministic seeded core transitions (M9 adds none), and no
`ElephantState`/`GoldfishContext` writes from presentation.

Exact struct sizes, offsets, palette values, balance tables, decor phases and
test updates are pinned in [../data-model.md](../data-model.md).

---

## 1. `balance_config.h` + `elephant_state.c` + `game_mode.c`

### 1.1 `BalanceConfig` (220 bytes)

Two `u32` fields are appended after `swing_debounce_ticks`; all existing fields
keep order/semantics:

```c
u32 theft_protection_ticks; /* 120u; window after theft before next steal */
u32 feedback_flash_ticks;   /* 30u;  HUD feedback display duration */
```

`balance_config_default()` (Survival) changes to:
- `base_drain_per_sec = 0.85f`
- `difficulty_factor = 0.035f`
- `enemy_count = 4u`
- `enemy_approach_rate_min = 0.20f`
- `enemy_approach_rate_max = 2.20f`
- `theft_protection_ticks = 120u`
- `feedback_flash_ticks = 30u`

All other defaults remain exactly as in M8 (see data-model §2.2 for the full
unchanged list and explicit "unchanged" list).

`balance_config_for_mode()` presets:
- **Survival**: `balance_config_default()` unchanged.
- **Chill**: overrides only `base_drain_per_sec = 0.40f`,
  `difficulty_factor = 0.020f`, `enemy_count = 0u`; inherits the default
  approach rates (`0.20/2.20`, unused with zero enemies) and M9 tunables
  (`120u`/`30u`).
- **Hardcore**: overrides only `base_drain_per_sec = 1.60f`,
  `difficulty_factor = 0.090f`, `enemy_count = 10u`,
  `enemy_approach_rate_min = 0.35f`, `enemy_approach_rate_max = 2.80f`;
  inherits M9 tunables (`120u`/`30u`).
- Invalid mode falls back to Survival via existing `game_mode_info`/
  `balance_config_for_mode` rules.

Mode metadata strings (`"SURVIVAL"`, `"CHILL"`, `"HARDCORE"` + descriptions)
are unchanged. `enemy_spawn_apply`, `enemy_update` reach/harass/contact math,
`elephant_state_tick` drain formula, and prop scatter are unchanged; only the
tunable values above differ.

**Rules**
- `balance_config_default()` remains pure and returns by value; no globals.
- `BalanceConfig` layout pin: 220 bytes; `ElephantState` stays 1268 bytes.
- Host tests pin defaults/presets, 60-tick idle fuel
  (`99.132797 / 99.590172 / 98.355751`) and scripted mode pacing
  (Chill longest, Hardcore shortest, Chill zero enemies). Explicit-config
  tests that construct their own `BalanceConfig` keep working unchanged.

---

## 2. `enemy.h/.c` — Catch Detection

### 2.1 `EnemyTickResult` (16 bytes, fields by name)

```c
typedef struct EnemyTickResult {
    u32 alive_count;    /* unchanged semantics */
    u32 harass_count;   /* unchanged semantics */
    u32 catch_slot;     /* lowest alive slot within reach of player; 0xFFFFFFFFu none */
    u8  contact;        /* unchanged: any alive enemy within reach of campfire at fuel <= fuel_min */
    u8  player_catch;   /* 1 if any alive enemy within reach of player */
    u8  pad[2];         /* zero */
} EnemyTickResult;
```

Field reorder is deliberate so existing-by-name access compiles unchanged and
the struct stays 16 bytes. Existing explicit initializers must be checked by
the compiler/tests; production code assigns every field.

### 2.2 Catch rule

`enemy_update(...)` keeps its signature and all existing movement/repel/
destroy/harass/contact logic. After an alive enemy's final clamped position:

- Compute `dx = e->x - player_x`, `dz = e->z - player_z`.
- If `dx*dx + dz*dz <= cfg->enemy_reach_radius * cfg->enemy_reach_radius`
  (inclusive, same `reach2` used for harass):
  - increment `harass_count` (unchanged);
  - if `player_catch == 0` or `i < catch_slot`, set `player_catch = 1` and
    `catch_slot = i` (scanning ascending `i` naturally yields lowest alive
    slot; destroyed/light-destroyed slots are skipped and never catch).
- Catch detection is independent of fuel, light radius, and `contact`.
- No-catch/early-return results: `player_catch = 0`,
  `catch_slot = 0xFFFFFFFFu`, `pad` zero, `contact/alive_count/harass_count`
  as before.
- Eliminating/being destroyed by the flashlight/light step still skips catch
  (existing `continue` path leaves `alive = 0`).

### 2.3 Tests

Cover: inclusive boundary, catch with fuel > fuel_min (contact stays 0),
catch with zero carried (detection still reports), lowest-slot selection with
multiple overlapping enemies, destroyed slots excluded, no-catch sentinel,
and unchanged alive/harass/contact behavior.

---

## 3. `goldfish_ctx.h` — Transient `FeedbackState`

### 3.1 Struct

Append after `ControlsState controls` (offset 5988; total 6016 bytes):

```c
typedef struct FeedbackState {
    u32 theft_cooldown_ticks; /* remaining protection window; 0 = armed */
    u32 theft_flash_ticks;    /* remaining STOLEN! display */
    u32 pickup_flash_ticks;   /* remaining +1 WOOD display */
    u32 stoke_flash_ticks;    /* remaining STOKED display */
    u32 total_stolen;         /* successful thefts this session */
    u32 last_theft_enemy;     /* slot of last thief; 0xFFFFFFFFu = none */
} FeedbackState;              /* sizeof == 24 */

typedef struct GoldfishContext {
    /* ... unchanged M1–M6 fields ... */
    ControlsState  controls;  /* offset 5980..5987 */
    FeedbackState  feedback;  /* offset 5988..6011 (M9) */
    /* 4 bytes tail pad to 6016, zero from init */
} GoldfishContext;
```

### 3.2 Initialization

`goldfish_ctx_init(GoldfishContext *gc)`:
1. `memset(gc, 0, sizeof *gc);`
2. `gc->feedback.last_theft_enemy = 0xFFFFFFFFu;`

After the call all fields/padding are zero except that sentinel. No field from
a prior session is observable. `goldfish_record_frame` is unchanged.
`game_flow_start_session` already calls `goldfish_ctx_init`, so restart/mode
change resets all feedback timers, theft counters and bundle derivation
automatically.

### 3.3 Timers

All timer fields are `u32` remaining-tick counts (no wall clock, no floats):

- Decrement each non-zero timer by exactly 1 at the start of the playing enemy
  step (see §5 tick order), only while screen is `PLAYING`.
- Pause/game-over: flow gate returns before simulation → timers freeze.
- Same-tick theft ordering: timers decrement first, then enemy update/contact
  latch, then theft evaluation. A cooldown set to `120` at tick `T` is `0` at
  tick `T + 120`, allowing theft on that tick.
- `total_stolen` and `last_theft_enemy` are session-cumulative, never
  decremented, reset only by `goldfish_ctx_init`.

### 3.4 Tests

Init postcondition (including memset/sentinel exception in existing
`test_egm_state.c`), pause/game-over freeze, decrement-to-zero boundary,
restart reset, and that no field is ever written by presentation (platform
compiles against `const`).

---

## 4. `theft.h/.c` — New Core Module (Enemy Stick Theft)

### 4.1 Responsibilities

Pure deterministic theft step and timers over EGM pointers; hardware-free
standard C11, no heap, no globals, no wall clock, no `CoreRng`. Reads
`es->balance`, `gc->feedback`, `gc->carried_count/kinds`, `gc->session_over`;
writes only `gc->carried_count`, `gc->carried_kinds[]`, `gc->feedback`, and
the audio event ring via `audio_emit_event`.

### 4.2 Target API

```c
#ifndef NF_CORE_THEFT_H
#define NF_CORE_THEFT_H

#include "enemy.h"
#include "elephant_state.h"
#include "goldfish_ctx.h"

/* Decrement non-zero FeedbackState timers by 1. Called once per playing tick
 * at the start of the enemy step. Safe on NULL. */
void theft_timers_tick(GoldfishContext *gc);

/* Evaluate catch theft after enemy_update + contact latch. See rule table
 * in data-model §5. Safe on NULL; no-op while session_over != 0. */
void theft_step(ElephantState *es, GoldfishContext *gc,
                const EnemyTickResult *er);

#endif
```

Naming of additional read-only helpers (e.g. flash selection) is internal;
the behavior below is normative.

### 4.3 Rule Table (Normative)

Precondition: called in `sim_tick` step 3g after `theft_timers_tick` and
`enemy_update`, after the contact latch (`gc->session_over` may have become
`1` this tick). Flow gate guarantees PLAYING.

| Step | Condition | Behavior |
|------|-----------|----------|
| 1 | `er == NULL` or `es == NULL` or `gc == NULL` | Return, no mutation |
| 2 | `gc->session_over != 0` | Return; no theft/cooldown/audio/feedback (contact-latch tick never steals) |
| 3 | `er->player_catch == 0` | Return |
| 4 | `gc->feedback.theft_cooldown_ticks > 0` | Return (cooldown/protection window active) |
| 5 | `gc->carried_count == 0` | Return; no feedback, no cooldown arm/re-arm, no counter change |
| 6 | Otherwise (`player_catch != 0`, cooldown `== 0`, carried `> 0`) | **Theft**: `gc->carried_count--`; `gc->carried_kinds[gc->carried_count] = 0` (LIFO pop of last stick); `gc->feedback.theft_cooldown_ticks = es->balance.theft_protection_ticks`; `gc->feedback.theft_flash_ticks = es->balance.feedback_flash_ticks`; `gc->feedback.total_stolen++`; `gc->feedback.last_theft_enemy = er->catch_slot`; `(void)audio_emit_event(gc, (u32)AUDIO_CUE_THEFT, 1.0f)` |

Consequences (pinned):
- Exactly one stick per successful catch/protection window; never below zero;
  zero carried steals nothing; overlapping enemies at most one per window.
- Default window 120 ticks: next theft permitted at tick `T + 120` or later;
  at `T + 119` cooldown still `> 0` (after decrement it is `1`).
- Deterministic slot (`er->catch_slot`, lowest alive in range); LIFO kind
  removed from `carried_kinds[]`; bundle count derived next frame shrinks.
- Same-tick pickup happens at step 3e before step 3g, so a just-picked stick
  can be stolen the same tick; a stoke at 3e reduces count before theft sees
  it. Pickup/stoke events are emitted in step 3e, THEFT is emitted in step
  3g, and `audio_update` (3h) may emit proximity hiss/fire-out afterward;
  therefore same-tick event sequence order is: interact pickups/stokes <
  THEFT < proximity/fire-out from `audio_update`.
- No new enemy types, combat, health, save fields, or mechanics.

### 4.4 Tests

Cover every row of the table plus: `player_catch` with `carried_count=1`
reaches 0 and stays 0 on next catch; LIFO branch/log kind removed; cooldown
boundary at 120 exactly; overlapping enemies across ticks yield one steal per
window; pause/game-over freeze; restart resets counters/timers; THEFT event
count/intensity/sequence order; destroyed slot never selected (via
`enemy_update` result).

---

## 5. `sim.c` — Fixed Tick Order with Theft

Existing order preserved; M9 inserts timers and theft in step 3g. Normative
order (document in `sim.c`/`sim.h` comments):

1. Flow gate (`game_flow_handle_input` + screen check): non-playing screens
   freeze all simulation/timers; pause/restart/transition handled here.
2. Elephant tick (`elephant_state_tick`).
3. Prop respawn (`wood_respawn_tick`).
4. Derived light from post-tick fuel.
5. Input ring push.
6. Player movement/aim.
7. Controls (`controls_tick`: dash/swing).
8. Spark update.
9. Interact (A/swing → `wood_handle_interact`: pickup or stoke; sets flash
   timers/audio/sparks on success).
10. Derived light refresh (same-tick stoke relight).
11. Enemy step (only while `!gc->session_over`):
    - `theft_timers_tick(gc)` — decrement feedback/cooldown timers once per
      playing tick;
    - build flashlight cone; `EnemyTickResult er = enemy_update(...)`;
    - if `er.contact != 0` set `gc->session_over = 1`;
    - `theft_step(es, gc, &er)` (internal `session_over` guard ensures a
      contact-latch tick does not steal);
    - harass fuel drain if `harass > 0 && !gc->session_over` (refresh derived
      light as before).
12. `audio_update` (derived audio bed + proximity/fire-out event emission).
13. Visible set, telemetry++, game-over transition.

No other module may call `theft_step`/`theft_timers_tick` in the shipping sim
path. Direct-core tests may call them explicitly to exercise boundaries. The
order above is deterministic and free of wall clock/heap/`CoreRng`.

---

## 6. `wood_gathering.h/.c` — Target Helper, Prompts, Flash Timers

### 6.1 Types and helper

```c
typedef enum WoodInteractAction {
    WOOD_ACTION_NONE = 0,
    WOOD_ACTION_PICKUP,
    WOOD_ACTION_STOKE
} WoodInteractAction;

#define WOOD_NO_PROP_INDEX 0xFFFFFFFFu

typedef struct WoodInteractTarget {
    u32 action;          /* WoodInteractAction */
    u32 prop_index;      /* StaticProp index or WOOD_NO_PROP_INDEX */
    f32 x, z;            /* campfire (0,0) for STOKE; prop pos otherwise */
    const char *prompt;  /* static string literal or NULL */
} WoodInteractTarget;

void wood_interact_target(const ElephantState *es,
                          const GoldfishContext *gc,
                          f32 player_x, f32 player_z,
                          WoodInteractTarget *out);
```

Rules:
- If `out == NULL`: return. Otherwise initialize
  `action = WOOD_ACTION_NONE`, `prop_index = WOOD_NO_PROP_INDEX`, `x = z = 0`,
  `prompt = NULL`; if `es == NULL || gc == NULL`, return that default.
- **STOKE** takes precedence: if `gc->carried_count > 0 &&
  wood_near_campfire(es, px, pz)`, set `action = WOOD_ACTION_STOKE`,
  `prop_index = WOOD_NO_PROP_INDEX`, `x = z = 0`, prompt `"A: STOKE"`.
- Otherwise scan all `MAX_PROPS` active props with the **same selection loop
  and inclusive boundary** as `wood_pickup`: nearest squared distance `d² <=
  pickup_range²`, lowest index wins ties (update only when `best < 0 || d2 <
  best_d2`, no update on equal distance).
  - If found and `gc->carried_count < min(es->balance.carry_limit,
    MAX_CARRIED)`: `action = WOOD_ACTION_PICKUP`, `prop_index = index`,
    `x/z = prop.x/z`, prompt `"A: PICK UP"`.
  - If found at effective carry cap: `action = WOOD_ACTION_NONE`,
    `prop_index = index`, `x/z = prop.x/z`, prompt `"CARRY FULL"` (world
    target still highlighted but action unavailable).
- Else remain default NONE/`WOOD_NO_PROP_INDEX`/NULL prompt.
- Never mutates `es`/`gc`; pure; no heap; deterministic. Prompt pointers are
  static string literals with exact text `"A: PICK UP"`, `"A: STOKE"`,
  `"CARRY FULL"` (presentation uses them verbatim; fallback ignores).

### 6.2 Pickup/stoke hooks

- `wood_pickup` on success (still returns 1, still emits pickup audio, still
  updates prop respawn timer/LIFO/`carried_count`): additionally set
  `gc->feedback.pickup_flash_ticks = es->balance.feedback_flash_ticks`.
  On rejection (no prop/at cap) do not touch flash timers.
- `wood_stoke` on success (stick consumed; returns fuel added, even when
  clamped at `fuel_max`/`fuel_min`): additionally set
  `gc->feedback.stoke_flash_ticks = es->balance.feedback_flash_ticks`.
  On rejection (no carried/out of range) do not touch flash timers.
- Existing `wood_handle_interact`, `wood_near_campfire`, audio/spark/count
  behavior unchanged; `wood_pickup`/`wood_stoke` signatures unchanged.
  `theft_step` may later decrement `carried_count`/flash timers; no new
  ordering exceptions beyond §4.3.

### 6.3 Tests

Target selection (stoke precedence even if a prop in range; inclusive range
boundary; nearest; equal-distance lowest index; cap yields NONE + prop index +
`"CARRY FULL"`; none; null-safety; no mutation), flash timer set only on
success (including fuel-clamped stoke), and existing M3 wood tests unchanged
except where they check new flash fields.

---

## 7. `visual_motion.h/.c` — Carried Bundle Mapping

`u32 visual_bundle_sticks(u32 carried_count, u32 carry_limit)`:

1. `carried_count == 0` or `carry_limit == 0` → `0`.
2. Clamp `carried = min(carried_count, carry_limit)`.
3. If `carry_limit <= 4` → return `min(carried, 4)` (exact count; default
   limit 3 → 0/1/2/3; limit 4 exact up to 4).
4. If `carry_limit > 4` → `1 + (u32)(((u64)(carried - 1) * 3u) /
   (u64)(carry_limit - 1))` (1..4 proportional; limit 8 → 1,1,1,2,2,3,3,4).
5. Always in `[0,4]`, monotonic non-decreasing in `carried_count`, pure
   integer math, deterministic host/Wii.

All other `visual_motion` functions (`visual_hash*`, flicker, orbit, approach,
compass, fade, sin/cos tables) remain unchanged.

Tests: exact table in data-model §7, edges, monotonicity across limits 1..16,
determinism. Deliberate M8 test update: old default-limit expectation of 4
sticks for 3 carried becomes 3; `(4,8)->2` and `(8,8)->4` remain.

---

## 8. `visual_theme.h/.c` — Palette Extension

Append four roles after `VISUAL_ROLE_SMOKE` (31) before `VISUAL_ROLE_COUNT`:

```c
VISUAL_ROLE_FOREST_RIDGE,   /* 32: 0x0E1A20FF */
VISUAL_ROLE_UNDERSTORY,     /* 33: 0x1C3A2AFF */
VISUAL_ROLE_PICKUP_CUE,     /* 34: 0xE9D3A1FF */
VISUAL_ROLE_UI_PANEL_EDGE,  /* 35: 0x8C4A28FF */
VISUAL_ROLE_COUNT           /* 36 */
```

- Existing 32 roles (0..31) keep exact RGBA bytes; `VISUAL_ROLE_COUNT == 36`;
  `sizeof(VisualPalette) == 144` bytes; static const `.rodata`.
- `visual_color`, `visual_mix_rgba`, `visual_scale_rgba` unchanged semantics;
  out-of-range roles return `NIGHT_VOID`.
- Tests: full 36-role exact table, existing M7/M8 values unchanged, invalid
  role behavior and mix/scale unchanged.

---

## 9. `decor_layout.h/.c` — Layered Forest Extension

Header constants, kinds and phases are pinned in data-model §9. Summary of
normative changes:

- `MAX_DECOR 192`, `DECOR_TARGET_COUNT 180`, `DECOR_KIND_COUNT 9`;
  `DECOR_FERN = 7`, `DECOR_RIDGE = 8`; `DecorInstance` remains 20 bytes and
  its field layout is unchanged.
- Keep existing outer 48-pine ring phase (`0.68..0.94 * half`).
- Add mid pine wall: 36 `DECOR_PINE` at `0.42..0.68 * half` using 40 angular
  sectors with 4 cardinal sectors skipped (indices 0,10,20,30) so cardinal
  lane windows stay open; hash-jittered angle/radius/yaw/scale/variant within
  sector; retries up to `DECOR_MAX_ATTEMPTS` against non-ridge bounds/fire
  keep-out/active-prop clearance/min spacing.
- Add ridge phase: 24 `DECOR_RIDGE` at `0.98..1.35 * half` around full circle
  with deterministic hash jitter/scale/variant, pair spacing `>= 3.0`; ridge
  instances are the only kind allowed outside playable bounds and are exempt
  from keep-out/prop-clearance/1.6-spacing rules. They never touch gameplay.
- Add mixed scatter phase up to remaining target slots (72 at full target),
  including `DECOR_FERN`; keep bands/kind restrictions and lantern cap 4;
  inner band remains grass/ferns/mushrooms/low rocks only.
- All non-ridge invariants unchanged: bounds `half - 1`, inner clear `6.0`,
  prop clearance `2.5`, min spacing `1.6`, attempts `24`.
- Same inputs (seed, half, props pointer/count, cap) → byte-identical output;
  zero-fill `out[0..cap)` first; no writes outside `out[0..cap)`; unused
  entries `active=0`; null props treated as count 0; prop_count clamped.
- No heap, no globals, no wall clock, no `CoreRng`, never writes EGM.

Tests: pins, menu complete outer ring, phase radius bands/counts, cardinal
lane gaps (no mid pines in skipped sectors), ridge annulus/outside bounds/
spacing/only-kind-beyond-bounds, fern allowed inner, existing inner-band and
lantern-cap rules, determinism, different-seed variation, capacity edges.

---

## 10. `audio_events.h` — Theft Cue

Append `AUDIO_CUE_THEFT` after `AUDIO_CUE_FIRE_OUT` before
`AUDIO_CUE_COUNT`; existing values remain stable:

```c
typedef enum AudioCue {
    AUDIO_CUE_ENEMY_HISS = 0,
    AUDIO_CUE_PICKUP,       /* 1 */
    AUDIO_CUE_STOKE,        /* 2 */
    AUDIO_CUE_FIRE_OUT,     /* 3 */
    AUDIO_CUE_THEFT,        /* 4 (M9 appended) */
    AUDIO_CUE_COUNT         /* 5 */
} AudioCue;
```

- `audio_emit_event`, `audio_update`, `audio_events_after`,
  `audio_proximity_tier` signatures/behavior unchanged; event ring struct
  unchanged.
- Theft cue is emitted only by `theft_step` on a successful theft with
  `intensity = 1.0f`, distinct from repeated `AUDIO_CUE_ENEMY_HISS` proximity
  cues.
- Same-tick ordering per §4.3/§5.
- Tests: enum values/count, emission exactly on successful theft, intensity,
  ordering vs pickup/stoke/fire-out, no emission on rejected/zero-carried/
  cooldown/no-catch/contact-latch ticks.

Platform audio mapping/provenance is pinned in
[platform-interface.md](./platform-interface.md) §7 and
[visual-assets.md](./visual-assets.md) §4.

---

## 11. Purity, Boundary and Host-Test Contract

- `src/core/*` stays free of hardware headers (`ogc`, `gccore.h`,
  `wiiuse/`, `grrlib`). New `theft.c/.h` and extended modules are pure C11.
- No heap calls anywhere core/platform; `make check-boundary` remains
  `PASS (3/3 guards)` with no exception.
- No wall-clock/`time`/`clock`/`rand` calls in core; deterministic seeded
  `CoreRng` usage only unchanged enemy/prop spawn; M9 adds no new RNG use.
- Core functions are deterministic for identical inputs; integer/float math
  unchanged in ordering (`-ffp-contract=off` host parity); theft/prompt/
  bundle/decor logic uses integer arithmetic/loops only.
- New suite `tests/test_m9_polish.c` (`nf_suite_m9_polish_run()`) is
  registered **last** in `tests/test_main.c`. Existing suites update only the
  deliberate pins listed in data-model §11; all other tests remain unchanged.

### Host test update/coverage checklist

| Area | Required host assertions |
|------|--------------------------|
| Layout pins | `BalanceConfig 220`, `GoldfishContext 6016`, `FeedbackState 24`, `EnemyTickResult 16`, `ElephantState 1268`, `VisualPalette 144`, `DecorInstance 20`; `VISUAL_ROLE_COUNT 36`, `AUDIO_CUE_COUNT 5`, `MAX_DECOR 192`, `DECOR_TARGET_COUNT 180`, `DECOR_KIND_COUNT 9` |
| Balance | Defaults/presets exact, unchanged tunable spot checks, 60-tick idle fuel, mode pacing ordering, Chill zero enemies, theft/flash tunables |
| Enemy/theft | Catch reach/boundary/fuel independence/lowest destroyed-slot exclusion/sentinel; theft rule table rows, LIFO, cooldown 120 boundary, overlap, freeze/reset, audio event/order |
| Wood | `wood_interact_target` all branches/ties/cap/null/purity; pickup/stoke flash hooks incl. clamped stoke |
| Visual | 36-role palette table, decor phases/invariants/determinism, bundle mapping table |
| Regression | Existing M1–M8 suites green after deliberate pins only |
