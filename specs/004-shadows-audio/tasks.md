---
description: "Task list for M4 — Shadows & Audio"
---

# Tasks: M4 — Shadows & Audio

**Input**: Design documents from `/specs/004-shadows-audio/`
**Prerequisites**: `plan.md`, `spec.md`, `research.md`, `data-model.md`, `contracts/core-api.md`, `contracts/platform-interface.md`
**Tests**: Required by FR-028 / SC-016; host tests live in `tests/test_m4_shadows_audio.c` and are registered in `tests/test_main.c`.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: can run in parallel (different files, no dependencies)
- **[Story]**: US1 (enemy threat), US2 (flashlight), US3 (shadow rendering), US4 (audio)

---

## Phase 1: Setup (Shared Infrastructure)

- [x] T001 Confirm `specs/004-shadows-audio/` planning artifacts (`plan.md`, `research.md`, `data-model.md`, `contracts/`, `quickstart.md`) resolve all four spec open questions
- [x] T002 Extend `BalanceConfig` in `src/core/balance_config.h` and `balance_config_default()` in `src/core/elephant_state.c` with the M4 enemy/flashlight/audio tunables (research D10)

---

## Phase 2: Foundational (Blocking Prerequisites)

- [x] T003 [P] Add M4 core data types in `src/core/audio_events.h` (`AudioCue`, `AudioEvent`, `AudioState`, `MAX_AUDIO_EVENTS`, `AUDIO_PROXIMITY_TIERS`)
- [x] T004 [P] Add `src/core/flashlight.h` with `FlashlightCone` and pure cone constructors/`flashlight_contains` declarations
- [x] T005 Extend `ElephantState` (`src/core/elephant_state.h`) with `Enemy enemies[MAX_ENEMIES]` + `enemy_count` and call seeded spawn from `elephant_state_init()`
- [x] T006 Extend `GoldfishContext` (`src/core/goldfish_ctx.h`) with `session_over`, `AudioState audio`, `AudioEvent audio_events[MAX_AUDIO_EVENTS]`, `audio_event_head`, `audio_event_seq`; `goldfish_ctx_init()` zeroes them

**Checkpoint**: Core types/config extended; existing suites updated for new layout pins.

---

## Phase 3: User Story 1 — Enemy threat scaled by fuel (Priority: P1)

**Goal**: Deterministic seeded enemies approach the campfire faster as fuel drops, are repelled/destroyed by light radius, and end the session on contact at fuel 0.

**Independent Test**: Host test spawns enemies from `world_seed`, advances scripted fuel, and asserts spawn determinism, monotonic approach scaling, stoke defense, and session-end behavior.

- [x] T007 [US1] Implement `src/core/enemy.h` / `src/core/enemy.c`: `MAX_ENEMIES`, `Enemy`, `EnemyTickResult`, seed-salted polar spawn (`enemy_spawn_generate` / `enemy_spawn_apply`), linear `enemy_approach_rate(fuel, cfg)`, light repel/destroy rule, contact detection, world clamp
- [x] T008 [US1] Wire enemy step into `src/core/sim.c`: refresh light after stoke, derive flashlight, run `enemy_update` unless `session_over`, latch `session_over` on contact at fuel <= fuel_min, extend visible set with alive enemy ids (1..N) capped at `MAX_VISIBLE`
- [x] T009 [US1] Add host tests in `tests/test_m4_shadows_audio.c`: seeded spawn determinism + outside-light + capacity/zero-tail, approach rate monotonicity/endpoints, stoke repulsion same tick, destroy mode, 60 s deterministic simulation, arrival at fuel 0 within worst case + frozen after end, well-stoked delay

**Checkpoint**: US1 fully testable on host.

---

## Phase 4: User Story 2 — Flashlight repulsion (Priority: P2)

**Goal**: A pure cone-geometry flashlight derived from player aim repels enemies inside the cone only; composition with light repulsion is pinned (max effect wins, ties favor light, destroy precedence).

**Independent Test**: Host test places enemies in/out of the cone, checks range/angle boundaries and config force/range, and verifies composition.

