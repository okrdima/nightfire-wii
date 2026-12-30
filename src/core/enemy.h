/* enemy.h — deterministic per-session enemy state and tick step (M4,
 * FR-022/FR-023/FR-024, research D2–D6).
 *
 * Enemy state lives in ElephantState (session-scoped world state, never
 * serialized). All functions are pure w.r.t. their arguments, hardware-free,
 * and deterministic: no heap, no globals, no wall clock.
 */
#ifndef NF_CORE_ENEMY_H
#define NF_CORE_ENEMY_H

#include "balance_config.h"
#include "core_types.h"
#include "flashlight.h"

#define MAX_ENEMIES 16

/* Pac-Man-style direction constants */
#define ENEMY_DIR_NONE   0u
#define ENEMY_DIR_NORTH   1u
#define ENEMY_DIR_SOUTH   2u
#define ENEMY_DIR_EAST    3u
#define ENEMY_DIR_WEST    4u

#define ENEMY_LIGHT_MODE_REPEL   0u
#define ENEMY_LIGHT_MODE_DESTROY 1u

typedef struct Enemy {
    f32 x, z;          /* ground-plane position (y implicitly 0) */
    f32 approach_rate; /* current rate from enemy_approach_rate (units/sec) */
    u8  dir;           /* current direction: NONE, NORTH, SOUTH, EAST, WEST */
    u8  alive;         /* 1 = active, 0 = destroyed slot */
    u8  pad[2];        /* explicit padding; zero-filled */
} Enemy;

typedef struct EnemyTickResult {
    u32 alive_count;    /* unchanged: alive enemies after the step */
    u32 harass_count;   /* unchanged: alive enemies within reach of the player */
    u32 catch_slot;     /* lowest alive slot within player reach; 0xFFFFFFFFu none */
    u8  contact;        /* unchanged: any alive enemy within reach at fuel <= fuel_min */
    u8  player_catch;   /* 1 if any alive enemy is within reach of the player */
    u8  pad[2];         /* explicit padding; zero */
} EnemyTickResult;

/* Extra campfire fuel drained by `harass_count` enemies during one tick.
 * Each harassing enemy adds half the mode base drain rate. Pure. */
f32 enemy_harass_drain(u32 harass_count, const BalanceConfig *cfg);

/* Forward declaration (defined in elephant_state.h to avoid include cycle). */
struct ElephantState;

/* Pure linear fuel→rate map (FR-023): rate_min at fuel_max, rate_max at
 * fuel_min; fuel clamped to [fuel_min, fuel_max]; monotonically non-increasing
 * with fuel (increasing as fuel decreases). */
f32 enemy_approach_rate(f32 fuel, const BalanceConfig *cfg);

/* Pure seeded spawn generator (FR-022). Zero-fills out[0..MAX_ENEMIES) first,
 * then places min(cfg->enemy_count, MAX_ENEMIES, MAX_VISIBLE - 1) enemies using
 * a domain-separated CoreRng stream seeded from world_seed. Each position is
 * polar: radius in [spawn_min, spawn_max] clamped to >= light_radius and
 * <= world_half_size. Returns count placed. */
u32 enemy_spawn_generate(Enemy out[MAX_ENEMIES], u32 world_seed,
                         const BalanceConfig *cfg, f32 light_radius);

/* Session-start helper (called by elephant_state_init and available to
 * tests): regenerates es->enemies + es->enemy_count from es->world_seed and
 * the current derived light radius. Writes only enemies/enemy_count. */
void enemy_spawn_apply(struct ElephantState *es);

/* Pure per-tick enemy step (FR-022/023/FR-024 + composition D6). Mutates the
 * provided enemies[0..enemy_count) array only; no globals.
 * Movement is axis-aligned on a grid (Pac-Man style) to ensure deterministic
 * pathing. At each grid junction, enemies choose a new direction that
 * moves them closer to the player. */
EnemyTickResult enemy_update(Enemy enemies[MAX_ENEMIES], u32 enemy_count,
                             f32 fuel, f32 light_radius,
                             const FlashlightCone *flashlight,
                             const BalanceConfig *cfg,
                             f32 player_x, f32 player_z);

#endif /* NF_CORE_ENEMY_H */
