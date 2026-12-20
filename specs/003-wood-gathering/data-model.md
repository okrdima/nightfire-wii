# Phase 1 Data Model: M3 — Seeded Prop Scattering

**Feature**: `003-wood-gathering` (lane: `feat/m3-scatter`) | **Date**: 2026-12-19
**Extends**: M1 data model (`specs/001-engine-skeleton/data-model.md` §2–§4, §11).
Decisions referenced as D1–D8 come from [research.md](./research.md).

## 1. EGM classification (Constitution I gate)

Every piece of state introduced or touched by this feature, classified
**before** implementation:

| State | Bucket | Justification |
|---|---|---|
| `ElephantState.static_props[MAX_PROPS]` | **Elephant** (pre-existing) | Persistent resource layout; written only by the pure scatter functions (§4) |
| `ScatterConfig` (new type) | **Neither** — frozen table, stack-local | Immutable tunables returned by value from `scatter_config_default()`; never stored in either state, never persisted (mirrors `BalanceConfig` treatment) |
| `CoreRng` instance inside the generator | **Neither** — function-local scratch | Lives on the stack of `prop_scatter_generate`; reseeded from `world_seed` on every call; no residue between calls |
| Placed prop count | **Neither** — return value | Observable persistently via `active` flags; the `u32` return is transient |

No Goldfish field is read or written by this feature. No new persistent
field is added to `ElephantState` (header is read-only in this lane).

## 2. `ScatterConfig` — frozen scatter tunables (new)

`src/core/prop_scatter.h`. Pattern-identical to `BalanceConfig` (D2): frozen
values, pure by-value accessor, validation invariants pinned by a host test.

| Field | Type | Default | Notes |
|---|---|---|---|
| `prop_count` | `u32` | 32 | Desired prop count; **clamped to `MAX_PROPS`** by the generator (D6). Must be ≥ 0 |
| `min_spacing` | `f32` | 2.0 | Minimum allowed distance between any two placed props (squared compare, D6) |
| `exclusion_radius` | `f32` | 4.0 | Keep-out disc around the campfire `(0,0)`; boundary-inclusive (D6) |
| `log_fraction` | `f32` | 0.25 | `P(kind == 1)` per accepted prop; extremes 0.0/1.0 are test-pinned (D5) |
| `max_attempts_per_prop` | `u32` | 32 | Rejection budget per prop; exhaustion stops generation (D1) |

**Validation invariants** (programming errors, asserted in tests, not runtime
states — same convention as M1 `BalanceConfig`):
`min_spacing > 0`; `exclusion_radius >= 0`; `log_fraction >= 0.0 && <= 1.0`;
`prop_count <= MAX_PROPS` for the frozen default (the generator clamps
larger values defensively); `max_attempts_per_prop > 0` for meaningful output
(0 ⇒ zero props, defined behavior).

**Accessor**: `ScatterConfig scatter_config_default(void)` — pure, returns
by value, deterministic.

## 3. `StaticProp` — semantics activated by M3 (pre-existing type)

`src/core/elephant_state.h` (unchanged). M1 left every field zeroed; M3
scattering gives them meaning (D5):

| Field | Type | M3 semantics |
|---|---|---|
| `x`, `z` | `f32` | Ground-plane position, `|x|, |z| <= world_half_size` (D6) |
| `kind` | `u16` | 0 = branch, 1 = log; assigned by seeded draw vs `log_fraction` (D5) |
| `active` | `u8` | 1 = present in world; **1 for every placed prop**, 0 for the zero-filled tail |

**New invariant (M3)**: for `i < placed_count`: `active == 1` and
`kind ∈ {0, 1}`; for `i >= placed_count`: the whole struct is all-zero.
Placed props satisfy: inside the clearing, outside the exclusion disc
(`x²+z² >= exclusion_radius²`), pairwise spacing `>= min_spacing` (D6).

## 4. `ElephantState` — writer map extension (pre-existing struct)

`src/core/elephant_state.h` (unchanged). The sanctioned-writer map of M1
(`elephant_state_init`, `elephant_state_tick`) gains exactly one entry:

