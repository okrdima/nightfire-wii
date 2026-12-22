# Research: M6 — Game Modes & Flow

**Feature**: `specs/006-game-modes-flow`
**Date**: 2026-12-22
**Status**: Planned (research decisions pin the implementation; no M6 code merged yet)

## D1. Mode Presets and Exact Tunables

- **Decision**: Add `GameMode` (`GAME_MODE_SURVIVAL = 0`, `GAME_MODE_CHILL = 1`,
  `GAME_MODE_HARDCORE = 2`, `GAME_MODE_COUNT = 3`) and a pure
  `balance_config_for_mode(GameMode)` function. `balance_config_default()`
  remains the Survival baseline: all pre-M6 fields keep their M5 values and
  the six new M6 control tunables are appended at their defaults.
  - **Survival**: exact `balance_config_default()` (all M1–M5 rules unchanged;
    M6 control tunables at defaults).
  - **Chill**: `base_drain_per_sec = 0.5f`, `difficulty_factor = 0.025f`,
    `enemy_count = 0u`. All other tunables stay at baseline.
  - **Hardcore**: `base_drain_per_sec = 1.5f`, `difficulty_factor = 0.075f`,
    `enemy_count = 8u`, `enemy_approach_rate_min = 0.25f`,
    `enemy_approach_rate_max = 2.5f`. All other tunables stay at baseline.
  - Mode metadata (`game_mode_info`): names `"SURVIVAL"`, `"CHILL"`,
    `"HARDCORE"`; descriptions:
    - Survival: `"Classic arcade survival. Keep the fire alive."`
    - Chill: `"Relaxed gathering. No shadows, slower burn."`
    - Hardcore: `"Faster burn and relentless shadows."`
- **Rationale**: A single preset function is deterministic, host-testable, and
  keeps every gameplay number in `BalanceConfig`. Setting Chill's
  `enemy_count = 0` disables both spawning and the enemy update loop without a
  second "enemies enabled" flag; `audio_update` treats `balance.enemy_count ==
  0` as no enemy pressure so Chill does not emit enemy hiss. (Keying on the
  balance preset rather than `es->enemy_count` keeps M4 tests that manually set
  `es->enemy_count = 0` with the Survival balance unchanged.) Survival remains
  a direct copy of `balance_config_default()`, satisfying FR-038.
- **Alternatives considered**:
  - Hard-coded `if (mode == ...)` branches inside simulation math: rejected;
    presets keep the math mode-agnostic and preserve determinism.
  - Chill as an infinite-fuel mode: rejected; the spec defines Chill as a
    relaxed session that still shares the game-over flow when fuel reaches 0.

## D2. Flow Screen State Machine and Boot Behavior

- **Decision**: Add a transient `GameFlowState` in `GoldfishContext` with
  `screen` (`GAME_SCREEN_PLAYING = 0`, `GAME_SCREEN_MODE_SELECT = 1`,
  `GAME_SCREEN_PAUSED = 2`, `GAME_SCREEN_GAME_OVER = 3`), menu indices,
  `new_record`, and `exit_requested`.
  - `goldfish_ctx_init()` leaves the whole context zeroed; because
    `GAME_SCREEN_PLAYING == 0`, this defaults `flow.screen` to `PLAYING` and
    preserves M1–M5 direct-core behavior plus the existing
    zero-initialized-context equality test.
  - `game_flow_init()` explicitly resets the flow to `MODE_SELECT` with
    Survival highlighted; `main.c` calls it once at boot after
    `goldfish_ctx_init()`.
  - `sim_tick()` calls `game_flow_handle_input()` first. When it returns true
    (menu/pause/restart/game-over input consumed, or screen is not `PLAYING`),
    the tick returns before any simulation step. This guarantees pause and
    game-over freeze all Elephant and Goldfish simulation state, audio bed
    updates, cooldown timers, and input history.
  - When fuel reaches `fuel_min` at the end of a `PLAYING` tick,
    `game_flow_enter_game_over()` sets `screen = GAME_OVER`,
    `gameover_index = 0`, `session_over = 1u`, and commits the session's time
    with `save_commit_best()` into the active mode's record; the return value
    sets `flow.new_record`.
  - `session_over = 1u` preserves the M4 latch contract and freezes enemy
    state at game over.
  - `game_flow_start_session(es, gc, mode)` is the sanctioned session
    (re)start: it resolves invalid modes to Survival, preserves `world_seed`
    and `best_times[]`, re-initializes `ElephantState` for the seed, installs
    the resolved mode's `BalanceConfig`, resets `session_time_sec`/
    `campfire_fuel`, re-runs `prop_scatter_apply()` and `enemy_spawn_apply()`,
    re-initializes `GoldfishContext`, and enters `PLAYING` with
    `mode_index = (u32)resolved_mode` (other flow fields reset).
