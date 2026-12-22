# Platform Interface Contract: M6 — Game Modes & Flow

All hardware I/O remains under `src/platform/`; core receives only plain
`SimInput` and EGM state pointers. No heap allocation in platform frame code
(`make check-boundary` guard 2).

## `src/platform/platform_input.c` Changes

- Continue polling WPAD once per frame and copying raw held/down button masks
  into `SimInput.buttons_held` / `buttons_down`.
- Fill `SimInput.accel_x/y/z` from `pad->gforce.x/y/z` when `pad != NULL`;
  zero all three when no controller data. `WPAD_SetDataFormat(WPAD_CHAN_ALL,
  WPAD_FMT_BTNS_ACC_IR)` is already set in `main.c` and supplies accel + IR.
- Nunchuk stick normalization and missing-Nunchuk zero fallback are unchanged.
- Button mapping is raw WPAD bits; core owns the masks:
  - `A` (`0x0008`) → interact/confirm
  - `B` (`0x0004`) or Nunchuk `Z` (`0x00010000`) → dash/repel
  - `+` (`0x1000`) or `Home` (`0x0080`) → pause/resume toggle
  - D-pad Up (`0x0800`) / Down (`0x0400`) → menu navigation
- `main.c` must zero `buttons_down` on catch-up ticks after the first tick of
  a frame so one press cannot skip multiple menu items or trigger duplicate
  actions. `buttons_held` and accel may repeat.

## `src/platform/platform_save.c` / `.h` Changes

Path constants unchanged:
`PLATFORM_SAVE_PATH "sd:/apps/nightfire_wii/save.bin"`.

### `platform_save_init()` / `platform_save_is_ready()`
Unchanged (`fatInitDefault()` once, silent failure).

### `platform_save_load(ElephantState *es)`
- Buffer size becomes `SAVE_BIN_SIZE + 1u` (`25` bytes) to detect oversized
  files without seeking or allocation.
- Reads up to 25 bytes and calls `save_decode_into_elephant(es, buf, nread)`.
- Accepts 16-byte v1 (loaded as Survival, other modes `0.0f`) and 24-byte v2;
  any other size/magic/version/CRC/value error leaves `es->best_times[]`
  unchanged and returns the core status. Missing file/SD returns
  `SAVE_ERR_IO` / `SAVE_ERR_NO_SD` silently.

### `SaveStatus platform_save_write(const ElephantState *es)` (NEW)
- If `es == NULL`, returns `SAVE_ERR_NULL_ARG`.
- Encodes v2 via `save_encode_from_elephant(es, buf)`; returns error on
  failure.
- If SD not ready, returns `SAVE_ERR_NO_SD` (RAM record remains updated).
- Ensures `sd:/apps` and `sd:/apps/nightfire_wii` exist (`mkdir(..., 0755)`,
  ignore `EEXIST`).
- Opens `PLATFORM_SAVE_PATH` `"wb"`, writes exactly `SAVE_BIN_SIZE` (24)
  bytes, flushes, closes; returns `SAVE_ERR_IO` on any failure, `SAVE_OK` on
  success.

### `SaveStatus platform_save_save_if_best(ElephantState *es, f32 candidate_sec)` (kept)
- Calls `save_commit_best(es, es->mode, candidate_sec)`; if false returns
  `SAVE_ERR_NOT_BETTER` without touching SD.
- On success delegates to `platform_save_write(es)`.
- `main.c` uses `platform_save_write()` after core has already committed at
  game over; the convenience wrapper remains for direct callers/tests.

## `src/platform/platform_render.c` / `.h` Changes

- `platform_render_frame(es, gc)` continues to draw the 3D scene from
  read-only state and presents only via `main.c`'s `GRRLIB_Render()`.