| Writer | Fields written | Purity |
|---|---|---|
| `prop_scatter_apply(ElephantState *es)` | `static_props[0..MAX_PROPS)` **only** | Pure deterministic function of `es->world_seed`, `scatter_config_default()`, `es->balance.world_half_size`; every other field bit-unchanged (test-pinned) |

`prop_scatter_generate()` never touches `ElephantState` at all — it writes
only its `out[MAX_PROPS]` parameter (D3). Platform code must never write
`static_props` directly (Constitution I/IV).

## 5. Generator contract (behavioral state machine)

`prop_scatter_generate(out, world_seed, cfg, half_size) → u32 placed`:

```
state: rng ← CoreRng(world_seed)          ; splitmix scramble, seed 0 valid (M1 D8)
       out[0..MAX_PROPS) ← zero-fill     ; deterministic, contents-independent
       want ← min(cfg.prop_count, MAX_PROPS)
       placed ← 0
loop while placed < want:
    accepted ← false
    for attempt in 0 .. cfg.max_attempts_per_prop:
        (x, z) ← two core_rng_next_f32 draws mapped to [-half, +half)
        if x²+z² < exclusion_radius²:      continue      ; inside campfire disc
        if ∃ j < placed: (x-out[j].x)²+(z-out[j].z)² < min_spacing²:
                                           break inner   ; too close
        accepted ← true; break
    if not accepted: break                              ; budget exhausted → stop
    out[placed] ← (x, z, kind ← draw < log_fraction ? 1 : 0, active ← 1)
    placed++
return placed
```

Properties: total function (never crashes, never writes OOB); output is a
pure function of `(world_seed, *cfg, half_size)`; draw order is fixed
(source-pinned), so identical inputs ⇒ bit-identical `out` (SC-009).

## 6. Session lifecycle with scattering

```
elephant_state_init(es, seed)   → props all-zero (M1 behavior, unchanged)
prop_scatter_apply(es)          → props = f(seed)        ; NEW, session start
elephant_state_tick(es) × N     → props untouched (M1 behavior, unchanged)
re-init / re-apply              → idempotent (same seed ⇒ same layout)
```

Ordering rule: `prop_scatter_apply` must run **after** `elephant_state_init`
(it reads `es->balance.world_half_size`, installed by init) and is the
platform's session-start call site documented in
`contracts/platform-interface.md`. Future lanes (US2) may add pickup-driven
transitions (prop `active` 1→0); scattering itself never runs mid-session.

## 7. Determinism & test mapping (FR-021, scatter slice)

| Guarantee | Asserting test (file) |
|---|---|
| Same seed ⇒ bit-identical layout (`memcmp`) | `test_scatter_same_seed_bit_identical` (determinism) |
| SC-009: 100 generations, all identical | `test_scatter_100_runs_bit_identical` (determinism) |
| Different seeds ⇒ different layouts | `test_scatter_distinct_seeds_differ` (determinism) |
| Seeds 0 / `UINT32_MAX` non-degenerate | `test_scatter_seed_edge_cases_non_degenerate` (determinism) |
| Frozen defaults + validation invariants | `test_scatter_config_defaults_frozen` (egm_state) |
| Clearing bounds + exclusion radius | `test_scatter_positions_inside_clearing_outside_exclusion` (egm_state) |
| Pairwise min spacing | `test_scatter_minimum_spacing_holds` (egm_state) |
| Count rule + `active`/`kind` invariants | `test_scatter_count_and_flags` (egm_state) |
| `MAX_PROPS` capacity clamp, no OOB (canary) | `test_scatter_capacity_clamped_no_overflow` (egm_state) |
| Zero-filled tail below count | `test_scatter_tail_zeroed_below_count` (egm_state) |
| `log_fraction` extremes 0.0 / 1.0 | `test_scatter_kind_fractions_extremes` (egm_state) |
| `apply()` writes only `static_props`; idempotent | `test_scatter_apply_pure_and_idempotent` (egm_state) |
| Custom cfg determinism | `test_scatter_custom_config_deterministic` (egm_state) |