- **Rationale**: Explicit flow handling in `sim_tick` keeps the freeze
  boundary in core and host-testable. Giving `GAME_SCREEN_PLAYING` the value
  `0` avoids rewriting every existing M1–M5 test to start a session while
  boot still presents mode select via `game_flow_init()`.
- **Alternatives considered**:
  - Assigning `MODE_SELECT = 0` and setting `flow.screen = PLAYING` inside
    `goldfish_ctx_init()`: rejected; it would break the existing
    zero-initialized-context equality test and make `goldfish_ctx_init()` no
    longer a pure zero-fill. Using `PLAYING = 0` keeps zero-init semantics.
  - Defaulting the boot path to `MODE_SELECT` inside `goldfish_ctx_init()`:
    rejected; would make every existing `sim_tick` test stall in the menu.
  - Freezing in `main.c` instead of core: rejected; pause/game-over freeze
    must be deterministic and host-testable, and core owns state transitions.
  - Triggering game over only on M4 enemy contact: rejected; M6 defines the
    round end as fuel reaching zero, including Chill where no enemies exist.

## D3. Input Mapping, Menu Navigation, and Catch-up Edges

- **Decision**: Extend `SimInput` with `accel_x`, `accel_y`, `accel_z` (g
  units) and define core button masks matching raw WPAD bits:
  - `SIM_BUTTON_INTERACT = 0x0008` (`A`, existing)
  - `SIM_BUTTON_DASH = 0x0004 | 0x00010000` (`B` or Nunchuk `Z`)
  - `SIM_BUTTON_PAUSE = 0x1000 | 0x0080` (`+` or `Home`)
  - `SIM_BUTTON_UP = 0x0800`, `SIM_BUTTON_DOWN = 0x0400`
  - `SIM_BUTTON_LEFT = 0x0100`, `SIM_BUTTON_RIGHT = 0x0200` (reserved for
    future horizontal menus; M6 menus are vertical)
  - Menu navigation uses `buttons_down` edges (`UP`/`DOWN`) with wrap-around;
    confirm is `SIM_BUTTON_INTERACT` (`A`). IR pointing is not required.
  - `+`/`Home` opens pause during `PLAYING`; while `PAUSED` it resumes.
  - `main.c` must deliver `buttons_down` only on the first catch-up tick of a
    frame (zero it on subsequent catch-up ticks) so one press cannot skip
    multiple menu items or trigger duplicate interact actions. Held state and
    the accelerometer sample may repeat across catch-up ticks.
- **Rationale**: Raw WPAD masks already cross the boundary verbatim; adding
  named constants keeps core free of `wiiuse` headers. Edge-only menu input
  makes navigation deterministic and avoids accidental repeats.
- **Alternatives considered**:
  - Nunchuk-stick menu navigation: rejected for M6 simplicity; D-pad is
    edge-based and immune to stick drift. Stick navigation can be added later.
  - Having core debounce `buttons_down` across catch-up ticks: rejected;
    `buttons_down` is defined as an edge supplied by the platform, and the
    platform knows the frame boundary.