- [x] T010 [US2] Implement `src/core/flashlight.c`: `flashlight_cone_from_aim`, `flashlight_cone_from_player`, `flashlight_contains` (range and half-angle boundaries inclusive, inactive when aim invalid/degenerate)
- [x] T011 [US2] Extend `src/core/enemy.c` with flashlight push-away candidate and composition rule: light-repel vs flashlight candidate picks larger distance from origin; tie favors light; destroy mode takes precedence; no additive stacking
- [x] T012 [US2] Add host tests in `tests/test_m4_shadows_audio.c`: cone geometry boundaries, inactive aim cases, repel only in cone, force/range from BalanceConfig, works at fuel 0, max-wins both ways, tie favors light, destroy precedence

**Checkpoint**: US2 fully testable on host.

---

## Phase 5: User Story 3 — Shadow rendering (Priority: P3)

**Goal**: Platform renderer draws alive enemies as dark low-poly silhouettes from read-only core state, never culled by light radius.

**Independent Test**: Code inspection confirms read-only access; Dolphin shows dark silhouettes around the clearing.

- [x] T013 [US3] Add silhouette constants to `src/platform/platform_render.h` and render alive `es->enemies` as two stacked dark cubes in `src/platform/platform_render.c` (no state writes, no gameplay math, no light-radius culling)

**Checkpoint**: Renderer updated; core state untouched.

---

## Phase 6: User Story 4 — Audio via aesndlib (Priority: P2)

**Goal**: Core emits audio events and derived bed intensities; platform plays them via aesndlib with generated PCM buffers and graceful degradation.

**Independent Test**: Host tests verify event emission/ordering/threshold cues/fire-out latch/read-only collection; Dolphin verifies audible cues.

- [x] T014 [US4] Implement `src/core/audio.h` / `src/core/audio.c`: `audio_emit_event`, `audio_events_after` (read-only, seq-sorted, ring-safe), `audio_proximity_tier`, `audio_update` (bed intensities, tier increase + periodic hiss, fire-out latch)
- [x] T015 [US4] Emit `AUDIO_CUE_PICKUP` / `AUDIO_CUE_STOKE` from successful `wood_pickup` / `wood_stoke` in `src/core/wood_gathering.c`; call `audio_update()` in `sim_tick`
- [x] T016 [US4] Add `tests/test_m4_shadows_audio.c` tests: pickup/stoke ordering + failed actions silent, ring wrap and read-only `audio_events_after`, tier classifier, threshold frequency/intensity escalation, fire-out once and bed intensities
- [x] T017 [US4] Create `src/platform/platform_audio.h` / `src/platform/platform_audio.c`: `AESND_Init`, six voices (2 looping beds + 4 one-shots), static 32-byte aligned generated mono16 32 kHz PCM + `DCFlushRange`, volume from core intensities, event playback via `audio_events_after`, init-failure silent no-op degradation, shutdown
- [x] T018 [US4] Wire `platform_audio_init` / `platform_audio_update` / `platform_audio_shutdown` in `src/platform/main.c`

**Checkpoint**: Core+platform audio complete; host tests cover event emission.

---

## Phase 7: Polish & Cross-Cutting Concerns

- [x] T019 Update `tests/test_egm_state.c`: M4 config defaults/validation, exact layout pins (`BalanceConfig`, `ElephantState`, `GoldfishContext`, `Enemy`, `AudioState`, `AudioEvent`, `FlashlightCone`), and visible-set expectation (player id 0 + alive enemy ids); register M4 suite in `tests/test_main.c`
- [x] T020 Run full gates: `env -u DEVKITPPC -u DEVKITPRO make test`, `make check-boundary`, `make clean && make all` (0 warnings); grep aesndlib isolation and renderer read-only
- [x] T021 Verify in Dolphin (boot, silhouettes, audio if available) and update `PROGRESS.md` / `specs/004-shadows-audio` completion notes
- [x] T022 Commit M4 on `master`

---

## Dependencies & Execution Order

- Phase 1 → Phase 2 → US1 (P1) → US2 (P2) → US3 (P3) / US4 (P2) → Polish.
- T003/T004 can run in parallel; T007 depends on T002–T006; T010/T011 depend on T007; T014/T015 depend on T003/T006; T017/T018 depend on T014/T015.
- Host tests are written alongside each story and all run through `make test`.

## Implementation Strategy

Deliver US1 as the MVP threat loop first, then add flashlight repulsion (US2), then platform shadow rendering (US3) and audio (US4), keeping all core math hardware-free and deterministic. Finish with layout-pin updates, full gate, Dolphin check, docs, and commit.
