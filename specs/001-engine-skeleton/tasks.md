---

description: "Task list for feature 001-engine-skeleton (M1 — Engine Skeleton)"
---

# Tasks: M1 — Engine Skeleton

**Input**: Design documents from `specs/001-engine-skeleton/`
**Prerequisites**: plan.md (required), spec.md (required), research.md, data-model.md, contracts/core-api.md, contracts/platform-interface.md, contracts/build-targets.md, quickstart.md

**Tests**: INCLUDED — the spec explicitly requests a host test harness (FR-002, SC-001/SC-003, quickstart V2/V4), so test tasks appear throughout.

**Organization**: Tasks are grouped by user story to enable independent implementation and testing of each story.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies on incomplete tasks)
- **[Story]**: Which user story this task belongs to (US1, US2, US3)
- Exact file paths are included in every description

## Path Conventions

- Single-project repository layout per plan.md: `src/core/` (host-testable), `src/platform/` + `src/main.c` (Wii hardware), `tests/` (host tests), top-level `Makefile`
- All paths below are relative to the repository root

<!--
  ============================================================================
  SUMMARY
  ============================================================================
  - Setup: 1 task (move main.c into src/platform/)
  - Foundational: 4 tasks (Makefile dispatcher + test harness)
  - US1 (P1): 4 tasks — host build/test target + boundary guards
  - US2 (P1): 6 tasks — EGM structs + host unit/determinism tests
  - US3 (P2): 7 tasks — platform layer + Wii smoke boot (spike-first)
  - Polish: 3 tasks
  - Total: 25 tasks
  - MVP scope: Setup + Foundational + US1 + US2 (15 tasks)
  ============================================================================
-->

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Move `main.c` into the platform directory so the `src/platform/` boundary exists and the Makefile `SOURCES` line stays valid.

- [X] T001 Move `src/main.c` → `src/platform/main.c` with `git mv` (content unchanged); verify `make all` still produces `build/nightfire_wii.dol` (Makefile already lists `src/platform` in SOURCES)

**Checkpoint**: Repo structure matches plan.md; Wii build unchanged.

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Makefile dispatcher restructure + shared test harness + boundary scaffolding. All user stories depend on this phase.

**⚠️ CRITICAL**: No user story work can begin until this phase is complete.

- [X] T002 Restructure top-level `Makefile` per contracts/build-targets.md: wrap the existing `DEVKITPPC` guard and `wii_rules` include inside the `all` branch so the file parses without devkitPro; keep `TARGET`, `SOURCES`, `LIBS`, and the recursive build byte-compatible (regression guard: `make all` output unchanged)
- [X] T003 Add `test` target to `Makefile`: compile `src/core/*.c` + `tests/*.c` with native clang (`-std=c11 -ffp-contract=off -Isrc`), output `build/host/nightfire_host_tests`, then execute it (exit 0 = pass); no devkitpro includes or env required
- [X] T004 Add `check-boundary` and `clean`/`help` targets to `Makefile` per contracts/build-targets.md: grep guards rejecting `gccore.h|grrlib|ogc|wiiuse` and `malloc|calloc|realloc|free` inside `src/core/`; `clean` removes `build/` entirely
- [X] T005 Create `tests/test_harness.h` and `tests/test_main.c` per contracts/core-api.md: minimal C11 harness (TEST/ASSERT_EQ/ASSERT_TRUE macros, per-test pass/fail counts, non-zero exit on any failure, summary line) and entry point that runs all registered suites

**Checkpoint**: `make test` and `make check-boundary` work (with an empty or smoke-only test set); `make all` still builds the .dol.

---

## Phase 3: User Story 1 — Host-Side Build & Test Harness (Priority: P1) 🎯 MVP

**Goal**: Host test infrastructure that proves the core/platform boundary — `make test` builds and passes with zero devkitPro, `make check-boundary` grep-guards core purity.

**Independent Test**: Run `env -u DEVKITPPC make test` (quickstart V2) and `make check-boundary` (V3) on a devkitPro-free machine; both must exit 0.

### Tests for User Story 1 (write first — the boundary smoke test IS the deliverable)

- [X] T010 [P] [US1] Create `tests/test_boundary_smoke.c`: one trivially-passing test (e.g. `1 + 1 == 2`) linking only against a core TU, proving clang compiles+runs `src/core/` without any devkitpro header
- [X] T011 [US1] Wire `tests/test_boundary_smoke.c` into the T003 host build and verify `env -u DEVKITPPC make test` exits 0 (quickstart V2), including the "zero devkitpro files referenced" check

### Implementation for User Story 1

- [X] T012 [P] [US1] Create `src/core/sim.h` and `src/core/sim.c` skeleton: `sim_init_world` / `sim_step_tick` stubs (no-op bodies, correct signatures per contracts/core-api.md) so the host TU compiles and the smoke test links
- [X] T013 [US1] Verify `make check-boundary` exits 0 with `src/core/` populated (quickstart V3), and `make clean && make all` still produces `build/nightfire_wii.dol` (quickstart V1 — no Wii regression)