## D4. Save Format v2 and Legacy v1 Migration

- **Decision**: Extend `save.bin` to a 24-byte v2 record while keeping the M5
  16-byte v1 format readable:
  - **v2 (current writer)**: bytes `0..3` magic `"NFW2"`, `4..7` `u32` LE
    version `2`, `8..11` Survival `f32` LE, `12..15` Chill `f32` LE,
    `16..19` Hardcore `f32` LE, `20..23` IEEE 802.3 CRC-32 LE over bytes
    `0..19`. `SAVE_BIN_SIZE = 24u`.
  - **v1 (legacy reader)**: bytes `0..3` magic `"NFW1"`, `4..7` version `1`,
    `8..11` single `f32` LE best time, `12..15` CRC-32 LE over bytes `0..11`.
    `SAVE_BIN_SIZE_V1 = 16u`. A v1 record loads as the Survival record; Chill
    and Hardcore records become `0.0f`.
  - `save_decode_records()` auto-detects v1/v2 and reports the detected
    `SaveFormat`. Validation order: null args → at least 8 header bytes
    (`SAVE_ERR_BAD_SIZE`) → magic (`"NFW1"`/`"NFW2"`, else `BAD_MAGIC`) →
    version matches magic (`1`/`2`, else `BAD_VERSION`) → exact size
    (`16`/`24`, else `BAD_SIZE`) → CRC-32 → each value finite and `>= 0.0f`
    (canonicalize `-0.0f` to `+0.0f`). The legacy v1-only
    `save_decode_best_time()` keeps M5's size-first validation. Unknown magic
    returns `SAVE_ERR_BAD_MAGIC`; wrong version returns `SAVE_ERR_BAD_VERSION`;
    wrong size returns `SAVE_ERR_BAD_SIZE`; CRC failure returns
    `SAVE_ERR_BAD_CRC`; invalid float returns `SAVE_ERR_BAD_VALUE`. Any error
    leaves outputs, `out_format`, and `ElephantState` unchanged (graceful
    RAM-only fallback for the whole file).
  - The writer always emits v2. Legacy v1 helpers
    `save_encode_best_time()`/`save_decode_best_time()` remain for migration
    tests/tooling.
  - `save_commit_best(es, mode, candidate_sec)` updates only
    `es->best_times[mode]` iff `candidate_sec` is finite, `>= 0.0f`, and
    strictly greater than the existing record. Equal/worse times do not
    overwrite.
  - Platform adds `platform_save_write(const ElephantState *es)` (writes v2
    with all three records). `platform_save_save_if_best()` remains as a
    commit-then-write convenience using `es->mode`.
- **Rationale**: A distinct `"NFW2"` magic plus version makes format dispatch
  unambiguous and keeps v1 files byte-identical to M5. Rejecting a corrupted
  file as a whole is consistent with the CRC covering the full record; the
  game still boots to mode select with RAM-only placeholders. Per-mode
  strict-improvement commit lives in core so it is host-testable and the
  platform only performs I/O.
- **Alternatives considered**:
  - Keep magic `"NFW1"` and bump only the version field: workable, but
    `"NFW2"` avoids a magic string that looks like v1 while carrying v2.
  - Save one file per mode (`save_survival.bin`, etc.): rejected; more SD
    writes/error paths and diverges from the existing single-file contract.
  - Partial per-mode salvage on corrupt CRC: rejected; CRC covers all records,
    so any mismatch invalidates the whole file. RAM-only placeholders satisfy
    graceful degradation.

## D5. EGM Classification

- **Decision**:
  - **ElephantState**: `mode`, `best_times[GAME_MODE_COUNT]`, `balance`,
    `world_seed`, session time/fuel, props, enemies. Only `best_times[]` is
    persisted.
  - **GoldfishContext**: `flow` (`screen`, menu indices, `new_record`,
    `exit_requested`), `controls` (`dash_cooldown_ticks`,
    `swing_cooldown_ticks`), input history/accelerometer samples, player
    transform, carried wood, sparks, campfire light, audio state/events,
    telemetry. Never persisted.
