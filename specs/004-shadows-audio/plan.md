# Implementation Plan: M4 — Shadows & Audio

**Branch**: `004-shadows-audio` | **Date**: 2026-12-20 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/004-shadows-audio/spec.md`

## Summary

M4 delivers the threat loop and its sensory channels while keeping all math in
the hardware-free core:

1. **US1 Enemy threat scaled by fuel (FR-022/FR-023)** — deterministic seeded
   spawn in `ElephantState` (`enemies[MAX_ENEMIES]`, `enemy_count`) outside the
   light radius; pure `enemy_approach_rate(fuel, cfg)` linearly interpolating
   from `enemy_approach_rate_min` at fuel 100 to `enemy_approach_rate_max` at
   fuel 0; campfire-light repel/destroy rule; pinned session-end tick rule
   (fuel <= 0 and enemy within `enemy_reach_radius` => `GoldfishContext.session_over`,
   enemies frozen thereafter).
2. **US2 Flashlight repulsion (FR-024)** — pure cone geometry in
   `src/core/flashlight.h/.c` using existing IR-projected aim
   (`PlayerTransform.aim_*`) and `BalanceConfig` range/angle/force; enemies in
   the cone are pushed away, enemies outside are untouched; composition with
   light repulsion pinned as "max effect wins (larger distance from origin),
   ties favor campfire light".
3. **US3 Shadow silhouettes (FR-026)** — platform-only rendering in
   `platform_render.c` reading `es->enemies` and drawing dark low-poly
   silhouettes for all alive enemies regardless of light radius; no gameplay
   math or writes in the renderer.
4. **US4 aesndlib audio (FR-025)** — core-emitted `AudioEvent` ring
   (`cue`, `intensity`, `tick`, `seq`) plus derived `AudioState` bed;
   `platform_audio.h/.c` consumes events read-only and generates small
   aligned PCM waveforms into aesndlib voices (fire crackle loop, night
   ambience loop, pickup/stoke/hiss/fire-out one-shots); graceful degradation
   when init/voice allocation fails.
5. **US5/FR-028 Tests** — new host suite `tests/test_m4_shadows_audio.c`
   registered in `tests/test_main.c`, layout-pin updates, and all gates.

All tunables live in `BalanceConfig` (research D10). Enemy state is classified
as session-scoped **Elephant** state (D1) so `GoldfishContext` stays free of
seed-derived data (M1 invariant); derived audio bed, event ring and
`session_over` are **Goldfish**. See [research.md](./research.md) for every
pinned decision and [data-model.md](./data-model.md) for exact structs.

## Technical Context

**Language/Version**: C11 (`-std=c11 -Wall -Wextra -Werror -ffp-contract=off`
on host clang; `-std=c11 -Wall -Wextra` on devkitPPC gcc).

**Primary Dependencies**: Core adds only standard C11 + `<math.h>`
(`cosf`/`sinf`/`sqrtf`), existing `CoreRng`, and existing headers. Platform
adds `aesndlib` (`<aesndlib.h>`, already linked via `-laesnd`) and libogc
cache helpers; no new libraries, assets, or build targets.

**Storage**: N/A for M4 (enemies/audio are RAM-only per-session state; M5
save codec remains untouched and persists only `best_time_sec`).

**Testing**: Existing zero-dependency host harness (`tests/`, `make test`).
New suite `tests/test_m4_shadows_audio.c` with ~20 tests; update layout pins
in `tests/test_egm_state.c` and M1 visible-set expectation for enemy ids.

**Target Platform**: Nintendo Wii (Homebrew Channel / Dolphin), 60 Hz fixed
tick; macOS clang host test binary.

**Project Type**: Single game binary (`build/nightfire_wii.dol`) + host test
executable (`build/host/nightfire_host_tests`). Monorepo `src/core/`
(hardware-free), `src/platform/` (Wii I/O), `tests/` (host).

**Performance Goals**: 60 Hz frame budget (16.6 ms). Per tick: ≤16 enemies ×
few float ops (trig only during one-time init spawn), ≤16 event ring slots;
audio update per frame ≤16 float reads + event scan. Waveform generation runs
once at boot. Host suite stays well under 10 s (SC-016).

**Constraints**: No heap in core or platform source (`check-boundary` guard
2); no hardware headers in core (guard 1); no `rand`/`time`/`clock` in core
(guard 3); fixed-size arrays only; deterministic bit-identical enemy
simulation for same seed + fuel series (SC-014); all aesndlib calls confined
to `src/platform/platform_audio.c`; PCM buffers static and 32-byte aligned +
`DCFlushRange`; graceful degradation if audio init fails.

**Scale/Scope**: ~450 LOC new core (`enemy`, `flashlight`, `audio_events`,
`audio`), ~180 LOC platform (`platform_audio`, render additions, main
wiring), ~550 LOC host tests, planning docs. No asset files.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

Evaluated against Constitution v1.0.1 (`.specify/memory/constitution.md`):

| # | Principle / Gate | Status | How the plan satisfies it |
|---|------------------|--------|---------------------------|
| I | Elephant-Goldfish Separation (NON-NEGOTIABLE) | ✅ PASS | Enemies are session-scoped world state in `ElephantState`, written only by pure init/spawn/`enemy_update`; derived `AudioState`, event ring, `session_over` and `visible_entity_ids` live in `GoldfishContext` (zeroed by init). `GoldfishContext` never holds persistent/save data and stays seed-independent (ids only). Classification table in data-model §1. |
| II | Host-Testable Core Boundary (NON-NEGOTIABLE) | ✅ PASS | All spawn, fuel/approach, cone geometry, composition, session-end and event emission live in `src/core/` with standard C11 and `<math.h>` only; `make test` compiles with native clang. `make check-boundary` guards stay green (3/3). |
| III | Deterministic 60 Hz Simulation | ✅ PASS | Fixed tick order extended with explicit enemy/audio steps (research D11); seeded `CoreRng` spawn, fixed-point order float ops, no wall clock/`rand`, fixed-size zeroed arrays; identical seed/fuel => bit-identical enemies over 3,600 ticks (SC-014 host test). |
| IV | Hardware I/O Isolation | ✅ PASS | `aesndlib` and GRRLIB/GX calls live only in `src/platform/` (`platform_audio.c`, `platform_render.c`); core emits plain `AudioEvent` data; platform consumes read-only via `audio_events_after` and a local sequence cursor. Renderer reads `const ElephantState`/`GoldfishContext` only. |
| V | Milestone-Scoped Delivery | ✅ PASS | Scope is exactly M4 FR-022..FR-028/SC-013..016; no M5 changes, no spec.md edits; preserves M1–M3 scenarios (existing tests green with documented M4 layout/visible-set updates). |

**Result: PASS — no violations.** No constitution amendments required.

## Spec Deviations & Resolved Open Questions

| Open question / edge | Resolution |
|---|---|
| Session end at fuel 0 | `session_over` latches when `fuel <= fuel_min` AND any alive enemy is within `enemy_reach_radius` (1.5) of origin; enemy step is skipped afterward (bit-frozen). At fuel > 0 contact never ends the session, so stoking delays it indefinitely. Existing M2/M5 save-on-fuel-zero in `main.c` is unchanged. |
| Repulsion composition | Approach first, then candidates: light repel projects to current light radius; flashlight pushes away from player. If both affect the enemy, candidate farther from origin wins; tie favors light; destroy mode takes precedence. Not additive. Host-pinned. |
| Audio assets & aesndlib setup | Generated mono16 32 kHz PCM into static `ATTRIBUTE_ALIGN(32)` buffers at init (no asset files): 2 looping beds + 4 one-shot voices via `AESND_AllocateVoice`/`AESND_PlayVoice`; `DCFlushRange`; all calls guarded by `g_audio_ok`. Init returns false on voice allocation failure; silent no-op degradation. |
| Flashlight aim mapping | Uses existing PRD §3 Wiimote IR cursor projection (`PlayerTransform.aim_*` / `aim_valid`); cone active only when aim is valid and non-degenerate; no Nunchuk-stick aim fallback. Pure `flashlight_cone_from_aim` + `flashlight_contains`. |
| `enemy_light_mode` default | Repel (0) to light boundary; destroy (1) selectable via `BalanceConfig` and tested. |

No edits to `spec.md` are made; no spec requirement is knowingly dropped.

## Project Structure

### Documentation (this feature)

```text
specs/004-shadows-audio/
├── spec.md              # unchanged
├── plan.md              # this file
├── research.md          # D1–D11 decisions
├── data-model.md        # types, EGM classification, transitions
├── quickstart.md        # host/Wii/Dolphin validation steps
├── contracts/
│   ├── core-api.md
│   └── platform-interface.md
└── tasks.md             # /speckit-tasks output
```

### Source Code (repository root)

```text
src/
├── core/                              # Hardware-free, host-testable
│   ├── balance_config.h               # EXTENDED: M4 tunables
│   ├── elephant_state.h/.c            # EXTENDED: enemies[]/enemy_count; spawn in init
│   ├── goldfish_ctx.h/.c              # EXTENDED: session_over, audio, audio_events
│   ├── enemy.h/.c                     # NEW: spawn, approach rate, light/composition step
│   ├── flashlight.h/.c                # NEW: pure cone constructor + contains
│   ├── audio_events.h                 # NEW: AudioCue/AudioEvent/AudioState types
│   ├── audio.h/.c                     # NEW: event emit, per-tick mix/cues, read-only collect
│   ├── wood_gathering.c               # EXTENDED: pickup/stoke event emission
│   ├── sim.c                          # EXTENDED: enemy + audio ticks, visible ids
│   └── ... existing unchanged
├── platform/
│   ├── platform_audio.h/.c            # NEW: aesndlib adapter + generated PCM
│   ├── platform_render.h/.c           # EXTENDED: enemy shadow silhouettes
│   └── main.c                         # EXTENDED: audio init/update/shutdown
└── ...
tests/
├── test_m4_shadows_audio.c            # NEW: FR-022..FR-028, SC-013/014/016
├── test_main.c                        # EXTENDED: register M4 suite
└── test_egm_state.c                   # EXTENDED: M4 layout/config pins, visible set
```

**Structure Decision**: Single-project layout unchanged from M1–M3. New
modules split by responsibility (`enemy`, `flashlight`, `audio`) so each pure
rule is host-testable in isolation and `sim.c` remains a thin fixed-order
driver. Platform gains one module (`platform_audio`) matching the existing
`platform_input`/`platform_save`/`platform_render` pattern.

## Complexity Tracking

> **Fill ONLY if Constitution Check has violations that must be justified**

No violations — section intentionally empty.
