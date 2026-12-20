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
| M3 tunables (`prop_*`, `pickup_range`, `stoke_range`, `carry_slow_per_prop`, `spark_*`) | **Elephant** (fields of `BalanceConfig`) | Live in the existing `BalanceConfig` copy inside `ElephantState`; never persisted by the M5 codec; **post-merge fold on master satisfies FR-016 literally** (supersedes the lane's `ScatterConfig` deviation) |
| `CoreRng` instance inside the generator | **Neither** — function-local scratch | Lives on the stack of `prop_scatter_generate`; reseeded from `world_seed` on every call; no residue between calls |
| Placed prop count | **Neither** — return value | Observable persistently via `active` flags; the `u32` return is transient |

No Goldfish field is read or written by this feature. No new persistent
field is added to `ElephantState` (header is read-only in this lane).

## 2. `BalanceConfig` — M3 tunables (post-merge fold, FR-016)

On `master`, the lane's temporary `ScatterConfig` table was folded into
`BalanceConfig` (`src/core/balance_config.h`, `balance_config_default()`), so
FR-016 is met literally: prop count, spacing, exclusion radius, log fraction,
and attempt budget all come from `BalanceConfig`. The same table carries the
US2/US3 tunables.

| Field | Type | Default | Notes |
|---|---|---|---|
| `prop_count` | `u32` | 32 | Desired prop count; **clamped to `MAX_PROPS`** by the generator (D6) |
| `prop_min_spacing` | `f32` | 2.0 | Minimum allowed distance between any two placed props (squared compare, D6) |
| `prop_exclusion_radius` | `f32` | 4.0 | Keep-out disc around the campfire `(0,0)`; boundary-inclusive (D6) |
| `prop_log_fraction` | `f32` | 0.25 | `P(kind == 1)` per accepted prop; extremes 0.0/1.0 are test-pinned (D5) |
| `prop_max_attempts` | `u32` | 32 | Rejection budget per prop; exhaustion stops generation (D1) |
| `pickup_range` | `f32` | 2.5 | Nearest-prop pickup reach; boundary-inclusive (`dist² <= range²`) |
| `stoke_range` | `f32` | 3.0 | Campfire stoke reach; boundary-inclusive |
| `carry_slow_per_prop` | `f32` | 0.10 | Movement speed penalty per carried prop (PRD §2) |
| `spark_burst_count` | `u32` | 16 | Particles per stoke (FR-019) |
| `spark_life_min_sec` / `spark_life_max_sec` | `f32` | 0.25 / 0.60 | Per-particle lifetime bounds |
| `spark_speed_min` / `spark_speed_max` | `f32` | 1.5 / 4.0 | Horizontal launch speed range |
| `spark_gravity` | `f32` | 9.0 | Downward acceleration |
| `spark_spawn_radius` / `spark_spawn_y` | `f32` | 0.35 / 0.30 | Spawn jitter radius / height |

**Validation invariants** (programming errors, asserted in tests, not runtime
states): `prop_min_spacing > 0`; `prop_exclusion_radius >= 0`;
`prop_log_fraction ∈ [0,1]`; `prop_count <= MAX_PROPS` for the default (the
generator clamps larger values defensively); `prop_max_attempts > 0`;
`pickup_range > 0`; `stoke_range > 0`; `spark_life_min_sec <=
spark_life_max_sec`; `spark_speed_min <= spark_speed_max`.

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
| `prop_scatter_apply(ElephantState *es)` | `static_props[0..MAX_PROPS)` **only** | Pure deterministic function of `es->world_seed`, `es->balance` M3 tunables, and `es->balance.world_half_size`; every other field bit-unchanged (test-pinned) |
| `wood_pickup(ElephantState *es, GoldfishContext *gc, x, z)` | `static_props[best].active` 1→0 **only** | Pure deterministic nearest-prop transition; fuel/time/seed untouched; carry stack lives in Goldfish |
| `wood_stoke(ElephantState *es, GoldfishContext *gc, x, z)` | `campfire_fuel` **only** | Pure deterministic branch→`stoke_min` / log→`stoke_max`, clamped to `[fuel_min, fuel_max]`; spark emission writes Goldfish only (FR-019) |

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
(it reads `es->balance`, installed by init) and is the platform's
session-start call site documented in `contracts/platform-interface.md`.
US2 pickup transitions (`active` 1→0 via `wood_pickup`) run inside `sim_tick`
on A-button press; scattering itself never runs mid-session. `goldfish_ctx_init`
zeroes the transient carried stack, so a fresh session starts at `0/limit`.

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

## 8. Post-merge completion on master (US2/US3, 2026-12-20)

Additional tests in `tests/test_wood_gathering.c` (registered as the
`wood gathering (M3)` suite) cover FR-016/017/018/019/020/021 and SC-010/011:

| Guarantee | Asserting test |
|---|---|
| Pickup removes prop, increments carry, fuel untouched | `test_pickup_removes_prop_and_increments_carry` |
| Nearest prop wins | `test_pickup_nearest_prop_selected` |
| Pickup range boundary inclusive | `test_pickup_range_boundary_inclusive` |
| Carry-limit rejection (state-transition level) | `test_pickup_rejected_at_carry_limit` |
| Stoke no-op at 0 carried | `test_stoke_zero_carried_noop` |
| Branch +15 / log +30, consumes carried | `test_stoke_consumes_carried_branch_and_log` |
| Stoke clamp at 100, excess discarded | `test_stoke_clamps_at_fuel_max_and_discards_excess` |
| Stoke range boundary / out-of-range no-op | `test_stoke_out_of_range_noop_and_boundary_inclusive` |
| FR-019 spark emission writes Goldfish only | `test_stoke_emits_sparks_without_writing_other_elephant_fields` |
| Spark burst count + lifetime bounds | `test_spark_burst_count_and_lifetime_bounds` |
| Spark ring wrap, no OOB (canary) | `test_spark_ring_wraps_without_overflow` |
| Spark integration + expiry + slot clear | `test_spark_update_integrates_and_expires` |
| Transient spark/carry isolation across sessions | `test_spark_state_does_not_carry_over_between_sessions` |
| A-button context action via `sim_tick` | `test_interact_action_pickup_then_stoke_via_sim_tick` |
| Carry slows movement (PRD §2) | `test_carry_slows_movement` |
| FR-016 scatter tunables from `BalanceConfig` | `test_scatter_uses_balance_config_tunables` |
| SC-010 scripted session survives past M2 death | `test_scripted_session_survives_past_natural_drain_death` |
| SC-011 10,000-action fuzz carry cap | `test_fuzz_10000_actions_carry_limit_never_exceeded` |
| HUD carried text `C/L` | `test_hud_carried_format_and_snapshot` |
