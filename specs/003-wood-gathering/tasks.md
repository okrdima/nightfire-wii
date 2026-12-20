# Tasks: M3 — Wood Gathering (lane: seeded prop scattering)

**Input**: Design documents from `specs/003-wood-gathering/`

**Prerequisites**: plan.md (required), spec.md (required for user stories),
research.md, data-model.md, contracts/, quickstart.md

**Tests**: Required — spec FR-021 and SC-009 explicitly demand a host test
suite (determinism, bounds/exclusion/spacing/count rules).

**Organization**: This lane delivers **User Story 1 only** (seeded wood
scattering). User Stories 2 (carry/stoke) and 3 (spark feedback) are
**deferred to follow-up lanes**: their wiring requires read-only files
(`src/core/sim.c`, `src/core/goldfish_ctx.h`, `src/platform/main.c`,
`tests/test_main.c`) and no sanctioned carry-count field exists to add to
either state struct. See plan.md §Spec Deviations.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies)
- **[Story]**: Which user story this task belongs to (US1)
- Include exact file paths in descriptions

## Path Conventions

- **Single project**: `src/`, `tests/` at repository root (unchanged from M1/M2)
- Hardware-free core: `src/core/`; host tests: `tests/`

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Confirm the M1 baseline is green before adding anything; no
project initialization is needed (Makefile and harness exist and are read-only
in this lane).

- [x] T001 Run `env -u DEVKITPPC -u DEVKITPRO make test` and `make check-boundary` from the repo root to record the green M1 baseline (existing suites: boundary smoke, egm state, determinism)

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: The public header both the tests and the implementation depend on.

**⚠️ CRITICAL**: No user story work can begin until this phase is complete

- [x] T002 Create `src/core/prop_scatter.h` declaring `ScatterConfig` (`prop_count`, `min_spacing`, `exclusion_radius`, `log_fraction`, `max_attempts_per_prop`), `ScatterConfig scatter_config_default(void)`, `u32 prop_scatter_generate(StaticProp out[MAX_PROPS], u32 world_seed, const ScatterConfig *cfg, f32 world_half_size)`, and `void prop_scatter_apply(ElephantState *es)` exactly per `contracts/core-api.md`; include only `core_types.h` and `elephant_state.h`

**Checkpoint**: Header compiles under the host include paths; core stays hardware-free.

---

## Phase 3: User Story 1 - Seeded wood scattering (Priority: P1) 🎯 MVP

**Goal**: `prop_scatter_apply(&es)` fills `es->static_props[MAX_PROPS]` with a
deterministic layout derived from `es->world_seed`: positions inside the
60×60 clearing, outside the campfire exclusion disc, pairwise spaced by
`min_spacing`, count from config clamped to `MAX_PROPS`.

**Independent Test**: Host suites (determinism + egm_state) generate the
layout for a fixed seed twice and assert bit-identical `static_props`, then
assert bounds, exclusion, spacing, count, capacity, kind/active flags, and
`apply()` purity.

### Tests for User Story 1 ⚠️

> **NOTE: Write these tests FIRST, ensure they FAIL before implementation**
> (with T002 done and `prop_scatter.c` absent, the host build fails at link
> time on the three undefined scatter symbols — the required red state).
> `tests/test_main.c` is read-only in this lane, so tests are appended to the
> two existing suites whose charters they match; no new suite registration.

- [x] T003 [P] [US1] Append the "prop scattering (M3)" section to `tests/test_egm_state.c` with 9 tests — `test_scatter_config_defaults_frozen` (defaults 32 / 2.0f / 4.0f / 0.25f / 32 + validation invariants `min_spacing > 0`, `exclusion_radius >= 0`, `log_fraction ∈ [0,1]`, `prop_count <= MAX_PROPS`), `test_scatter_positions_inside_clearing_outside_exclusion` (`|x|,|z| <= world_half_size`; `x²+z² >= exclusion_radius²` boundary-inclusive), `test_scatter_minimum_spacing_holds` (all pairs `dx²+dz² >= min_spacing²`), `test_scatter_count_and_flags` (placed == 32; `active == 1`; `kind ∈ {0,1}`), `test_scatter_capacity_clamped_no_overflow` (`prop_count = MAX_PROPS + 10` returns 64; canary guard after array unchanged), `test_scatter_tail_zeroed_below_count` (`prop_count = 5`; tail slots all-zero with `active == 0`), `test_scatter_kind_fractions_extremes` (`log_fraction` 0.0 → all kind 0; 1.0 → all kind 1), `test_scatter_apply_pure_and_idempotent` (only `static_props` changes — every other `ElephantState` field bit-unchanged; second `apply()` bit-identical), `test_scatter_custom_config_deterministic` (custom cfg generated twice → `memcmp` identical); register all 9 via `RUN_TEST(...)` in `nf_suite_egm_state_run`
- [x] T004 [P] [US1] Append the scatter determinism section to `tests/test_determinism.c` with 4 tests — `test_scatter_same_seed_bit_identical` (two `ElephantState`s, same seed, `prop_scatter_apply` both, `memcmp` on `static_props`), `test_scatter_100_runs_bit_identical` (SC-009: 100 generations of one seed via `prop_scatter_generate`, every output `memcmp`-identical to the first), `test_scatter_distinct_seeds_differ` (seeds `0`, `UINT32_MAX`, `0x12345678` produce pairwise different `static_props`), `test_scatter_seed_edge_cases_non_degenerate` (seeds `0` and `UINT32_MAX` place the full default 32 props); register all 4 via `RUN_TEST(...)` in `nf_suite_determinism_run`

