/* ElephantState — persistent world state (data-model §3/§4).
 *
 * Mutated ONLY through elephant_state_init / elephant_state_tick and the
 * sanctioned session helpers (game_flow_start_session, save decode/commit).
 * No heap, no globals, no wall-clock access; fixed-size arrays only.
 */
#ifndef NF_CORE_ELEPHANT_STATE_H
#define NF_CORE_ELEPHANT_STATE_H

#include "balance_config.h"
#include "enemy.h"
#include "game_mode.h"

#define MAX_PROPS 64

typedef struct StaticProp {
    f32 x, z;          /* world position on the ground plane (y = 0) */
    u16 kind;          /* 0 = branch, 1 = log (M3 semantics); M1: 0  */
    u8 active;         /* 1 = present in world; M1: 0                */
    u8 respawn_timer;  /* ticks until picked prop returns (0 = none) */
} StaticProp;

typedef struct ElephantState {
    u32 world_seed;                        /* 0 and UINT32_MAX are valid */
    GameMode mode;                         /* active/selected mode (M6)   */
    f32 best_times[GAME_MODE_COUNT];       /* per-mode records (M6)       */
    f32 session_time_sec;                  /* += SIM_DT_SEC per tick      */
    f32 campfire_fuel;                     /* clamped [fuel_min,fuel_max] */
    StaticProp static_props[MAX_PROPS];    /* zeroed in M1                */
    BalanceConfig balance;                 /* copy of the mode preset     */
    Enemy enemies[MAX_ENEMIES];            /* M4 session-scoped threat    */
    u32 enemy_count;                       /* 0..MAX_ENEMIES (M4)         */
} ElephantState;

/* Initialize for a new session: fuel = fuel_start, session_time = 0, zeroes
 * static_props and best_times, sets mode = Survival, installs the Survival
 * preset, and spawns enemies. The seed is stored verbatim; RNG seeding
 * scrambles it (core_rng_seed, research D8) so seed 0 still yields a
 * non-degenerate stream. Pure w.r.t. its arguments. */
void elephant_state_init(ElephantState *es, u32 world_seed);

/* Per-tick persistent update (FR-008/009/010). Exact operation order
 * (research D1): drain = base_drain_per_sec + session_time_sec *
 * difficulty_factor using the PRE-increment session_time_sec; subtract
 * drain * SIM_DT_SEC; clamp campfire_fuel to [fuel_min, fuel_max];
 * session_time_sec += SIM_DT_SEC. Deterministic; no side channels. */
void elephant_state_tick(ElephantState *es);

/* Pure read helpers: return 0.0f for NULL/invalid mode. */
f32 elephant_best_time(const ElephantState *es);
f32 elephant_best_time_for_mode(const ElephantState *es, GameMode mode);

#endif /* NF_CORE_ELEPHANT_STATE_H */