**Checkpoint**: FR-002, FR-003, SC-001 validated. MVP demo path works on host.

---

## Phase 4: User Story 2 — Elephant-Goldfish State Structures (Priority: P1)

**Goal**: Hardware-free core with the EGM structs and deterministic tick API, verified by host unit tests.

**Independent Test**: `make test` runs the EGM struct + determinism suites natively; `make check-boundary` still passes; two identical seeds stepping 3,600 ticks produce bit-identical state.

### Tests for User Story 2 (write first — they encode the data-model contracts)

- [X] T020 [P] [US2] Create `tests/test_egm_state.c`: per-field value/size/invariant assertions for `BalanceConfig` defaults (60 Hz, 0.15f deadzone, 8.0f speed, world half-extent, 1.0f fuel decay), `ElephantState` initial state (`world_seed` set, `session_time_sec`/`campfire_fuel`/`best_time_sec` at initial values, `static_props` count in range, no padding surprises via `sizeof` checks), and `GoldfishContext` ring invariants (input history wrap, spark pool recycle) — per data-model.md
- [X] T021 [P] [US2] Create `tests/test_determinism.c` (SC-003, quickstart V4): two `ElephantState`+`GoldfishContext` pairs built from identical seeds, driven through the same scripted input sequence for 3,600 ticks via the sim API, compared with `memcmp` for bit-identity; also asserts fuel decay rate and deadzone behavior from `BalanceConfig`

### Implementation for User Story 2

- [X] T022 [P] [US2] Create `src/core/balance_config.h` and `src/core/elephant_state.h`/`elephant_state.c`: `BalanceConfig` defaults, `MAX_PROPS=64` static props array, `ElephantState` with pure mutation functions per contracts/core-api.md (no heap, no globals, no wall-clock)
- [X] T023 [P] [US2] Create `src/core/goldfish_ctx.h`/`goldfish_ctx.c`: `GoldfishContext` with 32-entry input history ring, 128-entry spark ring pool, `MAX_VISIBLE=32` visible entity list, and reset/append helpers per contracts/core-api.md
- [X] T024 [US2] Create `src/core/rng.h`/`rng.c` (deterministic PRNG per research D-decisions) and implement `sim_step_tick` in `src/core/sim.c`: fixed-tick update consuming input history + RNG, deadzone applied, fuel decay per `BalanceConfig`, `MAX_CATCHUP_TICKS` guard documented; all behind the contracts/core-api.md signatures
- [X] T025 [US2] Run full host gate: `make test` passes T020+T021 suites natively (SC-001), `make check-boundary` exits 0 (FR-003), `make all` still builds the .dol unchanged

**Checkpoint**: FR-001 (core part), FR-004, FR-006, SC-003 validated on host. Constitution principles I–IV enforced by tests.

---

## Phase 5: User Story 3 — Player Cube on Wii Hardware (Priority: P2)

**Goal**: The platform layer boots on real Wii hardware and renders the rotating player cube; the game loop calls into the (now real) core sim.

**Independent Test**: `make all` produces `build/nightfire_wii.dol`; booting on Wii/RV shows the rotating cube with no crash (quickstart V5/V6).

### Implementation for User Story 3

**⚠️ Spike-first**: T030 proves the GRRLIB 3D camera/link sequence on hardware BEFORE T032–T034 fill in the full loop (research D6/D7 risk mitigation).

- [X] T030 [P] [US3] Spike: minimal `src/platform/main.c` GRRLIB 3D boot (VIDEO_Init → GRRLIB_Init → camera settings → `GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, false)` → draw one cube → exit cleanly) per contracts/platform-interface.md boot order; build with `make all` and smoke-test on Wii/RV (quickstart V5)
- [X] T031 [P] [US3] Create `src/platform/platform_input.h`/`platform_input.c`: WPAD init (`WPAD_Init(0)`, `WPAD_FMT_BTNS_ACC_IR` data format) and an `analog → [x,y] + deadzone(0.15f)` mapping function per contracts/platform-interface.md (hardware I/O isolated here, never in core)
- [X] T032 [P] [US3] Create `src/platform/platform_render.h`/`platform_render.c`: `GRRLIB_3dMode` render wrapper exposing a `render_visible_entities(const GoldfishContext*)` entry that draws static props + player cube from the goldfish context (platform → core dependency direction only)
- [X] T033 [US3] Rewrite `src/platform/main.c` into the full fixed-tick loop per contracts/platform-interface.md: 60 Hz tick with accumulator + `MAX_CATCHUP_TICKS=4` clamp, poll platform_input → fill `GoldfishContext` input history → `sim_step_tick` → `render_visible_entities`, no allocation inside the frame loop
- [X] T034 [US3] Integrate: confirm `src/platform/*` includes core headers and calls the T024 sim API (replacing T012 stubs), and `src/core/` remains untouched by the integration
- [X] T035 [US3] Hardware gate: `make all` produces `build/nightfire_wii.dol` (quickstart V6, SC-002); boot on Wii/RV — cube visible, rotating, no crash, frame loop stable over several minutes
- [X] T036 [US3] Final regression gate: `env -u DEVKITPPC make test` still exits 0 and `make check-boundary` still exits 0 after all platform work (host tests never broke)

