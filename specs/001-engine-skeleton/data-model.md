# Phase 1 Data Model: M1 — Engine Skeleton

**Feature**: `001-engine-skeleton` | **Date**: 2026-12-18
**Sources**: [spec.md](./spec.md) (FR-004/005, Key Entities), [research.md](./research.md) (D3–D8), PRD §2–§4, Constitution I/III.

All types are C11 POD structs in `src/core/` — fixed-size arrays only, no pointers to
heap, no dynamic allocation (Constitution determinism budget). Field order below is
normative for the `memcmp`-based determinism test (SC-003): both runs use the same
compiled layout, so bit-identity is checked over the whole struct.

---

## 1. Constants (named, in core headers — no magic numbers in logic)

| Constant | Value | Defined in | Notes |
|---|---|---|---|
| `MAX_PROPS` | 64 | `elephant_state.h` | research D3 |
| `MAX_PARTICLES` | 128 | `goldfish_ctx.h` | research D3 |
| `MAX_VISIBLE` | 32 | `goldfish_ctx.h` | research D3 |
| `INPUT_HISTORY` | 32 | `goldfish_ctx.h` | spec/constitution-fixed |
| `TICK_HZ` | 60 | `balance_config.h` | FR-006 |
| `MAX_CATCHUP_TICKS` | 4 | `goldfish_ctx.h` | research D6; platform-side clamp bound |
| `SIM_DT_SEC` | `1.0f / TICK_HZ` | `balance_config.h` | derived constexpr |

## 2. `BalanceConfig` — tunables (single source of truth)

`src/core/balance_config.h`. Values frozen per research D4; M1 logic reads only the
`●`-marked fields.

| Field | Type | M1 default | M1 | Semantics |
|---|---|---|---|---|
| `tick_hz` | `u32` | 60 | ● | Fixed simulation rate |
| `analog_deadzone` | `f32` | 0.15f | ● | Nunchuk stick magnitude deadzone (PRD §3) |
| `player_speed_units_per_sec` | `f32` | 8.0f | ● | Move speed on XZ plane |
| `world_half_size` | `f32` | 30.0f | ● | Clearing = ±30 around origin (60×60) |
| `fuel_start` / `fuel_min` / `fuel_max` | `f32` | 100 / 0 / 100 | M2 | Campfire fuel scale (PRD §2) |
| `base_drain_per_sec` | `f32` | 1.0f | M2 | Drain base term |
| `difficulty_factor` | `f32` | 0.05f | M2 | Drain = base + session_time × factor |
| `carry_limit` | `u32` | 3 | M3 | Max carried wood (PRD §2) |
| `stoke_min` / `stoke_max` | `f32` | 15 / 30 | M3 | Fuel added per stoke |

**Validation**: `fuel_min < fuel_start <= fuel_max`; `0 < analog_deadzone < 1`;
`tick_hz > 0`; `world_half_size > 0`. Violations are programming errors (assert in debug
host builds), not runtime states.

## 3. `StaticProp` — scattered world object (Elephant bucket)

`src/core/elephant_state.h`. M1 defines the type; scattering logic lands in M3.

| Field | Type | Notes |
|---|---|---|
| `x`, `z` | `f32` | World position on ground plane (y=0) |
| `kind` | `u16` | 0=branch, 1=log (M3 semantics); M1: zeroed |
| `active` | `u8` | 1 = present in world; M1: zeroed |

No `count` field in M1: prop count is derived deterministically from `world_seed` when M3
scattering lands (research D3); the array is simply zero-initialized until then.

## 4. `ElephantState` — persistent world state (Constitution I)

`src/core/elephant_state.h`. Mutated **only** via the pure functions in
`contracts/core-api.md`. Never written by platform code.

| Field | Type | Notes |
|---|---|---|
| `world_seed` | `u32` | 0 and `UINT32_MAX` are valid (spec edge case) |
| `best_time_sec` | `f32` | Record; M5 persists it. M1: 0 |
| `session_time_sec` | `f32` | `+= SIM_DT_SEC` each tick, fixed op order (D8) |
| `campfire_fuel` | `f32` | Clamped to `[fuel_min, fuel_max]`; M1: `fuel_start`, no decay |
| `static_props` | `StaticProp[MAX_PROPS]` | Zero-initialized in M1 |
| `balance` | `BalanceConfig` | Copy of the frozen config table |

**Invariants**: `campfire_fuel ∈ [0,100]` after every update; `session_time_sec >= 0`;
two states advanced with identical seed + input sequence are bit-identical (SC-003).
**No M1 state transition beyond**: init → ticking (session loop) → re-init. Game-over
transition is M2 (fuel ≤ 0).

## 5. `SimInput` — boundary data contract (platform → core)

`src/core/sim.h`. Plain data only (Constitution IV): core defines the struct, platform
fills it, core consumes it. This is the *only* type crossing the boundary downward.

| Field | Type | Notes |
|---|---|---|
| `move_x`, `move_z` | `f32` | Nunchuk stick, normalized [-1,1] by platform; **deadzone applied by core** (D7) |
| `aim_valid` | `bool` | IR dot currently tracked |
| `aim_screen_x`, `aim_screen_y` | `f32` | IR bounded coords (`ir.x/ir.y`) when valid; stale otherwise |
| `buttons_held`, `buttons_down` | `u32` | WPAD masks (Home-exit uses `WPAD_BUTTON_HOME`) |