### Implementation for User Story 1

- [x] T005 [US1] Implement `src/core/prop_scatter.c` per data-model §5 and `contracts/core-api.md`: `scatter_config_default()` returns the frozen table (32u / 2.0f / 4.0f / 0.25f / 32u); `prop_scatter_generate()` zero-fills `out[0..MAX_PROPS)` then rejection-samples `min(cfg->prop_count, MAX_PROPS)` props using `CoreRng` seeded via `core_rng_seed(&rng, world_seed)` — per attempt draw `x = (next_f32*2-1)*half`, `z = (next_f32*2-1)*half`, reject iff `x²+z² < exclusion_radius²` or any placed pair `dx²+dz² < min_spacing²`, stop on attempt-budget exhaustion, assign `kind = (next_f32 < log_fraction) ? 1u : 0u` and `active = 1u` on acceptance, return placed count (≤ `MAX_PROPS`); `prop_scatter_apply()` calls the generator with `es->world_seed`, default cfg, and `es->balance.world_half_size`, writing only `es->static_props`
- [x] T006 [US1] Run `env -u DEVKITPPC -u DEVKITPRO make test` — all M1 tests plus the 13 new scatter tests pass; fix any failures in the scatter module/tests only (do not edit read-only files)

**Checkpoint**: User Story 1 fully functional and independently testable on the host (`make test` green with all new scatter tests passing).

---

## Phase 4: Polish & Cross-Cutting Concerns

**Purpose**: Boundary gates, console-build regression, and lane hand-off.

- [x] T007 [P] Run `make check-boundary` — all 3 guards pass (no hardware headers in core, no heap, no `rand`/`time` in core); fix any violation in `src/core/prop_scatter.*` only
- [x] T008 [P] Run `make all` — the Wii `.dol` still cross-compiles with devkitPPC (the Makefile wildcard picks up `src/core/prop_scatter.c`); confirm `build/nightfire_wii.dol` exists
- [x] T009 Run quickstart.md V1–V6 checks (`env -u DEVKITPPC -u DEVKITPRO make test`, `make check-boundary`, scatter test name greps, EGM writer-map grep on `src/core/prop_scatter.c`), tick completed tasks in `specs/003-wood-gathering/tasks.md`, update `PROGRESS.md`, and commit everything on `feat/m3-scatter` with a message referencing M3 scatter + deviations

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: no dependencies
- **Foundational (Phase 2)**: after T001; T002 blocks T003/T004/T005
- **User Story 1 (Phase 3)**: T003 and T004 (parallel, different files) after T002; T005 after T002 (and is verified red by T003/T004 first); T006 after T003, T004, T005
- **Polish (Phase 4)**: T007 and T008 (parallel) after T006; T009 after T007 and T008

### User Story Dependencies

- **US1 (P1)**: the only in-scope story; no dependencies on other stories
- **US2 (P1) / US3 (P2)**: deferred to follow-up lanes (see top note); US1 is
  their stated prerequisite, so the follow-up lanes build on T002–T006

### Within User Story 1

- Tests first (T003, T004) must fail before implementation (T005) — link-time
  red on undefined `scatter_config_default` / `prop_scatter_generate` /
  `prop_scatter_apply`
- Implementation (T005) before full verification (T006)

### Parallel Opportunities

- T003 and T004 touch different test files and can be written together
- T007 and T008 are independent after T006

---

## Parallel Example: User Story 1

