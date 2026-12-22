# Implementation Plan: M6 — Game Modes & Flow

**Branch**: `006-game-modes-flow` | **Date**: 2026-12-22 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/006-game-modes-flow/spec.md`

## Summary

M6 adds selectable game modes and a complete session flow on top of the M1–M5 engine while keeping the EGM boundary and host-testability intact:

1. **Game modes (`src/core/game_mode.h/.c`)** — `GameMode` enum (`Survival`, `Chill`, `Hardcore`) with pure mode metadata and `balance_config_for_mode()` presets. Survival copies `balance_config_default()` (all pre-M6 fields keep M5 values; new control tunables use their defaults); Chill halves drain (`base_drain_per_sec = 0.5f`, `difficulty_factor = 0.025f`) and disables enemies (`enemy_count = 0`); Hardcore raises drain (`1.5f` / `0.075f`) and enemy pressure (`enemy_count = 8`, approach `0.25–2.5` u/s).
2. **Mode-select, pause, restart, game-over flow (`src/core/game_flow.h/.c`)** — pure screen state machine (`ModeSelect`, `Playing`, `Paused`, `GameOver`) driven by `SimInput`, with D-pad/A navigation, `+`/`Home` pause, pause menu (`Resume`, `Restart`, `Change Mode`, `Exit`), and game-over menu (`Retry`, `Change Mode`). Boot enters `ModeSelect` instead of auto-starting.
3. **Complete controls (`src/core/controls.h/.c`)** — `B`/`Z` dash/repel with cooldown in `BalanceConfig`, and Wiimote swing-to-interact detected from the `input_history` accelerometer ring with threshold/debounce in `BalanceConfig`; `A` remains supported.
4. **Per-mode persistence (save format v2)** — extend `src/core/save_codec.*` to a 24-byte v2 record storing three per-mode best times, while accepting the existing 16-byte v1 record and loading it as the Survival best. Platform adapter reads/writes v2 and degrades silently on SD failure.
5. **Platform integration** — `platform_input.c` supplies Wiimote `gforce` accelerometer samples and Nunchuk `Z` in button masks; `main.c` boots into mode select, handles game-over save-once, and exits only via the pause menu; `platform_render.c` draws mode-select, pause, and game-over overlays from read-only core state.
6. **Host tests** — new `tests/test_m6_game_modes_flow.c` suite plus updates to existing layout/field pins for the new EGM fields and v2 save format.

Exact decisions and numeric tunables are in [research.md](./research.md); exact structures and state transitions are in [data-model.md](./data-model.md).

## Technical Context

**Language/Version**: C11 (`-std=c11 -Wall -Wextra -Werror -ffp-contract=off` on host tests; `-std=c11 -Wall -Wextra` on `devkitPPC`).

**Primary Dependencies**: Core adds only standard C11 headers and existing core modules (`balance_config`, `elephant_state`, `goldfish_ctx`, `sim`, `rng`, `wood_gathering`, `enemy`, `audio`, `save_codec`). Platform continues to use `libogc`/`WPAD`, `GRRLIB`, `libfat`, and existing audio adapter; no new libraries or assets.

**Storage**: `sd:/apps/nightfire_wii/save.bin` extended to v2 (24 bytes: magic, version 2, 3× `f32` LE best times, CRC-32 over bytes `0..19`). Legacy v1 (16 bytes) is read as Survival best; corrupt/missing/future saves degrade silently.

**Testing**: Existing zero-dependency host harness (`env -u DEVKITPPC -u DEVKITPRO make test`) with new M6 suite registered in `tests/test_main.c`; `make check-boundary` remains 3/3. Manual Wii/Dolphin checks in [quickstart.md](./quickstart.md).

**Target Platform**: Nintendo Wii (PowerPC GEKKO, big-endian) + macOS host (arm64/x86_64, little-endian). Explicit little-endian packing continues for save compatibility.

**Project Type**: Single game binary (`build/nightfire_wii.dol`) + host test binary (`build/host/nightfire_host_tests`).

**Performance Goals**: Flow/menu logic and dash/swing checks run inside the existing fixed 60 Hz tick with bounded work (no allocation, fixed arrays). Rendering overlay text only when not Playing; 60 Hz target unchanged.

**Constraints**: Zero heap allocation in `src/core/` and `src/platform/`; zero hardware headers in `src/core/`; zero nondeterministic calls in `src/core/`; `GoldfishContext` never persisted; mode/flow state classified per Constitution I (see data-model).

**Scale/Scope**: New core modules `game_mode`, `game_flow`, `controls`; extensions to `balance_config`, `elephant_state`, `goldfish_ctx`, `sim`, `save_codec`; platform updates in `platform_input.c`, `platform_save.c`, `platform_render.c`, `main.c`; one new host test suite (~25 tests) plus layout/pin updates in existing suites.

## Constitution Check

*GATE: Evaluated before Phase 0 research. Re-check after Phase 1 design.*

| # | Principle / Gate | Status | How the plan satisfies it |
|---|------------------|--------|---------------------------|
| I | Elephant-Goldfish Separation (NON-NEGOTIABLE) | ✅ PASS | `ElephantState` holds session mode (`mode`), per-mode best times (`best_times[GAME_MODE_COUNT]`), and session world state; `GoldfishContext` holds screen state, menu indices, dash/swing cooldowns, and transient input/spark/audio state. Per-mode records are mutated only through deterministic core helpers; flow/menu/cooldowns are never persisted. |
| II | Host-Testable Core Boundary (NON-NEGOTIABLE) | ✅ PASS | Mode presets, flow transitions, pause freeze, restart reset, dash/repel math, swing detection, and save v2 codec all live in `src/core/*` with standard C11 only and are covered by native clang host tests. No hardware headers enter core. |
| III | Deterministic 60 Hz Simulation | ✅ PASS | Mode rules are deterministic config presets; menu/pause/restart transitions are driven by input edges on fixed ticks; dash/repel and swing detection are pure functions of state + input history; no wall clock, RNG changes, or heap. Paused/GameOver ticks do not advance simulation state. |
| IV | Hardware I/O Isolation | ✅ PASS | All WPAD polling, `gforce` sampling, Nunchuk `Z` mapping, SD read/write, and menu rendering stay in `src/platform/*`. Core receives plain `SimInput`/`ElephantState` and returns plain state/status. |
| V | Milestone-Scoped Delivery | ✅ PASS | Scoped to game modes, flow screens, per-mode persistence, dash/swing controls, tests, and docs. Existing M1–M5 host suites must remain green; Survival preserves the M1–M5 ruleset. |

**Result: PASS — no violations.**

## Project Structure

### Documentation (this feature)

```text
specs/006-game-modes-flow/
├── spec.md
├── plan.md                              # This file
├── research.md                          # Phase 0 decisions & tunables
├── data-model.md                        # Structs, save v2 layout, state transitions
├── quickstart.md                        # Host + Wii/Dolphin validation guide
├── checklists/
│   └── requirements.md                  # Spec quality checklist
└── contracts/
    ├── core-api.md                      # New/changed core contracts
    └── platform-interface.md            # Input, save, render, main-loop contracts
```

### Source Code (repository root)

```text
src/
├── core/
│   ├── game_mode.h/.c                   # NEW: GameMode enum, metadata, mode presets
│   ├── game_flow.h/.c                   # NEW: screen state machine, menus, restart
│   ├── controls.h/.c                    # NEW: dash/repel + swing gesture helpers
│   ├── balance_config.h                 # M6 tunables appended
│   ├── elephant_state.h/.c              # mode, best_times[3], best-time helpers
│   ├── goldfish_ctx.h                   # flow/menu/cooldown transient fields
│   ├── sim.h/.c                         # SimInput accel/button masks, flow+controls order
│   ├── save_codec.h/.c                  # save v2 per-mode records + v1 decode
│   ├── hud_format.c                     # active-mode best formatting
│   └── audio.c                          # suppress enemy hiss when threat disabled
└── platform/
    ├── main.c                           # boot to mode select, save-once on game over, exit
    ├── platform_input.c                 # gforce accel + Nunchuk Z in SimInput
    ├── platform_save.c                  # read/write v2 (accept v1 load)
    └── platform_render.c                # mode select / pause / game-over overlays

tests/
├── test_m6_game_modes_flow.c            # NEW: modes, flow, persistence, controls
├── test_main.c                          # register M6 suite
└── test_egm_state.c, test_save_codec.c, ... # update layout/field pins
```

**Structure Decision**: Extend the existing single-project `src/core` + `src/platform` layout. New core modules follow the same pure-function style as `enemy.c`, `audio.c`, and `save_codec.c`; platform changes remain thin adapters.

## Complexity Tracking

> No Constitution Check violations. No complexity exceptions required.
