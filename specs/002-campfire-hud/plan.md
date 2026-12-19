# Implementation Plan: M2 — Campfire & HUD

**Branch**: `002-campfire-hud` | **Date**: 2026-12-19 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/002-campfire-hud/spec.md`

## Summary

M2 turns the M1 skeleton into a survival loop. Three deliverables:

1. **Fuel decay in the core** — `elephant_state_tick()` gains the PRD drain law
   `drain = base_drain_per_sec + session_time_sec × difficulty_factor`, integrated per
   fixed tick and clamped to `[fuel_min, fuel_max]`. Still the single sanctioned writer of
   `ElephantState` (Constitution I).
2. **Fuel→light mapping in the core** — a pure `campfire_light_from_fuel()` maps fuel to
   `(radius, intensity)` using new `BalanceConfig` endpoints; `sim_tick()` stores the
   derived `CampfireLight` in `GoldfishContext` so the platform only reads computed values
   (FR-011, FR-013).
3. **HUD** — pure core formatters produce `"NN / 100"`, `"MM:SS"`, and
   `"Best: MM:SS"` / `"Best: --:--"` into a fixed-size `HudSnapshot`; the platform draws
   that snapshot as 2D text over the 3D scene using GRRLIB's system font.

Technical approach (from [research.md](./research.md)): explicit-Euler decay using the
pre-increment `session_time_sec`, so the host reference is a closed-form discrete
recurrence and the 10 s / 600-tick value is exactly reproducible; truncating integer
percent for the fuel readout; minutes clamped at `99:59`; linear light scaling with zero
fuel producing zero intensity; HUD text from `GRRLIB_PrintfSystemFont()` after
`GRRLIB_2dMode()`, with a primitive-drawn fallback if font initialisation fails.

## Technical Context

**Language/Version**: C11 (core, platform, tests). Target compiler `devkitPPC` gcc
(powerpc-eabi, GEKKO); host compiler native macOS `clang`.

**Primary Dependencies**: `libogc` (GX/OGC), `GRRLIB` 3D+2D mode over GX
(`GRRLIB_2dMode`, `GRRLIB_PrintfSystemFont`, `GRRLIB_InitSystemFont` from
`grrlib/GRRLIB_private.h`), `wiiuse/wpad.h`. `libfat`/`aesndlib` remain linked but unused
(M5/M4). Host tests have zero dependencies beyond clang + libc.

**Storage**: N/A. M2 keeps all state in RAM; `best_time_sec` stays read-only until the M5
`save.bin` codec.

**Testing**: Existing zero-dependency harness (`tests/`, `make test`). New suites:
fuel decay, light mapping, HUD formatting. Reference values computed in the test with
`double` accumulation of the same recurrence, compared within `1e-4f`.

**Target Platform**: Nintendo Wii (Homebrew Channel / Dolphin), 60 Hz video, fixed 60 Hz
simulation. Host: macOS clang for the test harness.

**Project Type**: Single game binary (`build/nightfire_wii.dol`) + host test executable
(`build/host/nightfire_host_tests`). Monorepo: `src/core/` hardware-free,
`src/platform/` Wii I/O, `tests/` host.

**Performance Goals**: 60 Hz frame budget (16.6 ms). M2 adds ~20 glyphs of 2D text per
frame plus one light re-parameterisation — well inside budget; measured in Dolphin as
part of SC-007 (no visible stutter across a full drain).

**Constraints**: No heap in core or frame path; no `gccore.h` / `wiiuse/*` / `grrlib.h`
under `src/core/`; no wall-clock or libc `rand` in core; fixed-size buffers only (no
`snprintf` float formatting in core — manual digit emission); `-ffp-contract=off` on host
tests so float results are reproducible.

**Scale/Scope**: ~400 LOC new core (`elephant_state.c` growth, `campfire_light.c`,
`hud_format.c`), ~150 LOC platform (HUD draw + light consumption), ~250 LOC tests.
Three new core headers. No new build targets, no new dependencies, no assets.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

Evaluated against Constitution v1.0.1 (`.specify/memory/constitution.md`):

| # | Principle / Gate | Status | How the plan satisfies it |
|---|------------------|--------|---------------------------|
| I | Elephant-Goldfish Separation (NON-NEGOTIABLE) | ✅ PASS | Decay and clamping mutate only `ElephantState` inside `elephant_state_tick()` (the existing single writer). `CampfireLight` is **derived per tick** and classified as **Goldfish** — never persisted, recomputed after `goldfish_ctx_init`, absent from save data (M5). `HudSnapshot` is a stack-local per-frame view built by a pure core function; it is not stored in either state. Classification recorded in [data-model.md](./data-model.md) §2. |
| II | Host-Testable Core Boundary (NON-NEGOTIABLE) | ✅ PASS | All new logic lands in `src/core/` with zero hardware headers; `make test` still compiles only `src/core/*.c + tests/*.c` with clang. `make check-boundary` remains green (no heap, no `rand`/`time`, no GX/GRRLIB in core). FR-014's suite runs under the same target. |
| III | Deterministic 60 Hz Simulation | ✅ PASS | Decay is a fixed per-tick explicit-Euler step using the pre-increment `session_time_sec`; no wall clock, no uninitialised memory, no libc float formatting. Bit-identical fuel series across two runs is asserted by a host test (SC-006). |
| IV | Hardware I/O Isolation | ✅ PASS | Only `platform_render.c` / `main.c` touch GRRLIB/GX. The platform receives a read-only `ElephantState` + `GoldfishContext`, calls the pure `hud_snapshot_build()` formatter, and draws strings. No gameplay math in draw code (FR-012 scenario 4). |
| V | Milestone-Scoped Delivery | ✅ PASS | Scope is exactly FR-008…FR-014: decay, clamp, timer, light mapping, HUD. Stoking/wood (M3), enemies/audio (M4), persistence/menu (M5) are excluded. `best_time_sec` is display-only; no write path is added in M2. |

**Result: PASS — no violations.** No constitution amendments required.

## Project Structure

### Documentation (this feature)

```text
specs/002-campfire-hud/
├── plan.md              # This file
├── research.md          # Phase 0 output
├── data-model.md        # Phase 1 output
├── quickstart.md        # Phase 1 output
├── contracts/
│   ├── core-api.md
│   └── platform-interface.md
└── tasks.md             # Phase 2 output (/speckit-tasks — NOT created here)
```

### Source Code (repository root)

```text
Makefile                 # unchanged (wildcards already cover new core files)

src/
├── core/                          # Hardware-free, host-testable (Constitution II)
│   ├── balance_config.h           # EXTENDED: campfire light endpoints + defaults
│   ├── elephant_state.h/.c        # EXTENDED: decay law in elephant_state_tick()
│   ├── campfire_light.h/.c        # NEW: pure fuel → (radius, intensity) mapping
│   ├── hud_format.h/.c            # NEW: pure "NN / 100", "MM:SS", "Best: …" formatters
│   ├── goldfish_ctx.h/.c          # EXTENDED: CampfireLight campfire_light field
│   ├── sim.h/.c                   # EXTENDED: compute light after elephant tick
│   ├── core_types.h               # unchanged
│   └── rng.h/.c                   # unchanged
└── platform/                      # Wii I/O only (Constitution IV)
    ├── main.c                     # EXTENDED: system-font init/exit, new render call
    ├── platform_input.h/.c        # unchanged
    └── platform_render.h/.c       # EXTENDED: fuel-driven light, 2D HUD overlay

tests/
├── test_harness.h                 # unchanged
├── test_main.c                    # EXTENDED: register three new suites
├── test_fuel_decay.c              # NEW: FR-008/009/010, SC-005/006
├── test_campfire_light.c          # NEW: FR-011 endpoints and midpoint
├── test_hud_format.c              # NEW: FR-012 formatting, edge cases
├── test_boundary_smoke.c          # unchanged
├── test_egm_state.c               # unchanged
└── test_determinism.c             # unchanged (still 3,600 ticks)
```

**Structure Decision**: Single-project layout (Option 1), unchanged from M1. New logic is
split into two small core modules (`campfire_light`, `hud_format`) rather than growing
`sim.c`, so each pure mapping is independently testable and can be reused by M4 (light
repulsion) and M5 (save preview). `platform_render_frame()` gains the read-only
`ElephantState` pointer needed for the HUD; no core→platform dependency is introduced.

## Complexity Tracking

> **Fill ONLY if Constitution Check has violations that must be justified**

No violations — section intentionally empty. M2 adds no new dependency, no new build
target, no assets, and no persistent state.