- **Rationale**: Mode selection changes persistent world rules and owns
  per-mode records, so it is Elephant-side. Screen/menu/cooldown/input state
  is per-session transient and must vanish on restart/reboot. This preserves
  Constitution Principle I.
- **Alternatives considered**:
  - Storing flow in `ElephantState`: rejected; menus and pause state are not
    world invariants and must never be saved.
  - Storing `mode` only in `GoldfishContext`: rejected; `BalanceConfig` and
    per-mode records are Elephant-side and core functions need the active mode
    from `ElephantState`.

## D6. Dash/Repel Rules

- **Decision**: Add `BalanceConfig` tunables:
  - `dash_distance = 2.0f` (world units)
  - `dash_repel_radius = 6.0f` (world units)
  - `dash_repel_push = 3.0f` (world units)
  - `dash_cooldown_ticks = 120u` (2.0 s at 60 Hz)
  - On `buttons_down & SIM_BUTTON_DASH` when
    `controls.dash_cooldown_ticks == 0`:
    1. Decrement cooldowns at the start of the controls step (saturating at 0).
    2. Determine dash direction from normalized `SimInput.move_x/move_z` when
       its magnitude is above `analog_deadzone`; otherwise use the player's
       facing vector `(sinf(yaw), cosf(yaw))`.
    3. Move the player by `dash_distance` along that direction, clamped to
       `±world_half_size`.
    4. For every alive enemy within `dash_repel_radius` (inclusive) of the
       post-dash player position, push it radially away from the player by
       `dash_repel_push`, clamped to world bounds. If enemy and player
       coincide, push along the dash direction. Enemies outside the radius,
       dead enemies, and all other enemy fields stay untouched.
    5. Set `dash_cooldown_ticks = cfg->dash_cooldown_ticks`.
  - Pressing during cooldown is ignored and never queued. Dash/repel only
    runs during `PLAYING` (sim returns early otherwise).
- **Rationale**: Instant deterministic displacement + radial push is simple,
  bounded, and directly testable; cooldown ticks avoid float drift. All
  numbers live in `BalanceConfig` per FR-045/FR-047.
- **Alternatives considered**:
  - Multi-tick dash velocity: more state and tuning; not required by the spec.
    Can be layered later behind the same tunables.
  - Damage/destroy enemies with dash: rejected; spec only requires repelling
    enemies in the configured area.

## D7. Swing-to-Interact Detection

- **Decision**: Add `BalanceConfig` tunables:
  - `swing_accel_threshold_g = 1.6f`
  - `swing_debounce_ticks = 18u` (0.3 s at 60 Hz)
  - `platform_input_poll()` copies `pad->gforce.x/y/z` into
    `SimInput.accel_x/y/z` (zero when no data/controller).
  - `controls_tick()` computes acceleration magnitude
    `hypotf(x, y, z)` for the newest sample and the immediately previous
    sample in `gc->input_history` (ring positions relative to `input_head`).
    A swing triggers on a rising edge:
    `current_mag >= threshold && previous_mag < threshold`.
  - When `controls.swing_cooldown_ticks == 0`, a rising edge sets
    `swing_cooldown_ticks = cfg->swing_debounce_ticks` and reports
    `swing_triggered = 1`. The cooldown decrements each `PLAYING` tick;
    sustained high acceleration or repeated peaks during debounce do not
    retrigger.
  - `sim_tick()` performs one interact action when either
    `SIM_BUTTON_INTERACT` is down or `swing_triggered` is set; if both occur
    on the same tick, only one `wood_handle_interact()` call runs. The swing
    edge still consumes/debounces even when `A` was pressed.
  - Inputs are not pushed/processed while not `PLAYING`, so swings during
    pause/game-over/menus do nothing.
