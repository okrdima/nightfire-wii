# Data Model: M6 — Game Modes & Flow

**Feature**: `specs/006-game-modes-flow`
**Date**: 2026-12-22
**Status**: Planned

## 1. Game Modes

```c
typedef enum GameMode {
    GAME_MODE_SURVIVAL = 0,
    GAME_MODE_CHILL    = 1,
    GAME_MODE_HARDCORE = 2,
    GAME_MODE_COUNT    = 3
} GameMode;
```

| Mode | `base_drain_per_sec` | `difficulty_factor` | `enemy_count` | `enemy_approach_rate_min` | `enemy_approach_rate_max` |
|------|----------------------|---------------------|---------------|---------------------------|---------------------------|
| Survival | `1.0f` | `0.05f` | `3u` | `0.15f` | `2.0f` |
| Chill | `0.5f` | `0.025f` | `0u` | `0.15f` | `2.0f` |
| Hardcore | `1.5f` | `0.075f` | `8u` | `0.25f` | `2.5f` |

All other `BalanceConfig` fields stay at `balance_config_default()` values for
every mode. Survival equals `balance_config_default()`; all pre-M6 fields keep
their M5 values and the new M6 control tunables use their defaults.

Mode metadata (`const GameModeInfo *game_mode_info(GameMode)`; never NULL,
invalid modes fall back to Survival):

| Mode | Name | Description |
|------|------|-------------|
| Survival | `SURVIVAL` | `Classic arcade survival. Keep the fire alive.` |
| Chill | `CHILL` | `Relaxed gathering. No shadows, slower burn.` |
| Hardcore | `HARDCORE` | `Faster burn and relentless shadows.` |

## 2. BalanceConfig Additions (M6)

Appended after the M4 audio block in `src/core/balance_config.h`:

| Field | Type | Default | Purpose |
|-------|------|---------|---------|
| `dash_distance` | `f32` | `2.0f` | Player displacement per dash (world units) |
| `dash_repel_radius` | `f32` | `6.0f` | Inclusive radius around player for enemy repel |
| `dash_repel_push` | `f32` | `3.0f` | Radial push distance for affected enemies |
| `dash_cooldown_ticks` | `u32` | `120u` | Dash cooldown in 60 Hz ticks (2.0 s) |
| `swing_accel_threshold_g` | `f32` | `1.6f` | Acceleration magnitude threshold (g) |
| `swing_debounce_ticks` | `u32` | `18u` | One-trigger debounce (0.3 s) |

`sizeof(BalanceConfig)` grows from `188` to `212` bytes (24 bytes added).

## 3. ElephantState Changes

```c
typedef struct ElephantState {
    u32 world_seed;
    GameMode mode;                         /* active/selected mode (not saved) */
    f32 best_times[GAME_MODE_COUNT];       /* per-mode records; persisted     */
    f32 session_time_sec;
    f32 campfire_fuel;
    StaticProp static_props[MAX_PROPS];
    BalanceConfig balance;
    Enemy enemies[MAX_ENEMIES];
    u32 enemy_count;
} ElephantState;
```

- `best_time_sec` is removed; use `es->best_times[es->mode]` or the pure
  helpers `elephant_best_time(es)` / `elephant_best_time_for_mode(es, mode)`.
- `sizeof(ElephantState)` grows from `1232` to `1268` bytes: `best_time_sec`
  4 bytes replaced by `mode` 4 + `best_times[3]` 12 = +12, plus the embedded
  `BalanceConfig` grows by 24 bytes (188 → 212).
- `elephant_state_init(es, seed)` zeroes the whole struct, sets `mode =
  GAME_MODE_SURVIVAL`, `best_times = {0,0,0}`, installs
  `balance_config_for_mode(GAME_MODE_SURVIVAL)`, sets fuel/time, and spawns
  enemies as before.
