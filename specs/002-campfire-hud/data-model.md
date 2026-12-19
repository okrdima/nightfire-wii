# Phase 1 Data Model: M2 — Campfire & HUD

**Feature**: `002-campfire-hud` | **Date**: 2026-12-19
**Sources**: [spec.md](./spec.md) (FR-008…FR-014, Key Entities), [research.md](./research.md) (D1–D8), PRD §2–§4, Constitution I/III.

All types are C11 POD structs in `src/core/` — fixed-size arrays only, no heap, no
pointers. This document is the delta over M1's
[`specs/001-engine-skeleton/data-model.md`](../001-engine-skeleton/data-model.md); fields
not mentioned here are unchanged.

---

## 1. EGM classification of M2 state (Constitution I — decided before writing)

| Item | Bucket | Stored where | Persisted (M5)? | Why |
|---|---|---|---|---|
| `campfire_fuel` | **Elephant** | `ElephantState` (existing field) | Yes | Long-lived survival invariant; sole driver of lighting |
| `session_time_sec` | **Elephant** | `ElephantState` (existing field) | Yes (for best-time) | Long-lived session clock |
| `best_time_sec` | **Elephant** | `ElephantState` (existing field) | Yes | Record; M2 only reads it |
| `CampfireLight` | **Goldfish** | `GoldfishContext.campfire_light` (new) | **No** | Derived every tick from fuel; recomputable, must not reach save data |
| `HudSnapshot` | **Neither** (transient view) | Stack local in `platform_render_frame` | No | Pure formatting of Elephant fields; never stored in either state |
| Decay/light/format rules | — | `src/core/*.c` pure functions | — | No state at all |

Rule: the platform may **read** `ElephantState` and `GoldfishContext` and may **call**
pure core formatters, but never assigns to either struct.

---

## 2. `BalanceConfig` — new tunables

`src/core/balance_config.h`, defaults in `balance_config_default()`:

| Field | Type | M2 default | Semantics |
|---|---|---|---|
| `campfire_light_radius_max` | `f32` | `18.0f` | World-unit reference distance at 100% fuel |
| `campfire_light_intensity_max` | `f32` | `1.0f` | Diffuse brightness at 100% fuel |

Existing M2 fields now active (values frozen in M1, unchanged):
`base_drain_per_sec = 1.0f`, `difficulty_factor = 0.05f`,
`fuel_start = fuel_min = 100 / 0`, `fuel_max = 100`.

**Validation**: `campfire_light_radius_max > 0`, `campfire_light_intensity_max >= 0`,
`base_drain_per_sec >= 0`, `difficulty_factor >= 0`, `fuel_max > fuel_min`. Violations are
programming errors (host assert in debug builds), not runtime states.

---

## 3. `ElephantState` — M2 mutation contract

Unchanged layout (no new fields — M1 reserved everything M2 needs). Mutation happens only
inside `elephant_state_tick()`, in the fixed order from research D1:

```
drain     = balance.base_drain_per_sec + session_time_sec * balance.difficulty_factor
campfire_fuel = clamp(campfire_fuel - drain * SIM_DT_SEC, fuel_min, fuel_max)
session_time_sec += SIM_DT_SEC
```

| Field | Post-tick invariant |
|---|---|
| `campfire_fuel` | `fuel_min <= fuel <= fuel_max`; monotone non-increasing in M2 (no stoke until M3) |
| `session_time_sec` | `>= 0`; increases by exactly `SIM_DT_SEC` per tick; reset only by `elephant_state_init` |
| `best_time_sec` | **read-only in M2** — no code path writes it |
| `static_props` | unchanged (M3) |
| `world_seed` | unchanged |

State transitions in M2: `init → ticking → extinguished (fuel == 0)` — the last is a
display/light state, not a separate struct state; no reset edge exists (research D6).

---

## 4. `CampfireLight` — derived light parameters (Goldfish)

`src/core/campfire_light.h`:

| Field | Type | Range | Meaning |
|---|---|---|---|
| `radius` | `f32` | `[0, radius_max]` | Reference distance for `GRRLIB_SetLightDiff`'s attenuation |
| `intensity` | `f32` | `[0, intensity_max]` | Diffuse brightness scalar |

Derivation: `t = clamp(fuel, fuel_min, fuel_max) / fuel_max`;
`radius = t * radius_max`; `intensity = t * intensity_max`.

| Fuel | `t` | `radius` (default) | `intensity` (default) |
|---|---|---|---|
| 100 | 1.0 | 18.0 | 1.0 |
| 50 | 0.5 | 9.0 | 0.5 |
| 0 | 0.0 | 0.0 | 0.0 |

Invariants: both outputs are finite and non-negative for any finite input; `fuel <= 0`
⇒ both exactly `0.0f` (FR-011 scenario 3); mapping is a pure function of `(fuel, config)`
with no state, so M3 stoking relights with no extra bookkeeping.

---

## 5. `GoldfishContext` — one new derived field

`src/core/goldfish_ctx.h` gains, after `player`:

| Field | Type | Written by | Cleared by |
|---|---|---|---|
| `campfire_light` | `CampfireLight` | `sim_tick()` (after the elephant tick) | `goldfish_ctx_init()` (zeroed) |

Classification note: this is the first field in Goldfish that mirrors an Elephant value.
It is **derived**, never authoritative — the authoritative fuel lives only in
`ElephantState`. M5's save codec must serialize `ElephantState` only; the M5 test asserts
`GoldfishContext` has no serialized representation.

---

## 6. `HudSnapshot` — formatted HUD strings (transient)

`src/core/hud_format.h`:

| Field | Type | Capacity | Content |
|---|---|---|---|
| `fuel_text` | `char[HUD_TEXT_FUEL]` = `char[12]` | 12 | `"NN / 100"`, `NN` = truncated integer percent (0…100) |
| `timer_text` | `char[HUD_TEXT_TIME]` = `char[6]` | 6 | `"MM:SS"`, clamped to `"99:59"` |
| `best_text` | `char[HUD_TEXT_BEST]` = `char[12]` | 12 | `"Best: MM:SS"` or `"Best: --:--"` |

Formatting rules (pinned, host-tested):

| Input | Output | Rule |
|---|---|---|
| `fuel = 100.0` | `"100 / 100"` | max width, 9 chars + NUL |
| `fuel = 87.504` | `"87 / 100"` | truncation, not rounding |
| `fuel = 0.0` | `"0 / 100"` | no sign, no decimals |
| `session_time_sec = 0.0` | `"00:00"` | zero-padded both fields |
| `session_time_sec = 59.99` | `"00:59"` | floor to whole seconds |
| `session_time_sec = 3599.0` | `"59:59"` | minutes unbounded below the cap |
| `session_time_sec >= 6000.0` | `"99:59"` | clamped (research D4) |
| `best_time_sec = 0.0` | `"Best: --:--"` | placeholder (spec edge case) |
| `best_time_sec = 92.4` | `"Best: 01:32"` | floor, same formatter as timer |

Every formatter takes an explicit buffer + capacity and writes a NUL terminator; no
`stdio.h`, no locale, no allocation. Truncated writes must never leave a partial string
without NUL.

---

## 7. Boundary types — unchanged

`SimInput` is untouched in M2 (no new input). `sim_tick()`'s signature is unchanged; the
only internal order change is step 1b (light derivation) inserted between the elephant
tick and the input-ring push:

```
1. elephant_state_tick()      (decay + clamp + timer)
1b. campfire_light = campfire_light_from_fuel(fuel, &balance)
2. input_history push
3. player movement + aim
4. visible set
5. telemetry
```

Determinism: step 1b is a pure function of step 1's output, so the tick remains a pure
function of `(ElephantState, GoldfishContext, SimInput)`.
