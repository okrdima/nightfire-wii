# Contract: Core C API (`src/core/`)

**Feature**: `001-engine-skeleton` | **Date**: 2026-12-18
**Scope**: The public function/type surface of the hardware-free core. These signatures
are the contract later milestones (M2–M5) build against; changing them requires a spec
update. Types are defined in [data-model.md](../data-model.md).

**Hard rules for every header in `src/core/`:**
- No `#include` of `gccore.h`, `ogc*`, `wiiuse/*`, `grrlib.h`, or any devkitpro header
  (FR-003; enforced by `make test` + `make check-boundary`).
- Standard C11 only (`<stdint.h>`, `<stdbool.h>`, `<string.h>` at most).
- No heap allocation, no globals with mutable state, no wall-clock access.
- Every public function is deterministic: same inputs ⇒ same outputs, bit-for-bit.

---

## `balance_config.h`

```c
typedef struct BalanceConfig {
    u32 tick_hz;                    /* 60                        */
    f32 analog_deadzone;            /* 0.15f                     */
    f32 player_speed_units_per_sec; /* 8.0f                      */
    f32 world_half_size;            /* 30.0f                     */
    f32 fuel_start, fuel_min, fuel_max;   /* 100, 0, 100         */
    f32 base_drain_per_sec;         /* 1.0f   (M2)               */
    f32 difficulty_factor;          /* 0.05f  (M2)               */
    u32 carry_limit;                /* 3      (M3)               */
    f32 stoke_min, stoke_max;       /* 15, 30 (M3)               */
} BalanceConfig;

/* Returns the frozen default table (research D4). Pure, returns by value. */
BalanceConfig balance_config_default(void);
```

## `elephant_state.h`

```c
typedef struct StaticProp { f32 x, z; u16 kind; u8 active; } StaticProp; /* MAX_PROPS=64 */

typedef struct ElephantState {
    u32   world_seed;
    f32   best_time_sec;
    f32   session_time_sec;
    f32   campfire_fuel;
    StaticProp    static_props[MAX_PROPS];
    BalanceConfig balance;
} ElephantState;

/* Initialize for a new session. Sets fuel=fuel_start, session_time=0, zeroes
 * static_props, installs the default balance config. Scrambles world_seed
 * internally for RNG seeding so seed==0 is non-degenerate (research D8).
 * Pure w.r.t. its arguments; no I/O. */
void elephant_state_init(ElephantState *es, u32 world_seed);

/* Per-tick persistent updates: session_time_sec += SIM_DT_SEC, fuel clamp,
 * best_time bookkeeping. M1 performs time+clamp only; fuel decay arrives M2
 * behind this same entry point. Deterministic; no side channels. */
void elephant_state_tick(ElephantState *es);
```

**Mutability rule (FR-004)**: these two functions are the *only* sanctioned writers of
`ElephantState` in M1. Gameplay code (and the platform layer) must not assign to its
fields directly; host tests may inspect fields.

## `rng.h`

```c
typedef struct CoreRng { u32 state; } CoreRng;

void core_rng_seed(CoreRng *rng, u32 world_seed); /* splitmix-style scramble first */
u32  core_rng_next_u32(CoreRng *rng);             /* xorshift32 step               */
f32  core_rng_next_f32(CoreRng *rng);             /* [0,1), 24-bit mantissa        */
```

Determinism: output depends solely on `world_seed` and call order. M1 seeds an
`CoreRng` inside `GoldfishContext`-adjacent session init if needed; M3 scattering is the
first consumer.

## `sim.h` — boundary contract + tick driver

```c
/* The ONLY type crossing platform→core (plain data, Constitution IV). */
typedef struct SimInput {
    f32  move_x, move_z;        /* normalized [-1,1], pre-deadzone */
    bool aim_valid;
    f32  aim_screen_x, aim_screen_y;
    u32  buttons_held, buttons_down;
} SimInput;

/* Advance the simulation by exactly one 1/60 s tick. Fixed internal order
 * (data-model §9): elephant tick → input ring push → player movement/aim →
 * visible set → telemetry. Pure: depends only on the two states + input. */
void sim_tick(ElephantState *elephant, GoldfishContext *goldfish,
              const SimInput *input);
```

## `goldfish_ctx.h`

```c
typedef struct Spark { f32 x,y,z, vx,vy,vz, life_sec; u8 active; } Spark; /* MAX_PARTICLES=128 */

typedef struct FrameTelemetry {
    u64 tick_index; u32 overrun_count; u16 catchup_ticks; u32 input_dropped_count;
} FrameTelemetry;

typedef struct PlayerTransform {
    f32 pos_x, pos_z, yaw, aim_x, aim_z; bool aim_valid;
} PlayerTransform;

typedef struct GoldfishContext {
    SimInput        input_history[INPUT_HISTORY]; /* 32 */
    u32             input_head;
    Spark           sparks[MAX_PARTICLES];        /* 128 */
    u32             spark_head;
    u16             visible_entity_ids[MAX_VISIBLE]; /* 32 */
    u16             visible_count;
    FrameTelemetry  telemetry;
    PlayerTransform player;
} GoldfishContext;

/* Zero/initialize the whole context for a new session. After this call no
 * field from a previous session is observable (spec edge case). */
void goldfish_ctx_init(GoldfishContext *gc);

/* Platform-side frame accounting (called by the tick driver, data-model §7):
 * record how many ticks ran this frame and whether clamping dropped work.
 * Does not advance simulation state. */
void goldfish_record_frame(GoldfishContext *gc, u16 ticks_run, bool overrun);
```

**Persistence rule (FR-005)**: no function in `src/core/` may write `GoldfishContext`
(or any of its fields) to storage; M1 has no serialization code at all, and
`test_egm_state.c` asserts the struct contains no seed/record/fuel field.

---

## Conformance checklist (host tests must prove)

- [ ] `elephant_state_init` with seed `0` and `UINT32_MAX` both produce valid, distinct,
      stable states (spec edge case).
- [ ] Fuel clamped to `[0,100]` after every tick (acceptance scenario US1-3).
- [ ] Deadzone: `|move| <= 0.15` ⇒ zero displacement; `> 0.15` ⇒ normalized full-speed
      move in XZ only (FR-007).
- [ ] Position clamped to ±`world_half_size`.
- [ ] `input_history` wraps at 32; `sparks` pool wraps at 128.
- [ ] Two runs, identical seed + scripted 3,600-tick inputs ⇒ `memcmp` of both structs
      is equal (SC-003).
- [ ] `goldfish_ctx_init` erases all prior-session field values.