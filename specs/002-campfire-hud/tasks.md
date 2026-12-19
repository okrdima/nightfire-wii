# Tasks: M2 — Campfire & HUD

**Input**: Design documents from `/specs/002-campfire-hud/`

**Prerequisites**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/](./contracts/)

**Tests**: Included — FR-014 and SC-008 explicitly require a host suite covering
FR-008…FR-014, so each story starts with failing host tests (TDD).

**Organization**: Tasks are grouped by user story (spec priorities: US1 P1, US3 P1, US2 P2).

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies)
- **[Story]**: US1 (fuel decay), US2 (dynamic lighting), US3 (HUD)
- Every task names the exact file path it touches

## Path Conventions

Single project: `src/core/` (hardware-free), `src/platform/` (Wii I/O), `tests/` (host).

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Shared tunables that later phases read. No behaviour change yet.

- [X] T001 Add `campfire_light_radius_max` (18.0f) and `campfire_light_intensity_max` (1.0f) fields to `BalanceConfig` and set them in `balance_config_default()` in `src/core/balance_config.h` and `src/core/balance_config.c`

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: State slot + test-suite registration so every story can land independently.

**⚠️ CRITICAL**: No user story work can begin until this phase is complete.

- [X] T002 Add `CampfireLight campfire_light;` as the last field of `GoldfishContext` in `src/core/goldfish_ctx.h` (include `campfire_light.h`) and zero it in `goldfish_ctx_init()` in `src/core/goldfish_ctx.c`
- [X] T003 Create `tests/test_fuel_decay.c`, `tests/test_campfire_light.c`, `tests/test_hud_format.c` with empty `nf_suite_*_run(void)` entry points, and register all three in `tests/test_main.c` so `make test` stays green between phases

**Checkpoint**: `env -u DEVKITPPC -u DEVKITPRO make test` passes with three additional (empty) suites.

---

## Phase 3: User Story 1 — Fuel decay simulation (Priority: P1) 🎯 MVP

**Goal**: `campfire_fuel` drains per the PRD law inside the deterministic core and clamps at `[0, 100]`; `session_time_sec` advances exactly `1/60 s` per tick.

**Independent Test**: Advance a core state N ticks from a known `BalanceConfig` on the host and assert the fuel series matches the closed-form recurrence; no hardware needed.

### Tests for User Story 1 (write first, must fail) ⚠️

- [X] T004 [P] [US1] Add decay tests to `tests/test_fuel_decay.c`: 600 ticks ⇒ `87.50417 ± 1e-4`; clamp to exactly `0.0f` and never negative; clamp at `fuel_max` when seeded above it; `session_time_sec == 3600 × SIM_DT_SEC` after 3,600 ticks; two 3,600-tick states `memcmp`-identical; first-zero tick within ±1 of the closed-form root (FR-008/009/010, SC-005/006)

### Implementation for User Story 1

- [X] T005 [US1] Implement the decay law in `elephant_state_tick()` in `src/core/elephant_state.c` in the pinned order (drain from pre-increment `session_time_sec` → subtract `drain × SIM_DT_SEC` → clamp → `session_time_sec += SIM_DT_SEC`) and update the header comment in `src/core/elephant_state.h`
- [X] T006 [US1] Run `env -u DEVKITPPC -u DEVKITPRO make test` and `make check-boundary`; confirm T004 passes and the M1 determinism suite is still green

**Checkpoint**: US1 is complete and independently verifiable on the host.

---

## Phase 4: User Story 3 — HUD overlay (Priority: P1)

**Goal**: Pure core formatters produce `NN / 100`, `MM:SS`, and `Best: MM:SS` / `Best: --:--`; the platform draws them as 2D text over the 3D scene.

**Independent Test**: Host tests assert the exact strings for the pinned table; on Dolphin the three lines update live with no garbage glyphs.

### Tests for User Story 3 (write first, must fail) ⚠️

- [X] T007 [P] [US3] Add formatting tests to `tests/test_hud_format.c`: `100.0→"100 / 100"`, `87.504→"87 / 100"`, `0.0→"0 / 100"`; time `0.0→"00:00"`, `59.99→"00:59"`, `3599.0→"59:59"`, `6000.0→"99:59"`; best `0.0→"Best: --:--"`, `92.4→"Best: 01:32"`; every buffer NUL-terminated and never written past capacity (FR-012)