**Validation**: core clamps `move_*` to [-1,1] defensively; no other interpretation of
raw WPAD values happens inside core.

## 6. `Spark` — particle ring-pool slot (Goldfish bucket)

`src/core/goldfish_ctx.h`. M1 defines the type; emission/update lands in M3.

| Field | Type | Notes |
|---|---|---|
| `x`, `y`, `z` | `f32` | Position |
| `vx`, `vy`, `vz` | `f32` | Velocity |
| `life_sec` | `f32` | Remaining life; ≤0 ⇒ slot free |
| `active` | `u8` | Pool occupancy flag |

Ring-pool rule: writer always advances `spark_head` modulo `MAX_PARTICLES` and overwrites
the oldest slot — no allocation, no search on the hot path.

## 7. `FrameTelemetry` — per-frame diagnostics (Goldfish bucket)

`src/core/goldfish_ctx.h`. Deterministic fields only (Constitution III: identical
seed+inputs ⇒ identical telemetry).

| Field | Type | Notes |
|---|---|---|
| `tick_index` | `u64` | Monotonic ticks since session init |
| `overrun_count` | `u32` | Frames where catch-up was clamped (spec edge case) |
| `catchup_ticks` | `u16` | Ticks run in the most recent frame (0..`MAX_CATCHUP_TICKS`) |
| `input_dropped_count` | `u32` | Input samples discarded when clamping |

Wall-clock/real-time FPS measurement is **not** part of core telemetry (platform-only
concern; keeps SC-003 bit-identity meaningful).

## 8. `PlayerTransform` — transient player state (Goldfish bucket, research D5)

`src/core/goldfish_ctx.h`. Classified Goldfish: mutates every tick, never persisted.

| Field | Type | Notes |
|---|---|---|
| `pos_x`, `pos_z` | `f32` | XZ position, y implicitly 0 (ground plane) |
| `yaw` | `f32` | Facing angle, driven by IR aim (PRD §3: rotate via Wiimote IR) |
| `aim_x`, `aim_z` | `f32` | Aim point projected onto ground plane |
| `aim_valid` | `bool` | Mirrors `SimInput.aim_valid` after projection |

**Movement rule (M1, FR-007)**: per tick — if `hypot(move_x, move_z) > deadzone` then
normalize direction, scale by `player_speed_units_per_sec × SIM_DT_SEC`, add to
`pos_x/pos_z`, clamp to ±`world_half_size`; else velocity is zero. Vertical axis never
changes. Aim: when `aim_valid`, project `aim_screen_*` through the camera ray onto y=0
(platform supplies the ray basis as plain constants; core does the plane math) and set
`yaw` from player→aim vector.

## 9. `GoldfishContext` — per-tick transient context (Constitution I)

`src/core/goldfish_ctx.h`. Re-initialized at every session start (spec edge case: no
residue observable between sessions). **Never** written to persistent storage — enforced
by absence of any serialization code and by `test_egm_state.c`.

| Field | Type | Notes |
|---|---|---|
| `input_history` | `SimInput[INPUT_HISTORY]` | Ring buffer, ~0.53 s at 60 Hz (M3 gesture detection) |
| `input_head` | `u32` | Ring write index (0..31) |
| `sparks` | `Spark[MAX_PARTICLES]` | Ring pool (§6) |
| `spark_head` | `u32` | Pool write index |
| `visible_entity_ids` | `u16[MAX_VISIBLE]` | Entities in view this frame; M1: player id 0 only |
| `visible_count` | `u16` | Occupancy of the above |
| `telemetry` | `FrameTelemetry` | §7 |
| `player` | `PlayerTransform` | §8 |

**Per-tick lifecycle** (`sim_tick`, contracts/core-api.md): push `SimInput` into
`input_history` ring → update `player` (movement + aim) → refresh `visible_entity_ids` →
update `telemetry`. Elephant fuel/session updates happen in the elephant update step
called by the same tick function (order fixed for determinism).

## 10. Entity relationships

```text
BalanceConfig ──copied-by-value──▶ ElephantState ──read-only──▶ sim_tick()
                                        │ (pure mutation only)        │
world_seed ──seeds──▶ core RNG (xorshift32)                           ▼
                                        │              SimInput ◀── platform (WPAD)
                                        ▼                    │
                                   GoldfishContext ◀─────────┘
                                   (input_history, sparks,
                                    visible ids, telemetry,
                                    player transform)
                                        │
                                        ▼ read-only
                                   platform render (GRRLIB 3D)
```

One-way data flow: platform → `SimInput` → core tick → state → platform render. No
reverse calls, no shared mutable globals (Constitution IV).

## 11. Determinism & persistence rules (normative)

1. `src/core/*` contains no wall-clock reads, no `rand()`, no uninitialized memory, no
   heap (Constitution III + determinism budget).
2. RNG state derives solely from `world_seed`; seed 0 is scrambled at init so it is not
   degenerate (research D8).
3. All float updates use a fixed operation order; builds use `-ffp-contract=off`.
4. SC-003 test: two `ElephantState`+`GoldfishContext` pairs, identical seed and a
   scripted 3,600-tick input sequence, `memcmp` equal after the run.
5. Nothing in `GoldfishContext` is ever serialized; M5 persistence touches only
   `best_time_sec` (out of M1 scope).