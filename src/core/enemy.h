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

#define ENEMY_LIGHT_MODE_REPEL   0u
#define ENEMY_LIGHT_MODE_DESTROY 1u

typedef struct Enemy {
    f32 x, z;          /* ground-plane position (y implicitly 0) */
    f32 approach_rate; /* current rate from enemy_approach_rate (units/sec) */
    u8  alive;         /* 1 = active, 0 = destroyed slot */
    u8  pad[3];        /* explicit padding; zero-filled */
} Enemy;

typedef struct EnemyTickResult {
    u8  contact;       /* 1 if any alive enemy is within reach at fuel <= fuel_min */
    u32 alive_count;   /* alive enemies after the step */
} EnemyTickResult;

/* Forward declaration (defined in elephant_state.h) to avoid include cycle. */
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

/* Pure per-tick enemy step (FR-022/023/024 + composition D6). Mutates the
 * provided enemies[0..enemy_count) array only; no globals. Approach toward
 * origin, light repel/destroy, flashlight repulsion, max-wins composition
 * (ties favor campfire light), world clamp, contact detection at fuel_min. */
EnemyTickResult enemy_update(Enemy enemies[MAX_ENEMIES], u32 enemy_count,
                             f32 fuel, f32 light_radius,
                             const FlashlightCone *flashlight,
                             const BalanceConfig *cfg);

#endif /* NF_CORE_ENEMY_H */