- `game_flow_start_session(es, gc, mode)` resolves invalid modes to Survival,
  preserves `world_seed` and `best_times[]`, re-initializes the rest of
  `ElephantState` for the seed, installs the resolved mode's balance preset,
  resets session time/fuel, re-runs prop scatter and enemy spawn, re-inits
  `GoldfishContext`, and sets `flow.screen = GAME_SCREEN_PLAYING`,
  `flow.mode_index = (u32)resolved_mode` (all other flow fields reset).

## 4. SimInput Changes

```c
typedef struct SimInput {
    f32  move_x, move_z;
    bool aim_valid;
    f32  aim_screen_x, aim_screen_y;
    u32  buttons_held, buttons_down;
    f32  accel_x, accel_y, accel_z;        /* Wiimote gforce, g units */
} SimInput;
```

`sizeof(SimInput)` grows from `28` to `40` bytes. Core button masks:

| Constant | Value | WPAD source |
|----------|-------|-------------|
| `SIM_BUTTON_INTERACT` | `0x0008u` | `A` |
| `SIM_BUTTON_DASH` | `0x0004u \| 0x00010000u` | `B` or Nunchuk `Z` |
| `SIM_BUTTON_PAUSE` | `0x1000u \| 0x0080u` | `+` or `Home` |
| `SIM_BUTTON_UP` | `0x0800u` | D-pad Up |
| `SIM_BUTTON_DOWN` | `0x0400u` | D-pad Down |
| `SIM_BUTTON_LEFT` | `0x0100u` | D-pad Left (reserved) |
| `SIM_BUTTON_RIGHT` | `0x0200u` | D-pad Right (reserved) |

## 5. GoldfishContext Additions (Transient, Never Persisted)

### GameFlowState (20 bytes)

```c
typedef enum GameScreen {
    GAME_SCREEN_PLAYING     = 0,  /* zero-init default for direct-core tests */
    GAME_SCREEN_MODE_SELECT = 1,
    GAME_SCREEN_PAUSED      = 2,
    GAME_SCREEN_GAME_OVER   = 3
} GameScreen;

#define GAME_PAUSE_ITEM_COUNT    4u
#define GAME_GAMEOVER_ITEM_COUNT 2u

typedef struct GameFlowState {
    u32 screen;          /* GameScreen value                          */
    u32 mode_index;      /* mode-select highlight 0..GAME_MODE_COUNT-1 */
    u32 pause_index;     /* 0..GAME_PAUSE_ITEM_COUNT-1                */
    u32 gameover_index;  /* 0..GAME_GAMEOVER_ITEM_COUNT-1             */
    u8  new_record;      /* 1 if the finished session set a new best  */
    u8  exit_requested;  /* 1 when Exit chosen from pause menu        */
    u8  pad[2];          /* explicit padding; zero from init          */
} GameFlowState;
```

### ControlsState (8 bytes)

```c
typedef struct ControlsState {
    u32 dash_cooldown_ticks;   /* remaining ticks; 0 = ready */
    u32 swing_cooldown_ticks;  /* remaining ticks; 0 = ready */
} ControlsState;
```

`GoldfishContext` appends `GameFlowState flow;` and `ControlsState controls;`
after `audio_event_seq`, and its existing `input_history[32]` entries grow to
the 40-byte `SimInput`. `sizeof(GoldfishContext)` grows from `5576` to `5992`
bytes: +384 (32 × 12 accel bytes in `input_history`) + 20 (`flow`) + 8
(`controls`) + 4 tail padding to the struct's 8-byte alignment. Header
structure: `game_flow.h` and `controls.h` define the two structs and include
`sim.h` for the opaque `ElephantState`/`GoldfishContext` typedefs;
`goldfish_ctx.h` includes both, so there is no include cycle.

`goldfish_ctx_init()` zeroes the whole context; because
`GAME_SCREEN_PLAYING == 0`, the screen defaults to `PLAYING` for M1–M5
direct-core compatibility (and the existing zeroed-context equality test still
passes). `game_flow_init()` sets `flow.screen = GAME_SCREEN_MODE_SELECT` and
resets all flow fields; `main.c` calls it at boot.
`game_flow_start_session()` calls `goldfish_ctx_init()` and then sets
`flow.screen = GAME_SCREEN_PLAYING`, `flow.mode_index = (u32)resolved_mode`
for the new session.

