# Phase 0 Research: M3 — Seeded Prop Scattering

**Feature**: `003-wood-gathering` (lane: `feat/m3-scatter`) | **Date**: 2026-12-19
**Inputs**: [spec.md](./spec.md), [plan.md](./plan.md), Constitution v1.0.1,
M1 research (`specs/001-engine-skeleton/research.md` D3/D8), PRD §2–3.

All "NEEDS CLARIFICATION"-class unknowns from the plan's Technical Context are
resolved below. Lane hard rules (read-only files) are treated as fixed
constraints; conflicts with spec text are recorded as deviations, not
re-litigated.

## D1. Scatter algorithm: seeded rejection sampling

**Decision**: Bounded rejection sampling on `CoreRng`: for each desired prop,
draw candidate `(x, z)` uniformly from `[-half, +half)²`; reject candidates
inside the campfire exclusion disc or closer than `min_spacing` to any
placed prop; accept after the first pass. Each prop gets
`max_attempts_per_prop` draws-pairs; if the budget is exhausted, generation
stops and the function returns the count placed so far (≤ `MAX_PROPS`).

**Rationale**: The spec only requires determinism, clearing containment,
exclusion, spacing, and a count rule — not blue-noise quality. Rejection
sampling is ~40 LOC, trivially deterministic (output = f(seed, call order)),
and with the frozen defaults (32 props, spacing 2.0, exclusion 4.0 in a
3600-unit² clearing) the acceptance rate is high, so the attempt budget is
almost never exhausted. Squared-distance comparisons avoid `sqrtf` entirely.

**Alternatives considered**:
- *Bridson Poisson-disk*: stronger spacing guarantee and optimal density, but
  needs a grid + hash and ~3× the code for a 32-prop layout; the spec's
  spacing rule is a lower bound, not a distribution requirement. Rejected as
  over-engineered for M3 scale.
- *Deterministic lattice/spiral (seed only rotates/offsets)*: no RNG needed,
  but acceptance scenario 2 requires different seeds to produce different
  layouts; a lattice would need seed-dependent perturbation anyway. Rejected.
- *Unbounded retry until success*: guarantees the full count but has no
  worst-case bound (pathological configs could spin). Violates the bounded
  frame-start budget. Rejected in favor of the attempt budget + early stop.

## D2. Tunables source: frozen `ScatterConfig` table (FR-016 deviation)

**Decision**: A new `ScatterConfig` struct + `scatter_config_default()` in
`src/core/prop_scatter.h`, mirroring the `BalanceConfig` pattern (frozen
values, pure by-value accessor). `prop_scatter_generate()` reads **only**
config values and the `world_half_size` passed in (from
`ElephantState.balance`); no literals in the algorithm.

**Rationale**: FR-016 demands count/spacing/exclusion come from
`BalanceConfig`, but `src/core/balance_config.h` is read-only in this lane
and has no scatter fields. A sibling frozen table preserves the requirement's
intent (single source of truth, tunable in one place, no magic numbers in
logic) and keeps the door open to fold the fields into `BalanceConfig` in a
later lane without touching call sites (the generator already takes
`const ScatterConfig *`).

**Alternatives considered**:
- *`#define` constants in `prop_scatter.h`*: simpler, but scattered macros
  are harder to pass to tests than a struct (tests need custom configs for
  capacity/kind-extreme cases) and diverge from the `balance_config_default()`
  house style. Rejected.
- *Derive values from existing `BalanceConfig` fields* (e.g. count from
  `MAX_PROPS`): no existing field semantically matches prop count, spacing,
  or exclusion radius; overloading `world_half_size`-derived quantities would
  invent false coupling. Rejected.

## D3. API shape: pure generator + thin session-start applier

**Decision**:
```c
u32  prop_scatter_generate(StaticProp out[MAX_PROPS], u32 world_seed,
                           const ScatterConfig *cfg, f32 world_half_size);
void prop_scatter_apply(ElephantState *es);
```
`prop_scatter_generate` is pure w.r.t. its inputs: it fully initializes
`out[0..MAX_PROPS)` (deterministic zero-fill, then placement) and writes
nothing else. `prop_scatter_apply` is the Constitution-I-sanctioned session
entry: it calls the generator with `es->world_seed`,
`scatter_config_default()`, and `es->balance.world_half_size`, writing **only**
`es->static_props`. It returns void; the count is observable via the
`active` flags.

**Rationale**: Splitting the pure core from the state-writing applier keeps
the "writes `static_props` only via a pure function" rule literally true and
lets tests exercise custom configs without touching `ElephantState`. Full
zero-fill first makes the output independent of prior array contents
(idempotent re-scatter, no stale props beyond the count).

**Alternatives considered**:
- *Single function `void prop_scatter_apply(ElephantState*)` only*: fewer
  APIs, but custom-config testing would require mutating `ElephantState`
  copies, and the capacity/kind-extreme tests would pollute the frozen table.
  Rejected.