**Checkpoint**: FR-005, SC-002, SC-004 validated on hardware. All spec success criteria met.

---

## Phase 6: Polish & Cross-Cutting Concerns

- [X] T040 [P] Update `AGENTS.md` / `README` build docs if present: document `make test`, `make check-boundary`, and the devkitPro-free host workflow (quickstart prerequisites)
- [X] T041 Run every quickstart validation step V1–V6 end-to-end from a clean tree (`make clean` first) and record observations against spec SC-001..SC-004
- [X] T042 Final review: confirm all FR-001..FR-006 and SC-001..SC-004 map to a passing check; run `make check-boundary` + `make test` one last time as the merge gate

**Checkpoint**: Feature complete; ready for M2.

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: No dependencies — start immediately
- **Foundational (Phase 2)**: Depends on Setup — BLOCKS all user stories
- **US1 (Phase 3)**: Depends on Foundational
- **US2 (Phase 4)**: Depends on US1 (needs the host `test` target and harness to run its suites)
- **US3 (Phase 5)**: Depends on Foundational for `make all` restructure; integration (T033/T034) additionally needs US2's sim API. T030 spike + T031/T032 platform scaffolding can start as soon as Phase 2 is done.
- **Polish (Phase 6)**: Depends on all desired stories being complete

### User Story Dependencies

| Story | Starts after | Blocks |
|---|---|---|
| US1 (host harness) | Phase 2 | US2, US3 integration |
| US2 (EGM core) | US1 | US3 integration (T033/T034) |
| US3 (Wii cube) | Phase 2 (spike), US2 (integration) | Polish |

### Within Each User Story

- Tests written and failing (or unlinked) BEFORE the implementation they cover
- Headers/structs before the TUs that consume them
- US3: spike (T030) before full loop (T033); platform layer (T031/T032) before integration (T033/T034)

### Parallel Opportunities

- T020 and T021 (both new test files) can run in parallel
- T022, T023 (independent core headers) can run in parallel once T020/T021 define the expected API
- T030, T031, T032 (spike + two platform files) can run in parallel after Phase 2
- T002/T003/T004 all touch `Makefile` → MUST be sequential (same file)
- T010 (smoke test) is parallel-safe only with doc tasks; anything linking it depends on T012

---

## Parallel Example: User Story 2

```bash
# After US1 checkpoint, launch test authors together:
Task: "Create tests/test_egm_state.c (T020)"
Task: "Create tests/test_determinism.c (T021)"

# Once tests fix the API, launch core implementations together:
Task: "Create balance_config.h + elephant_state (T022)"
Task: "Create goldfish_ctx.h/.c (T023)"
```

## Parallel Example: User Story 3

```bash
# After Phase 2 checkpoint (Makefile restructured), launch together:
Task: "GRRLIB 3D spike on hardware (T030)"
Task: "Create platform_input.c (T031)"
Task: "Create platform_render.c (T032)"

# Then sequentially: T033 (loop) → T034 (integration) → T035 (hardware gate) → T036 (regression)
```

---

## Implementation Strategy

### MVP First (US1 + US2 Only)

1. Complete Phase 1: Setup (T001)
2. Complete Phase 2: Foundational (T002–T005)
3. Complete Phase 3: US1 (T010–T013)
4. Complete Phase 4: US2 (T020–T025)
5. **STOP and VALIDATE**: `env -u DEVKITPPC make test` + `make check-boundary` both exit 0 — the entire M1 value proposition (host-testable deterministic core) is proven without touching hardware
6. Deploy/demo: show green host test output as the "engine skeleton works" evidence

### Incremental Delivery

1. Setup + Foundational → build system supports both targets
2. US1 → boundary provably enforced (MVP milestone A)
3. US2 → deterministic core verified on host (MVP milestone B = full host-side M1)
4. US3 → same core runs on Wii hardware (M1 complete)
5. Polish → quickstart fully walked, docs current

### Parallel Strategy

- One engineer: strict phase order, tests-first within each story
- Two engineers: Engineer A takes US2 core (T020–T025) after US1 lands; Engineer B takes US3 platform spike + layer (T030–T032) right after Phase 2; they converge at T033/T034

---

## Notes

- [P] tasks = different files, no dependencies on incomplete tasks
- [Story] label maps each task to its user story for traceability
- Commit after each task or logical group (phase boundaries are natural commit points)
- Stop at any checkpoint to validate the story independently
- Avoid: tasks that cross the core/platform boundary mid-edit, Makefile edits in parallel, core files including any devkitpro header (T013/T025/T036 guard this)