- Overlay selection by `gc->flow.screen`:
  - `GAME_SCREEN_PLAYING`: existing HUD (fuel, timer, active-mode best,
    carried) using `hud_snapshot_build_gc()`.
  - `GAME_SCREEN_MODE_SELECT`: full-screen menu over the background (no 3D
    scene or HUD, so a stale session from Change Mode is not shown); title,
    mode list from `game_mode_info()` (name + description), per-mode record
    via `hud_format_best(es->best_times[m], ...)` (no platform label prefix),
    selection marker at `gc->flow.mode_index`.
  - `GAME_SCREEN_PAUSED`: dimmed scene + `"PAUSED"` + pause items from
    `game_flow_pause_item_label(i)`, highlight at `gc->flow.pause_index`.
  - `GAME_SCREEN_GAME_OVER`: dimmed scene + `"GAME OVER"`, final time from
    `HudSnapshot.timer_text`, active mode name, mode best from
    `HudSnapshot.best_text`, `"NEW RECORD!"` when `gc->flow.new_record != 0`,
    and game-over items from `game_flow_gameover_item_label(i)` with highlight
    at `gc->flow.gameover_index`.
- No time/fuel arithmetic or `MM:SS` construction in platform code; all
  strings come from core formatters/metadata. No writes to `ElephantState` or
  `GoldfishContext`.
- Add presentation constants (overlay colors, menu layout) in
  `platform_render.h`; keep the existing debug input overlay (`NF_DEBUG_INPUT`)
  below/alongside as appropriate. Update its stale button-mask comment if
  touched (`Home` is `0x0080`, Nunchuk `Z` is `0x00010000`).

## `src/platform/platform_audio.c` Changes

- `platform_audio_update(gc)`:
  - If `gc->flow.screen != GAME_SCREEN_PLAYING`, set fire and ambience loop
    volumes to `0`; otherwise restore volumes from `gc->audio` as today.
  - Still drain `audio_events_after()` so the one-shot `AUDIO_CUE_FIRE_OUT`
    emitted on the transition tick plays at game over. Core emits no new cues
    while paused/game over because `sim_tick()` returns early. One-shot tails
    already playing before a pause may finish.
  - Existing new-session sequence-reset handling stays.

## `src/platform/main.c` Changes

Boot order:

1. Existing VIDEO/GRRLIB/font/WPAD/camera setup unchanged.
2. `elephant_state_init(&g_elephant, M1_WORLD_SEED);`
3. `prop_scatter_apply(&g_elephant);`
4. `platform_save_init(); platform_save_load(&g_elephant);` (v1/v2 load into
   `best_times[]`; failures silent).
5. `platform_audio_init();` (existing).
6. `goldfish_ctx_init(&g_goldfish);`
7. `game_flow_init(&g_goldfish);` — boot enters `MODE_SELECT` with Survival
   highlighted; no automatic session start.

Frame loop:

- Poll input once per frame.
- Catch-up loop: pass a copy of input with `buttons_down = 0` after the first
  tick of the frame; run `sim_tick()` up to `MAX_CATCHUP_TICKS`.
- `goldfish_record_frame()` unchanged.
- Game-over persistence latch:
  ```c
  if (g_goldfish.flow.screen == GAME_SCREEN_GAME_OVER) {
      if (!over_committed) {
          over_committed = true;
          (void)platform_save_write(&g_elephant);
      }
  } else {
      over_committed = false;
  }
  ```
- `platform_audio_update(&g_goldfish);`
- `platform_render_frame(&g_elephant, &g_goldfish);`
- `GRRLIB_Render();`
- Exit only when `g_goldfish.flow.exit_requested != 0` (remove the old
  `if (input.buttons_held & WPAD_BUTTON_HOME) break;` so Home pauses instead
  of quitting). On exit, run existing `platform_audio_shutdown()` and
  `GRRLIB_ExitSystemFont()` / `GRRLIB_Exit()` cleanup.

## Boundary Rules

- Core never includes `gccore.h`, `wiiuse/wpad.h`, `grrlib.h`, or `fat.h`.
- Platform never computes mode rules, save format, HUD times, dash/swing math,
  or menu state transitions; it forwards input and renders/read/writes core
  results.
- `GoldfishContext` (flow, cooldowns, input history) is never serialized.
- No heap calls in `src/core/` or `src/platform/`.