- *Return the count from `apply()`*: harmless but redundant (count = number
  of `active` props); kept void to minimize the surface. Rejected for
  simplicity.

## D4. Frozen default values

**Decision** (single source of tunables; pinned by a host test):

| Field | Value | Notes |
|---|---|---|
| `prop_count` | 32 | Half of `MAX_PROPS`; M1 research D3: "far fewer than 64" suffices for M1–M3 density; 32 props on a 60×60 clearing ≈ 1 per 112 u² — visible, gatherable, not cluttered |
| `min_spacing` | 2.0 | Props read as distinct wood piles at branch scale (~0.5 u); 2.0 u keeps pick-up neighborhoods disjoint |
| `exclusion_radius` | 4.0 | Campfire at `(0,0)`; keeps the fire + its (M2, deferred) light footprint clear so props never visually intersect the fire |
| `log_fraction` | 0.25 | ~1 log (kind 1) per 4 props; PRD distinguishes branches/logs; extremes 0.0/1.0 are test-pinned |
| `max_attempts_per_prop` | 32 | With defaults, per-candidate acceptance ≈ 0.97; 32 attempts make budget exhaustion effectively impossible for valid configs while keeping the worst case bounded |

**Rationale**: PRD fixes the clearing (60×60), campfire position
(`(0,0,0)`), and kind semantics (branch/log) but no densities; M1 research D3
delegates array sizing to the plan. Values above are the smallest round
numbers that satisfy every acceptance scenario with margin; all are tunable
in one frozen table.

**Alternatives considered**: *Count = `MAX_PROPS` (64)*: doubles session-start
cost and clutter without gameplay need; the spec's capacity edge case then
could never trigger. Rejected. *Spacing 1.0*: lets props cluster visually at
pick-up range boundaries, complicating the (deferred) nearest-prop pickup.
Rejected.

## D5. `kind` assignment: seeded per-prop draw