```bash
# After T002 (header exists), write both test additions together:
Task: "T003 Append 9 scatter rule/shape tests to tests/test_egm_state.c"
Task: "T004 Append 4 scatter determinism tests to tests/test_determinism.c"
# Then implement T005 (src/core/prop_scatter.c), run T006; then T007/T008 in parallel.
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Complete Phase 1: T001 baseline green
2. Complete Phase 2: T002 header
3. Complete Phase 3: T003/T004 tests (red) → T005 implementation → T006 green
4. **STOP and VALIDATE**: `env -u DEVKITPPC -u DEVKITPRO make test && make check-boundary`
5. Complete Phase 4: boundary guards, Wii build regression, quickstart sign-off, commit

### Incremental Delivery

1. T001–T002 → contract surface in place
2. T003–T006 → US1 delivered and host-verified (MVP)
3. T007–T009 → gates verified and lane committed; follow-up lanes can wire
   `prop_scatter_apply()` into `src/platform/main.c` (see
   `contracts/platform-interface.md`) and implement US2/US3

---

## Notes

- [P] tasks = different files, no dependencies
- Read-only lane files (never edit): `src/core/balance_config.h`,
  `src/core/elephant_state.h`, `src/core/goldfish_ctx.h`, `src/core/sim.c`,
  `src/platform/main.c`, `tests/test_main.c`, `Makefile`
- No new test file / suite registration: `test_main.c` is read-only, so
  scatter tests live in the existing `test_egm_state.c` and
  `test_determinism.c` suites (charter-matched)
- No hard-coded literals in generation logic: all tunables come from
  `ScatterConfig` / the `world_half_size` argument (FR-016 intent)
- Determinism: `CoreRng` only; squared-distance compares; zero-fill before
  placement; `memcmp` assertions
- Commit after T009 as one logical lane commit on `feat/m3-scatter`


---

## Phase 5: Post-merge completion on `master` (2026-12-20)

> Completed after the `feat/m3-scatter` US1 merge, when the lane's read-only
> files became editable on `master`. These tasks close US2, US3, and FR-016.

- [x] T010 Fold scatter tunables (`prop_count`, `prop_min_spacing`, `prop_exclusion_radius`, `prop_log_fraction`, `prop_max_attempts`) into `BalanceConfig`; change `prop_scatter_generate()` to take `const BalanceConfig *`; remove `ScatterConfig`/`scatter_config_default()`; keep US1 layout bit-identical (FR-016)
- [x] T011 Add M3 tunables to `BalanceConfig` defaults: `pickup_range=2.5`, `stoke_range=3.0`, `carry_slow_per_prop=0.10`, spark burst block (`spark_burst_count=16`, lifetimes 0.25/0.60, speed 1.5/4.0, gravity 9.0, spawn radius 0.35, spawn y 0.30)
- [x] T012 Extend `GoldfishContext` with transient carry stack (`MAX_CARRIED=8`, `carried_kinds[]`, `carried_count`), zeroed by `goldfish_ctx_init`; update layout pin to 5152
- [x] T013 Implement `src/core/wood_gathering.h/.c`: nearest-prop pickup (inclusive range), carry-cap rejection, kind-based stoke (+15 branch / +30 log, clamp 100), context-sensitive `wood_handle_interact`
- [x] T014 Implement `src/core/spark.h/.c`: deterministic burst (count/lifetimes from `BalanceConfig`), ring-pool wrap, gravity/lifetime update, Goldfish-only writes
- [x] T015 Wire M3 into `sim_tick`: carry speed penalty, spark update, A-button interact (`SIM_BUTTON_INTERACT = 0x0008` mirrors `WPAD_BUTTON_A`), same-tick light refresh after stoke
- [x] T016 Add HUD carried text (`hud_format_carried`, `hud_snapshot_build_gc`, `HUD_TEXT_CARRIED`) keeping M2 `hud_snapshot_build` signature
- [x] T017 Render active props (branch/log cubes), active sparks (warm cubes), and bottom-left `C/L` carried text in `platform_render.c`
- [x] T018 Add `tests/test_wood_gathering.c` (19 tests: US2/US3/FR-016/SC-010/SC-011/HUD) and register `nf_suite_wood_gathering_run` in `tests/test_main.c`; update M3 layout/config pins in `test_egm_state.c` and scatter tests to `BalanceConfig`
- [x] T019 Full gate: `env -u DEVKITPPC -u DEVKITPRO make test` (102 pass), `make check-boundary` (3/3), `make clean && make all` (0 warnings), Dolphin verification of props, carried HUD (`0/3` → `1/3` → `0/3`), and stoke spark burst
