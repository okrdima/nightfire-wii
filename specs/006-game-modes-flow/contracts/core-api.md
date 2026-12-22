# Core API Contract: M6 — Game Modes & Flow

All new/changed core modules are pure C11, host-testable with native `clang`,
and free of hardware headers, heap allocation, globals, and nondeterminism
(`make check-boundary` must stay 3/3). `GoldfishContext` is never persisted.

## `src/core/game_mode.h` (NEW)

```c
#include "balance_config.h"
#include "core_types.h"

typedef enum GameMode {
    GAME_MODE_SURVIVAL = 0,
    GAME_MODE_CHILL    = 1,
    GAME_MODE_HARDCORE = 2,
    GAME_MODE_COUNT    = 3
} GameMode;

typedef struct GameModeInfo {
    const char *name;
    const char *description;
} GameModeInfo;

/* Never NULL. Invalid enum values fall back to Survival metadata. */
const GameModeInfo *game_mode_info(GameMode mode);

/* Pure preset table. Survival returns balance_config_default() unchanged.
 * Chill: base_drain 0.5, difficulty 0.025, enemy_count 0.
 * Hardcore: base_drain 1.5, difficulty 0.075, enemy_count 8,
 *           approach min 0.25, approach max 2.5. Invalid -> Survival. */
BalanceConfig balance_config_for_mode(GameMode mode);
```

## `src/core/game_flow.h` (NEW)

```c
#include "core_types.h"
#include "game_mode.h"
#include "sim.h" /* also provides opaque ElephantState/GoldfishContext typedefs */

typedef enum GameScreen {
    GAME_SCREEN_PLAYING     = 0, /* zero-init default for direct-core tests */
    GAME_SCREEN_MODE_SELECT = 1,
    GAME_SCREEN_PAUSED      = 2,
    GAME_SCREEN_GAME_OVER   = 3
} GameScreen;

#define GAME_PAUSE_ITEM_COUNT    4u
#define GAME_GAMEOVER_ITEM_COUNT 2u

typedef struct GameFlowState {
    u32 screen;
    u32 mode_index;
    u32 pause_index;
    u32 gameover_index;
    u8  new_record;
    u8  exit_requested;
    u8  pad[2];
} GameFlowState;

/* Reset flow to MODE_SELECT, indices 0, flags 0. Does not reset EGM state. */
void game_flow_init(GoldfishContext *gc);

/* Start/restart a session in `mode` (invalid falls back to Survival):
 * preserves es->world_seed and es->best_times[], re-initializes the rest of
 * ElephantState, installs the resolved mode balance preset, resets time/fuel,
 * re-runs prop scatter + enemy spawn, re-inits gc, and sets screen = PLAYING
 * with mode_index = (u32)resolved_mode (other flow fields reset). */
void game_flow_start_session(ElephantState *es, GoldfishContext *gc,
                             GameMode mode);

/* Enter GAME_OVER: sets screen/index, gc->session_over = 1, commits
 * es->session_time_sec into es->best_times[es->mode] via strict
 * save_commit_best(es, es->mode, ...), and stores the result in
 * gc->flow.new_record. No-op unless screen == GAME_SCREEN_PLAYING. */
void game_flow_enter_game_over(ElephantState *es, GoldfishContext *gc);

/* Handle one tick of flow/menu input.
 * Returns true when the tick was consumed by flow handling and simulation
 * must NOT run (screen != PLAYING, pause pressed, menu confirm/restart/etc.,
 * including transitions into PLAYING). Returns false only when screen ==
 * PLAYING and no pause was requested. */
bool game_flow_handle_input(ElephantState *es, GoldfishContext *gc,
                            const SimInput *input);

/* Menu metadata for the renderer (never NULL; out-of-range clamps). */
const char *game_flow_pause_item_label(u32 index);
const char *game_flow_gameover_item_label(u32 index);
```

Menu behavior:

- Mode select: UP/DOWN wraps `mode_index` across `GAME_MODE_COUNT`; INTERACT
  (A) starts the selected mode.
- Pause: UP/DOWN wraps `pause_index` across `GAME_PAUSE_ITEM_COUNT`; A selects
  `Resume`, `Restart`, `Change Mode`, `Exit`; PAUSE toggles back to Playing
  (a PAUSE edge is handled before A while paused).
- Game over: UP/DOWN wraps `gameover_index` across `GAME_GAMEOVER_ITEM_COUNT`;
  A selects `Retry` or `Change Mode`.
- `Change Mode` enters `MODE_SELECT` with `mode_index = (u32)es->mode` so the
  active mode stays highlighted.
- `Exit` sets `flow.exit_requested = 1`; `main.c` breaks the frame loop.
- Restart/Retry call `game_flow_start_session(es, gc, es->mode)`.