## 6. Save Wire Formats

### v2 (current writer, 24 bytes, little-endian)

Path: `sd:/apps/nightfire_wii/save.bin`

| Offset | Size | Field | Encoding | Constraints |
|--------|------|-------|----------|-------------|
| `0` | 4 | `magic` | ASCII `"NFW2"` | Exact bytes `0x4E 0x46 0x57 0x32` |
| `4` | 4 | `version` | `u32` LE | `SAVE_FORMAT_VERSION == 2u` |
| `8` | 4 | `best_times[Survival]` | IEEE-754 `f32` LE | Finite, `>= 0.0f`; `-0.0f` → `+0.0f` |
| `12` | 4 | `best_times[Chill]` | IEEE-754 `f32` LE | Same |
| `16` | 4 | `best_times[Hardcore]` | IEEE-754 `f32` LE | Same |
| `20` | 4 | `crc32` | `u32` LE | IEEE 802.3 CRC-32 over bytes `0..19` |

### v1 (legacy reader, 16 bytes, little-endian)

| Offset | Size | Field | Encoding |
|--------|------|-------|----------|
| `0` | 4 | `magic` | ASCII `"NFW1"` |
| `4` | 4 | `version` | `u32` LE == `1u` |
| `8` | 4 | `best_time_sec` | IEEE-754 `f32` LE (finite, `>= 0.0f`) |
| `12` | 4 | `crc32` | `u32` LE, CRC-32 over bytes `0..11` |

### Decode Rules

`save_decode_records()` auto-detects v1/v2; the legacy v1-only
`save_decode_best_time()` keeps M5's size-first validation (exact 16 bytes,
then magic, version, CRC, value).

1. Null arguments → `SAVE_ERR_NULL_ARG`.
2. Buffer must contain the 8-byte header (magic + version) → else
   `SAVE_ERR_BAD_SIZE`.
3. Magic must be `"NFW1"` or `"NFW2"` → else `SAVE_ERR_BAD_MAGIC`.
4. Version must match magic (`1` for `NFW1`, `2` for `NFW2`) → else
   `SAVE_ERR_BAD_VERSION`.
5. Size must be exact (`16` for v1, `24` for v2) → else `SAVE_ERR_BAD_SIZE`.
6. CRC-32 over header + records (12 bytes for v1, 20 bytes for v2) must
   match → else `SAVE_ERR_BAD_CRC`.
7. Every record must be finite and `>= 0.0f` → else `SAVE_ERR_BAD_VALUE`;
   canonicalize `-0.0f` to `+0.0f`.

On any error, output arrays, the optional `SaveFormat *out_format`, and
`ElephantState.best_times[]` are untouched. On v1 success,
`best_times = {value, 0.0f, 0.0f}`. On v2 success, `best_times` is the decoded
three-element array. The writer always emits v2.

## 7. EGM Classification

| Field / Entity | Classification | Persisted? | Notes |
|----------------|----------------|------------|-------|
| `ElephantState.mode` | Elephant | No | Selected mode; boot resets to Survival + mode select |
| `ElephantState.best_times[3]` | Elephant | **Yes** | Only persisted gameplay fields (save v2) |
| `ElephantState.balance` | Elephant | No | Mode preset copy installed at session start |
| `ElephantState.world_seed`, time/fuel/props/enemies | Elephant | No | Session-scoped world state |
| `GoldfishContext.flow` | Goldfish | **Never** | Screen, menu indices, `new_record`, `exit_requested` |
| `GoldfishContext.controls` | Goldfish | **Never** | Dash/swing cooldowns |
| `GoldfishContext.input_history` (incl. accel) | Goldfish | **Never** | Per-tick ring buffer |
| `GoldfishContext` player/carried/sparks/audio/telemetry | Goldfish | **Never** | Transient session context |

## 8. Flow State Transitions