### Implementation for User Story 3

- [X] T008 [P] [US3] Implement `hud_format_time`, `hud_format_fuel`, and `hud_snapshot_build` in `src/core/hud_format.h` and `src/core/hud_format.c` with manual digit emission (no `stdio.h`), truncating percent, and the `99:59` clamp
- [X] T009 [US3] Change `platform_render_frame` to `(const ElephantState *es, const GoldfishContext *gc)` in `src/platform/platform_render.h` / `src/platform/platform_render.c`, add the `PLATFORM_HUD_*` constants, and draw the three `HudSnapshot` lines after `GRRLIB_2dMode()`
- [X] T010 [US3] Add `GRRLIB_InitSystemFont()` / `GRRLIB_ExitSystemFont()` to `src/platform/main.c`, keep the single `GRRLIB_Render()` per frame, pass `&g_elephant` to the render call, and implement the no-font fallback fuel bar in `src/platform/platform_render.c`

**Checkpoint**: US1 + US3 work together; HUD reflects live fuel and timer on Dolphin.

---

## Phase 5: User Story 2 — Dynamic lighting from fuel (Priority: P2)

**Goal**: `GX_LIGHT0` radius and intensity scale linearly with fuel and reach zero at empty, driven only by core-computed values.

**Independent Test**: Host tests pin the mapping endpoints; on Dolphin with a raised drain, the campfire light visibly shrinks with the bar and goes dark at `0 / 100`.

### Tests for User Story 2 (write first, must fail) ⚠️

- [X] T011 [P] [US2] Add mapping tests to `tests/test_campfire_light.c`: `fuel=100 ⇒ (18.0, 1.0)`, `fuel=50 ⇒ (9.0, 0.5)`, `fuel=0 ⇒ (0.0, 0.0)`, out-of-range fuel clamps, and monotonic non-increase across 0…100 (FR-011)

### Implementation for User Story 2

- [X] T012 [P] [US2] Implement `campfire_light_from_fuel()` in `src/core/campfire_light.h` and `src/core/campfire_light.c` as a pure linear map using the `BalanceConfig` endpoints
- [X] T013 [US2] Insert step 1b in `sim_tick()` in `src/core/sim.c`: after `elephant_state_tick()`, set `goldfish->campfire_light = campfire_light_from_fuel(elephant->campfire_fuel, &elephant->balance)`
- [X] T014 [US2] Replace the literal diffuse-light parameters in `src/platform/platform_render.c` with `gc->campfire_light.radius` / `.intensity` and confirm zero fuel leaves only the ambient light

**Checkpoint**: All three stories are functional together; the light tracks the HUD bar.

---

## Phase 6: Polish & Cross-Cutting Concerns

**Purpose**: Hardware evidence, docs, and the milestone gate.

- [X] T015 [P] Dolphin spike for the HUD font: verify `GRRLIB_InitSystemFont()` renders text under Dolphin; if it fails, embed a redistributable TTF in `assets/` (bin2s is already wired via `DATA := assets`) and switch `src/platform/platform_render.c` to `GRRLIB_LoadTTF` + `GRRLIB_PrintfTTF` per research D5
- [X] T016 [P] Record measured evidence in `specs/002-campfire-hud/quickstart.md` (fuel at 600 ticks, first-zero tick, observed Dolphin behaviour) and update the M1 comment in `src/core/elephant_state.h` that says fuel decay "arrives M2"
- [X] T017 Run the full milestone gate: `make clean && make all`, `env -u DEVKITPPC -u DEVKITPRO make test`, `make check-boundary`, and the Dolphin checks V4–V5; confirm zero warnings and no GX FIFO errors
- [X] T018 Mark M2 tasks complete in `specs/002-campfire-hud/tasks.md` with the gate results (test count, `.dol` size/hash, Dolphin observations) and commit the milestone

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: no dependencies
- **Foundational (Phase 2)**: depends on T001 (light endpoints); blocks all stories
- **US1 (Phase 3)**: depends on Phase 2; no other story dependency
- **US3 (Phase 4)**: depends on US1 (HUD needs a changing fuel value to be meaningful) and T002/T003
- **US2 (Phase 5)**: depends on US1 (mapping input) and T002 (storage slot)
- **Polish (Phase 6)**: depends on US1 + US2 + US3

### User Story Dependencies