## `src/core/controls.h` (NEW)

```c
#include "balance_config.h"
#include "core_types.h"
#include "sim.h" /* opaque ElephantState/GoldfishContext typedefs */

typedef struct ControlsState {
    u32 dash_cooldown_ticks;
    u32 swing_cooldown_ticks;
} ControlsState;

typedef struct ControlsTickResult {
    u8 dash_triggered;
    u8 swing_triggered;
    u8 pad[2];
} ControlsTickResult;

/* Called only while screen == PLAYING, after player movement/aim and after
 * the current SimInput has been pushed to input_history. Decrements both
 * cooldowns (saturating at 0), applies dash/repel on B/Z when ready, and
 * detects a swing rising edge from the newest two input_history samples.
 * All tunables come from es->balance. Deterministic, no allocation. */
ControlsTickResult controls_tick(ElephantState *es, GoldfishContext *gc,
                                 const SimInput *input);
```

Dash/repel rules are pinned in `research.md` D6: direction from normalized
move input when `mag > analog_deadzone`, else `(sinf(yaw), cosf(yaw))`;
player moves `dash_distance` and is clamped to `±world_half_size`; every alive
enemy within `dash_repel_radius` (inclusive) is pushed radially away by
`dash_repel_push` and clamped; outside/dead enemies are untouched; cooldown
is set to `dash_cooldown_ticks`; inputs during cooldown are ignored and never
queued.

Swing rule (research D7): `mag = hypotf(accel_x, accel_y, accel_z)`; trigger
iff newest `mag >= swing_accel_threshold_g` and previous sample `mag <`
threshold, with `swing_cooldown_ticks == 0`; on trigger set cooldown to
`swing_debounce_ticks`; sustained high values do not retrigger.

## `src/core/sim.h` Changes

```c
typedef struct SimInput {
    f32  move_x, move_z;
    bool aim_valid;
    f32  aim_screen_x, aim_screen_y;
    u32  buttons_held, buttons_down;
    f32  accel_x, accel_y, accel_z;
} SimInput;

#define SIM_BUTTON_INTERACT 0x0008u
#define SIM_BUTTON_DASH     (0x0004u | 0x00010000u)
#define SIM_BUTTON_PAUSE    (0x1000u | 0x0080u)
#define SIM_BUTTON_UP       0x0800u
#define SIM_BUTTON_DOWN     0x0400u
#define SIM_BUTTON_LEFT     0x0100u
#define SIM_BUTTON_RIGHT    0x0200u
```

`sim_tick()` contract:

1. Calls `game_flow_handle_input()`; if true, returns immediately (freeze).
2. Runs the fixed simulation order documented in `data-model.md` §9,
   including `controls_tick()` and the single interact call when
   `(buttons_down & SIM_BUTTON_INTERACT) != 0 || controls.swing_triggered`.
3. After telemetry, if `campfire_fuel <= balance.fuel_min`, calls
   `game_flow_enter_game_over()`.

## `src/core/elephant_state.h` Changes

```c
#include "game_mode.h"

typedef struct ElephantState {
    u32 world_seed;
    GameMode mode;
    f32 best_times[GAME_MODE_COUNT];
    f32 session_time_sec;
    f32 campfire_fuel;
    StaticProp static_props[MAX_PROPS];
    BalanceConfig balance;
    Enemy enemies[MAX_ENEMIES];
    u32 enemy_count;
} ElephantState;

/* Pure read helpers: return 0.0f for NULL/invalid mode. */
f32 elephant_best_time(const ElephantState *es);
f32 elephant_best_time_for_mode(const ElephantState *es, GameMode mode);
```

`elephant_state_init()` sets `mode = GAME_MODE_SURVIVAL`, zeros
`best_times[]`, installs the Survival preset, and spawns enemies. Session
restarts use `game_flow_start_session()` instead of plain
`elephant_state_init()` so `world_seed` and `best_times[]` survive; it
re-initializes the remaining fields and re-runs prop scatter/enemy spawn for
the selected mode.

## `src/core/goldfish_ctx.h` Changes

`goldfish_ctx.h` includes `game_flow.h` and `controls.h` and appends
`GameFlowState flow;` and `ControlsState controls;` to `GoldfishContext`;
`input_history[32]` grows with the new 40-byte `SimInput`, making
`sizeof(GoldfishContext) == 5992` bytes (see `data-model.md` §5).
`goldfish_ctx_init()` zeroes the whole context; because
`GAME_SCREEN_PLAYING == 0`, the screen defaults to `PLAYING` (backward-
compatible default for direct core tests and the existing zeroed-context
equality check). `game_flow_init()` sets `MODE_SELECT` explicitly at boot;
`game_flow_start_session()` calls `goldfish_ctx_init()` then sets `screen =
PLAYING` and `mode_index = (u32)resolved_mode`.