**Decision**: Each accepted prop draws one `core_rng_next_f32()`;
`kind = (draw < cfg->log_fraction) ? 1 : 0` (0 = branch, 1 = log — the
`StaticProp` comment's M3 semantics). `active = 1` for every placed prop.
The kind draw happens **after** acceptance, so rejected attempts never
consume kind draws — the draw sequence depends only on the acceptance
sequence.

**Rationale**: `elephant_state.h` declares kind semantics for M3; leaving
all-zero would keep M1 placeholders in an M3 feature. A config-driven
fraction is deterministic, testable at the extremes (0.0 → all branches,
1.0 → all logs), and leaves the mix tunable without code changes.

**Alternatives considered**: *Alternate kinds by index* (`kind = i % 4`):
deterministic but seed-independent — two seeds would share kind patterns,
weakening the "layouts differ" acceptance signal. Rejected.

## D6. Boundary & capacity semantics (pinned by tests)

**Decision**:
- Position draws map `[0,1) → [-half, +half)`: `x = (u × 2 − 1) × half`.
  Bounds invariant: `|x|, |z| ≤ half` (60×60 clearing, PRD §2).
- Exclusion test: reject iff `x² + z² < exclusion_radius²` — a prop exactly
  on the boundary (distance == radius) is **allowed** (boundary-inclusive).
- Spacing test: reject iff `dist² < min_spacing²` — pairs exactly at
  `min_spacing` are **allowed**.
- Capacity: `want = min(cfg->prop_count, MAX_PROPS)`; the generator can never
  write `out[MAX_PROPS]` or beyond (spec edge case: "Generation stops at
  capacity").
- `cfg->prop_count == 0` or exhausted attempt budget ⇒ early stop; the
  zero-filled tail stays zeroed (`active == 0`).

**Rationale**: One comparison rule per geometry check (spec §Edge Cases
demands a single pinned rule); boundary-inclusive matches "outside the
exclusion radius" read as "not strictly inside". Squared comparisons are
exact under the host's `-ffp-contract=off`, so tests can assert the same
expressions bit-exactly.

**Alternatives considered**: *Strict inequality (boundary rejected)*: makes
the "exactly on the boundary" case unreachable to assert constructively with
random draws; inclusive keeps the rule simple and testable via the invariant
`dist² ≥ r²` on every placed prop. Rejected.

## D7. Test placement under a read-only `test_main.c`

**Decision**: Append two new sections to existing suites — rule/shape/config
tests to `tests/test_egm_state.c` (charter: EGM state structure, constants,
`CoreRng`), determinism tests to `tests/test_determinism.c` (charter:
bit-identity, SC-003). No new test file, no new suite entry point.

**Rationale**: The Makefile wildcards `tests/*.c`, so a new file would
compile and link, but `main()` in the read-only `test_main.c` calls only the
three registered suites — a new suite would be dead code that silently never
runs. Appending to the existing suites keeps registration intact, matches
each test's charter, and follows the M2 plan's "register suites in
test_main.c" convention as closely as the lane constraints allow.

**Alternatives considered**:
- *New `tests/test_prop_scatter.c` with a `__attribute__((constructor))`
  self-run*: works under clang but breaks the explicit-registration pattern,
  prints before the runner's header, and is a GNU extension in a `-std=c11`
  build. Rejected as fragile.
- *Ask to lift the `test_main.c` read-only rule*: unnecessary — the two
  target suites' charters genuinely cover scatter tests. Rejected.

## D8. Float determinism mechanics

**Decision**: All geometry uses squared distances (no `sqrtf`); position
mapping uses two multiplies and one subtract per axis; the RNG's
`core_rng_next_f32()` (24-bit mantissa, exact scaling) is the only float
source; host builds keep `-ffp-contract=off` (already set in the Makefile);
the output array is fully initialized before any draw. Bit-identity between
two same-seed generations is asserted with `memcmp` (SC-009's 100-run loop
compares every generation against the first).

**Rationale**: M1 research D8 established xorshift32 + ordered floats as the
determinism mechanism and explicitly anticipated scatter as its first
consumer; squared-distance comparisons remove the last transcendental from
the path, so host/Wii divergence risk reduces to IEEE-exact op ordering,
which is fixed in source.

**Alternatives considered**: *Fixed-point integer positions*: strongest
cross-toolchain guarantee, but M1 D8 already rejected fixed-point as
over-engineering for this project's float-tolerated balance semantics;
positions are display-only until M5 persistence. Rejected (consistency with
D8).

## Resolved unknowns from Technical Context

| Plan unknown | Resolution |
|---|---|
| Scatter algorithm choice | D1 (bounded rejection sampling) |
| Where tunables live given read-only `balance_config.h` | D2 (frozen `ScatterConfig`; FR-016 deviation recorded) |
| Default densities/count | D4 (32 / 2.0 / 4.0 / 0.25 / 32) |
| `kind`/`active` semantics for M3 | D5 (seeded log mix; `active = 1`) |
| Boundary + capacity rules | D6 (boundary-inclusive; clamp at `MAX_PROPS`) |
| How new tests run without touching `test_main.c` | D7 (append to existing suites) |
| Float determinism budget | D8 (squared distances, ordered ops, `memcmp` assertions) |


---

## Post-merge resolution on `master` (2026-12-20)

The lane constraints (read-only `balance_config.h`, `sim.c`, `goldfish_ctx.h`,
`platform/main.c`) were lifted after the US1 merge. The follow-up on `master`
completed the spec and resolved the recorded deviations:

- **D2/FR-016 resolved:** `ScatterConfig`/`scatter_config_default()` were
  removed; `prop_count`, `prop_min_spacing`, `prop_exclusion_radius`,
  `prop_log_fraction`, and `prop_max_attempts` now live in `BalanceConfig`
  (`balance_config_default()`), and `prop_scatter_generate()` takes
  `const BalanceConfig *`. Defaults are unchanged (32 / 2.0 / 4.0 / 0.25 / 32),
  so the US1 layout is bit-identical.
- **US2 (FR-017/018) implemented:** `src/core/wood_gathering.h/.c` provides
  `wood_pickup`, `wood_stoke`, `wood_handle_interact`, `wood_near_campfire`.
  Carry state (`carried_kinds[MAX_CARRIED]`, `carried_count`) lives in
  `GoldfishContext` (transient, zeroed by `goldfish_ctx_init`). A-button
  (`SIM_BUTTON_INTERACT = 0x0008`, mirrors `WPAD_BUTTON_A`) is
  context-sensitive: stoke when near the campfire with carried wood, otherwise
  pickup nearest prop.
- **D9 (US2 boundaries/rules, pinned by tests):** pickup and stoke ranges are
  inclusive (`dist² <= range²`); pickup picks the nearest active prop, lowest
  index wins ties; carry limit is enforced at the transition
  (`min(carry_limit, MAX_CARRIED)`); stoke fuel rule is kind-based —
  branch (kind 0) → `stoke_min` (+15), log (kind 1) → `stoke_max` (+30) —
  clamped to `[fuel_min, fuel_max]` with excess discarded; stoke consumes one
  carried prop (LIFO); carrying wood multiplies move speed by
  `1 - carry_slow_per_prop * carried_count` (floor 0.1).
- **US3 (FR-019) implemented:** `src/core/spark.h/.c` provides
  `spark_emit_burst` / `spark_update` / `spark_active_count`; emission uses a
  function-local `CoreRng` seeded from `(tick_index, spark_head)` so no RNG
  state is stored in Goldfish and fresh sessions are identical. Burst count
  (16) and lifetimes (0.25–0.60 s) plus speed/gravity/spawn shape come from
  `BalanceConfig`; the ring pool overwrites oldest slots modulo `MAX_PARTICLES`.
- **D10 (platform):** `platform_render.c` draws active props as brown cubes
  (branch vs log size/colour) and active sparks as small warm cubes in 3D;
  HUD adds bottom-left carried text `C/L` via `hud_snapshot_build_gc()` while
  keeping the M2 `hud_snapshot_build()` signature intact.
