# Implementation Plan: M1 — Engine Skeleton

**Branch**: `001-engine-skeleton` | **Date**: 2026-12-18 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/001-engine-skeleton/spec.md`

## Summary

M1 delivers the engine skeleton: a devkitPro/`devkitPPC` Makefile build producing a `.dol`
that runs on Wii hardware and Dolphin, the EGM state structs (`ElephantState` /
`GoldfishContext` with `BalanceConfig`) defined in a hardware-free `src/core/`, a native
macOS `clang` host test harness that compiles `src/core/*` with zero Wii/devkitPPC
dependencies, and a GRRLIB 3D scene showing a player cube moving on the XZ plane via the
Nunchuk stick (0.15 deadzone) with Wiimote IR aim projected onto the ground plane.

Technical approach (from `research.md`): a minimal zero-dependency C test harness driven by
`make test`; the core/platform boundary enforced by construction (host target has no
devkitpro include paths, so any hardware header is a fatal error) plus an explicit
`make check-boundary` grep guard; a pure `sim_tick()` core function driven at a fixed 60 Hz
by a platform loop with catch-up clamping; player transform classified as Goldfish state
(never persisted); GRRLIB 3D mode with `GRRLIB_DrawCube` / `GRRLIB_DrawTessPanel` for the
M1 scene.

## Technical Context

**Language/Version**: C11 (core + platform + tests); C++17 permitted by constitution but
M1 is pure C11. Target compiler: `devkitPPC` gcc (powerpc-eabi, GEKKO). Host compiler:
native macOS `clang` (Xcode command line tools).

**Primary Dependencies**: `libogc` (GX/OGC), `GRRLIB` (3D mode over GX), `wiiuse/wpad.h`
(controller input, shipped with libogc), devkitPro toolchain (`/opt/devkitpro`). `libfat`
and `aesndlib` are linked but unused in M1 (M5/M4 respectively). Host tests have **zero**
dependencies beyond clang + libc.

**Storage**: N/A for M1. SD `save.bin` persistence is M5 (spec 005). M1 state lives only in
RAM (`ElephantState` + `GoldfishContext`).

**Testing**: Custom minimal C test harness (`tests/`) compiled and run by `make test` with
native clang (exit 0 = pass, prints executed-test count). Hardware verification in Dolphin
(equivalent to hardware for M1 per spec assumptions); real-console sign-off is M5.

**Target Platform**: Nintendo Wii (Homebrew Channel / Dolphin), 60 Hz video, fixed 60 Hz
simulation tick. Host: macOS (clang) for the test harness.

**Project Type**: Single game binary (`build/nightfire_wii.dol`) plus a host test executable
(`build/host/nightfire_host_tests`). Monorepo layout: `src/core/` (hardware-free),
`src/platform/` (Wii I/O), `tests/` (host).

**Performance Goals**: 60 Hz simulation and rendering (16.6 ms frame budget; violations are
defects per constitution). Host test target compiles and exits 0 in under 10 s from a clean
checkout (SC-001). Two core runs with identical seed/inputs are bit-identical after 3,600
ticks (SC-003).

**Constraints**: No dynamic allocation in `src/core/*` or inside the game loop (fixed-size
arrays, named constants only); no `ogc`/`gccore.h`, `wiiuse/wpad.h`, or `grrlib.h` includes
under `src/core/` (FR-003, build-enforced); GPU-submitted buffers 32-byte aligned with
`DCFlushRange` where applicable (`.agents/rules/wii-hardware.md`); no RTTI/exceptions/heavy
STL; host tests must not require devkitPro; deterministic core — no wall-clock reads, no
uninitialized memory, seeded RNG only.

**Scale/Scope**: M1 code footprint is small (< ~2,000 LOC across core/platform/tests).
Constants fixed by this plan: `MAX_PROPS=64`, `MAX_PARTICLES=128`, `MAX_VISIBLE=32`,
`INPUT_HISTORY=32` (spec-fixed), `TICK_HZ=60`, `MAX_CATCHUP_TICKS=4`, analog deadzone
`0.15` (PRD-fixed). Five milestones total; M1 gates all later logic work.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

Evaluated against Constitution v1.0.1 (`.specify/memory/constitution.md`):

| # | Principle / Gate | Status | How the plan satisfies it |
|---|------------------|--------|---------------------------|
| I | Elephant-Goldfish Separation (NON-NEGOTIABLE) | ✅ PASS | `ElephantState` holds exactly the PRD field list; `GoldfishContext` holds `input_history[32]`, `sparks[MAX_PARTICLES]`, `visible_entity_ids[MAX_VISIBLE]`, `FrameTelemetry`. New per-session state (player transform, aim point) is explicitly classified as **Goldfish** (never persisted) before being written — see `research.md` D5 and `data-model.md`. Mutation only via pure core functions. |
| II | Host-Testable Core Boundary (NON-NEGOTIABLE) | ✅ PASS | `make test` compiles `src/core/*` + `tests/*` with native clang only; no devkitpro include paths exist in that target, so any hardware header is a fatal error (FR-003). Reinforced by `make check-boundary` grep guard. See `research.md` D2, `contracts/build-targets.md`. |
| III | Deterministic 60 Hz Simulation | ✅ PASS | Fixed 60 Hz tick driven from core (`sim_tick`), seeded xorshift32 RNG in core, no wall-clock reads or uninitialized memory in `src/core/*`, catch-up clamped (`MAX_CATCHUP_TICKS=4`) with overruns recorded in `FrameTelemetry`. Bit-identity verified by host test over 3,600 ticks (SC-003). See `research.md` D6, D8. |
| IV | Hardware I/O Isolation | ✅ PASS | All WPAD/GRRLIB/GX access stays in `src/platform/*` behind a narrow contract: platform produces plain `SimInput` data and consumes plain render state; core never calls platform functions. Entry point moves to `src/platform/main.c`. See `contracts/platform-interface.md`. |
| V | Milestone-Scoped Delivery | ✅ PASS | M1 scope fixed to build + EGM structs + host harness + player cube/movement. Fuel decay gameplay (M2), prop scattering (M3), enemies/audio (M4), persistence (M5) explicitly excluded; structs for them exist but carry no M1 logic. |

**Result: PASS — no violations.** No constitution amendments required.

## Project Structure

### Documentation (this feature)

```text
specs/001-engine-skeleton/
├── plan.md              # This file
├── research.md          # Phase 0 output
├── data-model.md        # Phase 1 output
├── quickstart.md        # Phase 1 output
├── contracts/           # Phase 1 output
│   ├── core-api.md
│   ├── platform-interface.md
│   └── build-targets.md
└── tasks.md             # Phase 2 output (/speckit-tasks — NOT created here)
```

### Source Code (repository root)

```text
Makefile                 # RESTRUCTURED: dispatcher — `all` (Wii .dol, needs DEVKITPPC),
                         # `test` (host, clang only), `check-boundary`, `clean`
compile_flags.txt        # unchanged (clangd/IDE hints for the PPC target)

src/
├── core/                # Hardware-free, host-testable (Constitution II)
│   ├── balance_config.h     # BalanceConfig struct + M1 default constant table
│   ├── elephant_state.h     # ElephantState, StaticProp + pure update API
│   ├── elephant_state.c
│   ├── goldfish_ctx.h       # GoldfishContext, Spark, FrameTelemetry, PlayerTransform
│   ├── goldfish_ctx.c
│   ├── sim.h                # SimInput (boundary data contract) + sim_tick()
│   ├── sim.c                # fixed-tick logic: deadzone, movement, aim projection
│   └── rng.h / rng.c        # seeded xorshift32 (no libc rand, no wall clock)
└── platform/            # Wii I/O only (Constitution IV)
    ├── main.c               # moved from src/main.c: GRRLIB boot, 60 Hz loop, cleanup
    ├── platform_input.h/.c  # WPAD polling → SimInput (Nunchuk normalize, IR read)
    └── platform_render.h/.c # GRRLIB 3D scene: ground plane, player cube, camera, lights

tests/                   # Host test harness (native clang, zero deps)
├── test_harness.h          # minimal assert/report macros + runner glue
├── test_main.c             # runs all suites, prints count, exits 0/nonzero
├── test_boundary_smoke.c   # core compiles w/o hardware headers; fuel clamp sanity
├── test_egm_state.c        # struct fields, Goldfish re-init, no persistence fields
└── test_determinism.c      # 2× 3,600-tick runs, memcmp bit-identity (SC-003)

build/                   # Wii .dol/.elf (existing) + build/host/ test binary
```

**Structure Decision**: Single-project layout (Option 1) matching the existing repo and
Constitution constraints. `src/main.c` (currently a 2D placeholder including hardware
headers directly) is **moved to `src/platform/main.c`** and rewritten as the thin platform
entry point; the existing top-level Makefile already wildcards `src/`, `src/core/`,
`src/platform/` into the `.dol`, so only the host-side targets and the `DEVKITPPC` guard
need restructuring (see `contracts/build-targets.md`). Core owns the `SimInput` struct
definition so the boundary data contract has a single source of truth.

## Complexity Tracking

> **Fill ONLY if Constitution Check has violations that must be justified**

No violations — section intentionally empty. The design uses the simplest structure that
satisfies all five principles: one binary, one test target, zero new dependencies, zero
new build systems.