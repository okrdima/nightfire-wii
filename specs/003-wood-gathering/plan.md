# Implementation Plan: M3 — Wood Gathering (lane: seeded prop scattering)

**Branch**: `003-wood-gathering` (lane branch `feat/m3-scatter`) | **Date**: 2026-12-19 | **Spec**: [spec.md](./spec.md)

> **Post-merge status (master, 2026-12-20):** US1 was merged from the lane and
> then completed on `master` with US2 (pickup/carry/stoke), US3 (sparks), and
> the FR-016 fold into `BalanceConfig`. The lane-constraint deviations below
> are historical; see the "Post-merge completion" section at the end.

**Input**: Feature specification from `specs/003-wood-gathering/spec.md`

## Summary

This lane delivers **User Story 1 — Seeded wood scattering** (FR-015, FR-016
(intent), FR-020/FR-021 for the scatter slice): a pure, deterministic core
module that fills `ElephantState.static_props[MAX_PROPS]` from
`ElephantState.world_seed` at session start.

Technical approach (from [research.md](./research.md)): **seeded rejection
sampling** on the existing `CoreRng` (xorshift32, splitmix-scrambled seed).
For each prop, candidate positions are drawn uniformly from the 60×60
clearing and accepted only when outside the campfire exclusion disc at
`(0,0)` and at least `min_spacing` from every already-placed prop; each prop
gets a bounded attempt budget, and generation stops at `MAX_PROPS` capacity.
All tunables (prop count, spacing, exclusion radius, kind mix, attempt
budget) live in a frozen `ScatterConfig` table with a `scatter_config_default()`
pure accessor — the generation logic itself contains no magic literals.