- **Rationale**: Using magnitude makes the threshold independent of Wiimote
  orientation (gravity alone is ~1g); a rising edge from the existing ring
  history prevents a single swing from retriggering every tick, and the
  debounce handles noisy peaks. This satisfies FR-046 and reuses
  `input_history` rather than adding a second sample buffer.
- **Alternatives considered**:
  - Jerk/delta between consecutive vectors: more sensitive to orientation
    changes at rest; magnitude threshold is simpler and testable.
  - Scanning the entire 32-sample ring for any peak: can retrigger after
    debounce expires while a peak is still in history; two-sample rising edge
    is cleaner.
  - Platform-side gesture detection: rejected; core must remain host-testable
    and deterministic.

## D8. HUD, Menu Presentation, and Audio

- **Decision**:
  - `hud_format` adds `hud_format_record(seconds, out, cap)` (`"MM:SS"` or
    `"--:--"` for `<= 0`) and `hud_format_best(seconds, out, cap)`
    (`"Best: MM:SS"` / `"Best: --:--"`). `HudSnapshot.best_text` uses
    `es->best_times[es->mode]` via `elephant_best_time(es)`.
  - `game_flow.h` exposes pause/game-over menu counts and labels (`"Resume"`,
    `"Restart"`, `"Change Mode"`, `"Exit"`; `"Retry"`, `"Change Mode"`).
    `platform_render.c` draws mode-select, pause, and game-over overlays from
    read-only core state and core-provided strings; it never computes times or
    modifies state. Mode-select entries use `hud_format_best()` for each
    mode's `best_times[m]`, so the platform never prepends labels itself.
  - `audio_update()` treats `es->balance.enemy_count == 0` as no enemy
    pressure: sets `gc->audio.enemy_pressure = 0`, `gc->audio.proximity_tier =
    0`, and suppresses enemy hiss (Chill), while still emitting
    pickup/stoke/fire-out cues and updating fire/ambience beds. Keying on the
    balance preset leaves M4 tests that set `es->enemy_count = 0` with the
    Survival balance unchanged.
  - `platform_audio_update()` mutes looping fire/ambience beds when
    `gc->flow.screen != GAME_SCREEN_PLAYING`, but still drains new core events
    so the one-shot `AUDIO_CUE_FIRE_OUT` emitted on the game-over transition
    tick is played. Core emits no new cues while paused/game-over because
    `sim_tick()` returns early; one-shot tails already playing may finish.
- **Rationale**: Formatting and labels stay in core (consistent with M2/M5
  boundary rules); platform renders only. Muting beds during pause and
  game-over fulfills "audio cues do not advance" while preserving the
  game-over fire-out cue.
- **Alternatives considered**:
  - Stopping the audio engine on pause: unnecessary; muting loop volumes is
    simpler and avoids re-initialization/voice state risks.
  - Platform constructing `"Best: MM:SS"` strings: rejected by the existing
    platform contract and host-testability rule.

## D9. Game-Over Save Integration and Exit Flow

- **Decision**:
  - Core commits the best time at the game-over transition
    (`game_flow_enter_game_over()` → `save_commit_best()`), so the game-over
    screen immediately shows the updated mode best and `new_record`.
  - `main.c` watches for `gc->flow.screen == GAME_SCREEN_GAME_OVER` with a
    file-local `over_committed` latch; once per game over it calls
    `platform_save_write(&g_elephant)`. The latch resets whenever the screen
    leaves `GAME_OVER` (Retry/Change Mode), so a later round can save again.
  - SD failure is silent; RAM `best_times[]` stays updated and the HUD/game-over
    screen still reflects the new record.
  - `main.c` no longer exits on `WPAD_BUTTON_HOME` held. `Home`/`+` pauses;
    exit happens only through the pause menu `Exit` item, which sets
    `gc->flow.exit_requested`; `main.c` breaks the frame loop and shuts down
    audio/GRRLIB cleanly.