- **US1 (P1)**: independent; the MVP slice
- **US3 (P1)**: needs US1's fuel/timer values; touches `platform_render.*` and `main.c`
- **US2 (P2)**: needs US1's fuel value and T002's slot; also touches `platform_render.c` — run **after** US3 to avoid same-file conflicts

### Within Each User Story

- Tests first (T004, T007, T011), then implementation, then verification
- Core implementation before platform integration
- `src/platform/platform_render.c` is touched by T009, T010, T014 — sequential, never parallel

### Parallel Opportunities

- T001 and T003 touch different files and can run in parallel
- T002 and T003 touch different files and can run in parallel
- T004, T007, T011 live in separate test files and can be written in parallel once Phase 2 is done
- T008 (`hud_format.*`) and T012 (`campfire_light.*`) are independent files and can be implemented in parallel
- T015 and T016 (hardware evidence, docs) can run in parallel with each other

---

## Parallel Example: after Phase 2

```bash
# Three test files, no shared file:
Task: "T004 [US1] decay tests in tests/test_fuel_decay.c"
Task: "T007 [US3] formatting tests in tests/test_hud_format.c"
Task: "T011 [US2] mapping tests in tests/test_campfire_light.c"

# Two independent core modules:
Task: "T008 [US3] hud_format in src/core/hud_format.c"
Task: "T012 [US2] campfire_light in src/core/campfire_light.c"
```

---

## Implementation Strategy

### MVP First (User Story 1 only)

1. T001 → T002 → T003
2. T004 (failing tests) → T005 (decay) → T006 (verify)
3. **STOP and VALIDATE**: host suite proves the PRD decay law; this alone satisfies FR-008…FR-010.

### Incremental Delivery

1. Setup + Foundational → foundation ready
2. US1 → host-verified decay (MVP)
3. US3 → HUD visible on Dolphin, timer and fuel readouts live
4. US2 → light tracks fuel; full M2 experience
5. Phase 6 → hardware evidence + milestone gate + commit

### Parallel Team Strategy

M2 is a single vertical slice owned by one lane (main agent). The only safe parallel
split is core modules vs. tests: one worker writes `hud_format.*`, another writes
`campfire_light.*`, while the lane owner handles `elephant_state.c`, `sim.c`, and the
platform files, which are shared hotspots.

---

## Notes

- [P] tasks = different files, no dependencies
- `tests/test_main.c` is edited once (T003) to avoid merge conflicts
- `src/platform/platform_render.c` and `src/platform/main.c` are integration-owned
- Verify tests fail before implementing (T004, T007, T011)
- Commit after each phase checkpoint
- Avoid: writing fuel/time arithmetic in `src/platform/*`; storing `HudSnapshot` in either EGM struct

---

## M2 Gate Results (recorded 2026-12-19, T017–T018)

- **Host tests:** `env -u DEVKITPPC -u DEVKITPRO make test` → **54 test(s) run, 0 failed, 0 assertion failure(s)** (suites: fuel decay, campfire light, hud format, M1 EGM/determinism).
- **Boundary:** `make check-boundary` → `PASS (3/3 guards)`; `grep -rn "stdio.h" src/core/` → no match.
- **Wii build:** `make clean && make all` → **0 warnings**, `build/nightfire_wii.dol` **1,519,296 bytes**, sha256 `8c953e8357ada5414fe9b38a61939e1c0eb5c57b89bc91a3f0d25745fc2d6553`.
- **T015 font spike:** `GRRLIB_InitSystemFont()` returns 0 under Dolphin and `GRRLIB_PrintfSystemFont()` renders all three HUD lines; TTF fallback not needed.
- **Dolphin V4 (default config, 1,130 frames, 832×480):** frame 30 `98 / 100` · `00:01` · `Best: --:--` (wide halo); frame 400 `74 / 100` · `00:17`; frame 700 `44 / 100` · `00:31`; frame 900 `19 / 100` · `00:40`; frame 1120 `0 / 100` · `00:48` (fire out, only ambient light, player cube still visible). HUD lines update live, all glyphs render, no flicker/garbage, no GX FIFO corruption.
- **Dolphin V5 (scratch `base_drain_per_sec = 8.0f`, reverted):** light halo visibly shrinks and dims with fuel `86 → 53 → 11 → 0`; at `0 / 100` only ambient remains.
- **Quickstart evidence:** recorded in `specs/002-campfire-hud/quickstart.md` ("M2 Implementation Evidence").