## `src/core/save_codec.h` Changes

```c
#include "game_mode.h"

#define SAVE_BIN_SIZE_V1    16u
#define SAVE_BIN_SIZE       24u
#define SAVE_MAGIC_LEN      4u
#define SAVE_MAGIC_V1       "NFW1"
#define SAVE_MAGIC_BYTES    "NFW2"
#define SAVE_FORMAT_VERSION_V1 1u
#define SAVE_FORMAT_VERSION 2u
#define SAVE_VERSION_OFFSET 4u
#define SAVE_RECORDS_OFFSET 8u
#define SAVE_BEST_OFFSET    SAVE_RECORDS_OFFSET /* legacy v1 alias */
#define SAVE_CRC_OFFSET_V1  12u
#define SAVE_CRC_OFFSET     20u

typedef enum SaveFormat {
    SAVE_FORMAT_V1 = 1,
    SAVE_FORMAT_V2 = 2
} SaveFormat;

u32 save_crc32(const u8 *data, size_t len);

/* Legacy v1 helpers (16-byte "NFW1" record). save_decode_best_time keeps
 * M5's size-first validation (exact 16 -> magic -> version -> CRC -> value). */
SaveStatus save_encode_best_time(f32 best_time_sec,
                                 u8 out_buf[SAVE_BIN_SIZE_V1]);
SaveStatus save_decode_best_time(const u8 *buf, size_t len,
                                 f32 *out_best_time_sec);

/* Current v2 multi-mode helpers (24-byte "NFW2" record). */
SaveStatus save_encode_records(const f32 best_times[GAME_MODE_COUNT],
                               u8 out_buf[SAVE_BIN_SIZE]);
/* Auto-detects v1/v2; out_format may be NULL. Validation order: null args ->
 * >= 8 header bytes -> magic -> version matches magic -> exact size -> CRC ->
 * finite/non-negative values. v1 maps to {value, 0, 0}. On error leaves
 * outputs and *out_format untouched. */
SaveStatus save_decode_records(const u8 *buf, size_t len,
                               f32 out_best_times[GAME_MODE_COUNT],
                               SaveFormat *out_format);

/* v2 encode from es->best_times[0..2]. */
SaveStatus save_encode_from_elephant(const ElephantState *es,
                                     u8 out_buf[SAVE_BIN_SIZE]);
/* Auto-detect v1/v2 and assign es->best_times[] only on SAVE_OK. */
SaveStatus save_decode_into_elephant(ElephantState *es, const u8 *buf,
                                     size_t len);

/* Strict per-mode improvement: mode must be < GAME_MODE_COUNT; candidate
 * finite and >= 0; updates only best_times[mode] iff candidate > current. */
bool save_commit_best(ElephantState *es, GameMode mode, f32 candidate_sec);

const char *save_status_str(SaveStatus status);
```

Validation order and error codes are pinned in `data-model.md` §6. Any decode
error leaves `ElephantState` unchanged (RAM-only fallback).

## `src/core/hud_format.h` Changes

```c
/* "MM:SS" for seconds > 0, "--:--" for <= 0; bounded NUL-terminated. */
void hud_format_record(f32 seconds, char *out, u32 cap);

/* "Best: MM:SS" / "Best: --:--"; bounded NUL-terminated. */
void hud_format_best(f32 best_time_sec, char *out, u32 cap);
```

`hud_snapshot_build()` / `hud_snapshot_build_gc()` set `best_text` from
`es->best_times[es->mode]` via `hud_format_best()` (using
`elephant_best_time(es)` so invalid modes show the placeholder). Other fields
unchanged. Mode-select overlays format each mode's record with
`hud_format_best()` so the platform never prepends labels.

## `src/core/audio.h` / `audio.c` Changes

`audio_update()` treats `es->balance.enemy_count == 0` as no enemy threat
(Chill): sets `gc->audio.enemy_pressure = 0.0f`,
`gc->audio.proximity_tier = 0u`, and emits no enemy hiss cues. Keying on the
balance preset leaves M4 tests that manually set `es->enemy_count = 0` with
the Survival balance unchanged. Fire/ambience intensities, pickup/stoke
events, and the one-shot `AUDIO_CUE_FIRE_OUT` at `fuel <= fuel_min` remain
unchanged.

## `src/core/goldfish_ctx.c` / `sim.c` / `game_mode.c` / `game_flow.c` / `controls.c`

New core translation units are automatically picked up by `make test`
(`wildcard src/core/*.c`) and by the Wii build (`wildcard` in `SOURCES`); no
`Makefile` source-list edit is needed. `tests/test_main.c` must declare and
call `nf_suite_m6_game_modes_flow_run()`.