- **Rationale**: Keeps persistence I/O in platform, best-time rules in core,
  and ensures one SD write per game over. Avoids Home instantly killing the
  game now that Home is a pause binding.
- **Alternatives considered**:
  - Platform deciding "new record" from a status code: awkward with silent SD
    failure; core commit + explicit `new_record` is cleaner.
  - Auto-saving on Retry/Change Mode without game-over latch: risks duplicate
    writes and misses the game-over indicator; the single latch is explicit.

## D10. Backward Compatibility and Existing Test Impact

- **Decision**: Existing M1–M5 suites remain part of `make test`, with these
  intentional updates:
  - `ElephantState.best_time_sec` is replaced by
    `mode` + `best_times[GAME_MODE_COUNT]`; tests and `hud_format` use the new
    fields/helper.
  - `BalanceConfig`, `ElephantState`, `GoldfishContext`, and `SimInput` layout
    pins update for the new fields (see `data-model.md`).
  - M5 save-codec tests update to v2 as the current writer and retain explicit
    v1 legacy decode/migration coverage.
  - `tests/test_determinism.c`'s 3600-tick scripted run now encounters the
    game-over freeze at ~tick 2780; it is updated to assert bit-identity and
    game-over freeze rather than 3600 simulation ticks, while a separate
    `elephant_state_tick()`-only test keeps the 60 s fuel/determinism coverage.
  - M4 tests that set fuel to zero and expect `session_over`/audio behavior
    remain valid because `game_flow_enter_game_over()` sets `session_over = 1`
    and the transition tick still runs audio update. M4 tests that manually
    set `es->enemy_count = 0` while using the Survival balance keep emitting
    hiss because Chill suppression keys on `balance.enemy_count == 0`, not the
    transient count field.
  - Existing layout pins update: `sizeof(BalanceConfig) == 212`,
    `sizeof(ElephantState) == 1268` (the old 1232 + 12 for `mode`/`best_times`
    + 24 for the grown embedded `BalanceConfig`), `sizeof(SimInput) == 40`
    (+12 accel), and `sizeof(GoldfishContext) == 5992` (the old 5576 + 384 for
    32 `input_history` entries of the larger `SimInput` + 20 `flow` + 8
    `controls` + 4 tail padding to the struct's 8-byte alignment).
- **Rationale**: The M6 spec intentionally changes post-fuel-zero behavior from
  "simulation keeps running" to "game over freezes". Updating only the
  affected determinism assertion preserves the suite's intent without
  weakening coverage.
- **Alternatives considered**:
  - Letting `sim_tick` continue after fuel zero in Survival: rejected; would
    violate the game-over freeze requirement.
  - Forking a separate `sim_tick_no_flow` for old tests: rejected; duplicates
    the tick driver and risks divergence.

## D11. Host Test Suite Plan

- **Decision**: Add `tests/test_m6_game_modes_flow.c` registered from
  `tests/test_main.c`, covering:
  - Mode presets (Survival == default; Chill/Hardcore deltas; metadata).
  - Session start/restart/change-mode resets preserving `world_seed` and
    `best_times[]`.
  - Mode-select navigation/wrap/confirm and boot flow initialization.
  - Pause freeze (exact state snapshots), resume, pause toggle, Exit request.
  - Game-over transition, `session_over`, new-record flag, Retry/Change Mode.
  - Save v2 wire layout/CRC/round-trip/error cases, v1 migration, per-mode
    strict-improvement commit, `ElephantState` isolation.
  - HUD per-mode best/record formatting.
  - Dash/repel B and Z trigger, direction/clamp, cooldown/no-queue, enemy
    range boundary and dead/outside invariance.
  - Swing rising-edge threshold, noise rejection, debounce, one action with
    `A`, ignored when paused/game-over.
  - Chill enemy-hiss suppression and audio pause behavior.
- **Rationale**: Each FR-036…FR-047 behavior gets at least one host assertion
  per SC-028, while hardware/menu feel remains a manual Wii/Dolphin pass in
  `quickstart.md`.