```text
                 confirm (A)
MODE_SELECT ─────────────────────► PLAYING
     ▲                                 │  ▲
     │ Change Mode                     │  │ Resume / pause toggle
     │                                 ▼  │
     ├──────────────────────────── PAUSED
     │                                 │
     │ Change Mode                     ├── Restart ──► PLAYING (fresh same mode)
     │                                 └── Exit ─────► exit_requested = 1
     │
GAME_OVER ◄──── fuel <= fuel_min ─── PLAYING
     │
     ├── Retry ──────► PLAYING (fresh same mode)
     └── Change Mode ► MODE_SELECT
```

- `MODE_SELECT`: UP/DOWN moves `mode_index` with wrap-around; A confirms and
  calls `game_flow_start_session(es, gc, mode_index)` (consumed tick; no
  simulation advances).
- `PLAYING`: `+`/`Home` edge transitions to `PAUSED` (`pause_index = 0`) and
  returns before simulation. Otherwise the fixed tick runs. At the end of the
  tick, `fuel <= fuel_min` transitions to `GAME_OVER`, sets `session_over = 1`,
  commits `best_times[mode]` strictly, and sets `new_record`.
- `PAUSED`: UP/DOWN moves `pause_index` with wrap-around; A executes:
  `Resume` → `PLAYING` (consumed tick); `Restart` → fresh session same mode;
  `Change Mode` → `MODE_SELECT` with `mode_index = (u32)es->mode` so the
  current mode stays highlighted; `Exit` → `exit_requested = 1`.
  `+`/`Home` edge also resumes (handled before A while paused). No simulation
  advances.
- `GAME_OVER`: UP/DOWN moves `gameover_index` with wrap-around; A executes
  `Retry` → fresh session same mode; `Change Mode` → `MODE_SELECT` with
  `mode_index = (u32)es->mode`. No simulation advances.
- `game_flow_handle_input()` returns true whenever the tick was consumed by
  flow handling (any non-`PLAYING` screen, pause edge, menu confirm, restart,
  retry, change mode, or exit) and false only when the screen remains
  `PLAYING` and no pause was requested. Transitions into `PLAYING` therefore
  start simulating on the following tick.
- `main.c` writes the save once per `GAME_OVER` entry when
  `!over_committed`; leaving `GAME_OVER` resets the latch.

## 9. Fixed Tick Order (M6)

`sim_tick()` order (extends M4 research D11):

1. `game_flow_handle_input()` — if it consumed the tick or screen !=
   `PLAYING`, return immediately (freeze).
2. `elephant_state_tick()`.
3. Derived campfire light.
4. Push `SimInput` into `input_history`.
5. Player movement/aim (unchanged).
6. `controls_tick()` — decrement dash/swing cooldowns, apply dash/repel on
   `B`/`Z`, detect swing rising edge from history.
7. Spark update.
8. Context-sensitive interact if `A` down or `swing_triggered` (single call).
9. Derived campfire light refresh.
10. Flashlight cone + enemy update (unchanged, skipped when `session_over`).
11. Audio update (enemy hiss suppressed when `balance.enemy_count == 0`,
    i.e. Chill; fire/ambience/fire-out unchanged).
12. Visible set + telemetry.
13. If `campfire_fuel <= fuel_min`, `game_flow_enter_game_over()`.

## 10. HUD and Menu Text

| Surface | Text / Source |
|---------|---------------|
| Playing HUD best | `Best: MM:SS` or `Best: --:--` from `best_times[es->mode]` |
| Mode select | Mode names/descriptions from `game_mode_info`; per-mode record via `hud_format_best(es->best_times[m], ...)` |
| Pause menu | `"Resume"`, `"Restart"`, `"Change Mode"`, `"Exit"` from core labels |
| Game over | Final time (`HudSnapshot.timer_text`), mode name, mode best, `"NEW RECORD!"` when `flow.new_record`, `"Retry"` / `"Change Mode"` |

`hud_format_record(seconds, out, cap)` returns `"--:--"` for `seconds <= 0`
and `"MM:SS"` otherwise (using the existing 99:59 clamp). `hud_format_best`
returns `"Best: MM:SS"` / `"Best: --:--"`.