**Deferred scope (reported deviation)**: User Story 2 (carry/stoke loop) and
User Story 3 (spark burst feedback) are **not implemented in this lane**.
Wiring them requires editing `src/core/sim.c`, `src/core/goldfish_ctx.h`,
`src/platform/main.c`, and `tests/test_main.c` — all read-only for this lane
per the lane hard rules — and no sanctioned carry-count field can be added to
either state struct. Scattering is the spec's own stated prerequisite for
those stories ("scattering must exist and be deterministic before the
carry/stoke loop can be built or tested"), so the deferral is sequenced, not
blocked. FR-016's literal "from `BalanceConfig`" is likewise unattainable
(`balance_config.h` is read-only and lacks scatter fields); the frozen
`ScatterConfig` table preserves its intent (single source of truth, no
hard-coded literals in generation logic) and can be folded into
`BalanceConfig` by a later lane once that file is editable.

## Technical Context

**Language/Version**: C11 (core and tests). Target compiler `devkitPPC` gcc
(powerpc-eabi, GEKKO) — unchanged build; host compiler native macOS `clang`
with `-std=c11 -Wall -Wextra -Werror -ffp-contract=off`.

**Primary Dependencies**: None new. The scatter module uses only in-tree
`src/core/rng.h` (`CoreRng`), `core_types.h`, and `elephant_state.h`
(`StaticProp`, `ElephantState`, `MAX_PROPS`). No platform code is touched.

**Storage**: N/A. `static_props` stays in RAM; persistence is M5.

**Testing**: Existing zero-dependency harness (`tests/`, `make test`).
`tests/test_main.c` is read-only in this lane, so new tests are appended as
sections to the two existing suites they belong to: rule/shape tests in
`tests/test_egm_state.c`, bit-identity/seed tests in
`tests/test_determinism.c`. No new suite registration is required and the
M1 suites stay green unchanged.

**Target Platform**: Nintendo Wii (Homebrew Channel / Dolphin) via the
existing `.dol` build — the new core file is picked up automatically by the
Makefile `src/core` wildcard. Host: macOS clang test binary.

**Project Type**: Single game binary (`build/nightfire_wii.dol`) + host test
executable (`build/host/nightfire_host_tests`). Monorepo: `src/core/`
hardware-free, `src/platform/` Wii I/O (untouched here), `tests/` host.

**Performance Goals**: Scatter runs **once at session start**, never per
tick: worst case 32 props × 32 attempts × ≤32 pairwise checks ≈ 0.3 M float
ops — a few milliseconds on the Wii CPU, once, outside the frame loop. Per-tick
budget impact: zero. 60 fps target unaffected (SC-012's frame-rate clause is
a US3 concern, deferred).

**Constraints**: No heap in core; no `gccore.h`/`wiiuse`/`grrlib` in core; no
`rand`/`time`/wall-clock in core (seeded `CoreRng` only); fixed-size arrays
only; bit-identical output for identical `(world_seed, cfg, half_size)`;
writes clamped to `MAX_PROPS` (capacity edge case, spec §Edge Cases).

**Scale/Scope**: ~110 LOC new core (`prop_scatter.h/.c`), ~260 LOC appended
tests (13 new test cases across two existing suites), 0 LOC platform, 0 LOC
build system. Two new files; no new dependencies, assets, or targets.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

Evaluated against Constitution v1.0.1 (`.specify/memory/constitution.md`):

| # | Principle / Gate | Status | How the plan satisfies it |
|---|------------------|--------|---------------------------|
| I | Elephant-Goldfish Separation (NON-NEGOTIABLE) | ✅ PASS | Scatter writes **only** `ElephantState.static_props`, and only through the pure functions `prop_scatter_generate()` / `prop_scatter_apply()` (deterministic functions of `world_seed` + config). `ScatterConfig` is a frozen table returned by value — stack-local, never stored in either state, never persisted. No Goldfish field is written. |
| II | Host-Testable Core Boundary (NON-NEGOTIABLE) | ✅ PASS | New module lives in `src/core/` with zero hardware headers (includes only `core_types.h`, `elephant_state.h`, `rng.h`, `<stdbool.h>`). `make test` compiles it with native clang; `make check-boundary` guards (no hardware headers, no heap, no `rand`/`time`) stay green. |
| III | Deterministic 60 Hz Simulation | ✅ PASS | Layout is a pure function of `(world_seed, ScatterConfig, world_half_size)` via `CoreRng` (splitmix-scrambled, seed 0 valid); squared-distance comparisons only (no `sqrtf` divergence risk); full-array deterministic initialization — no uninitialized memory. Bit-identity is asserted by host tests, including a 100-generation loop (SC-009). |
| IV | Hardware I/O Isolation | ✅ PASS | No platform file is touched. The future wiring point (one `prop_scatter_apply()` call after `elephant_state_init()` at session start) is documented in `contracts/platform-interface.md` for the follow-up lane; core never calls platform code. |
| V | Milestone-Scoped Delivery | ✅ PASS (scoped) | Lane scope is exactly US1/FR-015–016 plus the scatter slice of FR-020–021. US2/US3 are explicitly deferred (read-only wiring files, see Summary) — M3 completes when a follow-up lane lands them; this increment builds, passes host tests, and regresses no M1 acceptance scenario (existing suites untouched). |

**Result: PASS — no violations.** No constitution amendments required.

## Spec Deviations & Deferred Scope (lane constraints)

| Item | Spec text | Lane constraint | Resolution |
|------|-----------|-----------------|------------|
| FR-016 tunables source | "Prop count, minimum spacing, and the campfire exclusion radius MUST come from `BalanceConfig`" | `src/core/balance_config.h` is read-only; it has no scatter fields | Frozen `ScatterConfig` table in `prop_scatter.h` with `scatter_config_default()`; generation logic reads only config values + `balance.world_half_size` — no hard-coded literals in the algorithm (FR-016 intent preserved). Fold into `BalanceConfig` in a later lane. |
| US2 carry/stoke (FR-017–018) | Pickup/carry/stoke transitions | Wiring requires `sim.c` (read-only); no carry-count field can be added to `ElephantState`/`GoldfishContext` (headers read-only) | Deferred to a follow-up lane; scatter (this lane) is the spec's stated prerequisite. |
| US3 spark burst (FR-019) | Stoke emits sparks | Depends on US2; `goldfish_ctx.h`/`sim.c` read-only | Deferred to a follow-up lane. |
| FR-021 non-scatter tests | Carry-limit, stoke-clamp, spark-wrap, transient-isolation tests | Depend on US2/US3 | The seeded-determinism portion of FR-021 is delivered here; the rest lands with US2/US3. |

## Project Structure

### Documentation (this feature)

```text
specs/003-wood-gathering/
├── plan.md              # This file
├── research.md          # Phase 0 output
├── data-model.md        # Phase 1 output
├── quickstart.md        # Phase 1 output
├── contracts/
│   ├── core-api.md           # prop_scatter.h surface + determinism guarantee
│   └── platform-interface.md # deferred session-start wiring point
└── tasks.md             # Phase 2 output (/speckit-tasks — NOT created here)
```

### Source Code (repository root)

```text
Makefile                 # unchanged (wildcards already cover new core files)

src/
├── core/                          # Hardware-free, host-testable (Constitution II)
│   ├── prop_scatter.h/.c          # NEW: ScatterConfig table + pure generate/apply
│   ├── balance_config.h           # unchanged (read-only lane)
│   ├── elephant_state.h/.c        # unchanged (header read-only; .c untouched)
│   ├── goldfish_ctx.h/.c          # unchanged
│   ├── sim.h/.c                   # unchanged
│   ├── core_types.h               # unchanged
│   └── rng.h/.c                   # unchanged (first gameplay consumer: scatter)
└── platform/                      # untouched in this lane (Constitution IV)
    ├── main.c                     # unchanged (read-only lane)
    ├── platform_input.h/.c        # unchanged
    └── platform_render.h/.c       # unchanged

tests/
├── test_harness.h                 # unchanged
├── test_main.c                    # unchanged (read-only lane; suites unchanged)
├── test_egm_state.c               # EXTENDED: "prop scattering" section (rules/shape)
├── test_determinism.c             # EXTENDED: scatter determinism + SC-009 100-run loop
├── test_boundary_smoke.c          # unchanged
└── test_prop_scatter.c            # NOT created: suite registration is impossible
                                   # without editing test_main.c (read-only)
```

**Structure Decision**: Single-project layout (Option 1), unchanged from M1/M2.
Scatter is a standalone core module (`prop_scatter`) rather than a growth of
`elephant_state.c`, so the pure generator is independently testable and the
read-only lane boundary around `elephant_state.h` is respected. Tests append
to the two existing suites whose charters they match (EGM state rules →
`test_egm_state.c`; bit-identity → `test_determinism.c`) because suite
registration in `test_main.c` is forbidden in this lane.

## Complexity Tracking

> **Fill ONLY if Constitution Check has violations that must be justified**

No violations — section intentionally empty. The FR-016 tunables-source
deviation is a spec-constraint conflict (not a constitution violation) and is
tracked in the table above.


---

## Post-merge completion (master, 2026-12-20)

| Deferred item | Resolution on `master` |
|---|---|
| FR-016 tunables source | Folded into `BalanceConfig`; `ScatterConfig` removed. `prop_scatter_generate()` takes `const BalanceConfig *`; `prop_scatter_apply()` reads `es->balance`. |
| US2 pickup/carry/stoke (FR-017/018) | `src/core/wood_gathering.h/.c`: nearest-prop pickup with inclusive range, carry cap `min(carry_limit, MAX_CARRIED)` enforced in transitions, branch +15 / log +30 stoke clamped at 100, A-button context action wired in `sim_tick`, carry movement penalty. Carry stack lives in `GoldfishContext` (`carried_kinds[MAX_CARRIED]`, `carried_count`). |
| US3 sparks (FR-019) | `src/core/spark.h/.c`: deterministic burst + update into `sparks` ring pool; count/lifetimes/speed/gravity from `BalanceConfig`; emission writes Goldfish only. |
| FR-021 non-scatter tests | `tests/test_wood_gathering.c` (19 tests) registered in `tests/test_main.c`, including SC-010 scripted survival and SC-011 10,000-action carry-cap fuzz. |
| Platform rendering | Props and sparks drawn as low-poly cubes in 3D; carried `C/L` HUD line bottom-left. |
