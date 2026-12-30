/* enemy.c — deterministic enemy spawn, fuel-scaled approach, light/flashlight
 * interactions and session-end contact (M4, FR-022..FR-024, research D2–D6).
 *
 * Movement follows a Pac-Man style: axis-aligned grid movement with direction
 * changes at junctions. Repulsion is applied to the predicted position.
 */
#include "enemy.h"

#include <math.h>
#include <string.h>

#include "campfire_light.h"
#include "elephant_state.h"
#include "goldfish_ctx.h"
#include "rng.h"

#define NF_ENEMY_TWO_PI 6.28318530717958647692f
#define NF_ENEMY_SPAWN_SALT 0x454E454Du /* "ENEM" domain separation */
#define ENEMY_GRID_SIZE 2.0f
#define ENEMY_HARASS_DRAIN_FACTOR 0.5f /* fraction of base drain per enemy */

f32 enemy_approach_rate(f32 fuel, const BalanceConfig *cfg) {
    if (cfg == 0)
        return 0.0f;

    f32 f = fuel;
    if (f < cfg->fuel_min)
        f = cfg->fuel_min;
    else if (f > cfg->fuel_max)
        f = cfg->fuel_max;

    const f32 span = cfg->fuel_max - cfg->fuel_min;
    if (span <= 0.0f)
        return cfg->enemy_approach_rate_max;

    /* t = 0 at fuel_min -> rate_max; t = 1 at fuel_max -> rate_min. */
    const f32 t = (f - cfg->fuel_min) / span;
    return cfg->enemy_approach_rate_max
         + (cfg->enemy_approach_rate_min - cfg->enemy_approach_rate_max) * t;
}

u32 enemy_spawn_generate(Enemy out[MAX_ENEMIES], u32 world_seed,
                         const BalanceConfig *cfg, f32 light_radius) {
    if (out == 0)
        return 0u;
    memset(out, 0, (size_t)MAX_ENEMIES * sizeof *out);
    if (cfg == 0)
        return 0u;

    u32 want = cfg->enemy_count;
    if (want > (u32)MAX_ENEMIES)
        want = (u32)MAX_ENEMIES;
    if (want > (u32)(MAX_VISIBLE - 1))
        want = (u32)(MAX_VISIBLE - 1);

    CoreRng rng;
    core_rng_seed(&rng, world_seed ^ NF_ENEMY_SPAWN_SALT);

    const f32 lo = cfg->enemy_spawn_min_radius;
    const f32 hi = cfg->enemy_spawn_max_radius;
    const f32 half = cfg->world_half_size;

    for (u32 i = 0u; i < want; i++) {
        const f32 angle = core_rng_next_f32(&rng) * NF_ENEMY_TWO_PI;
        const f32 u = core_rng_next_f32(&rng);
        f32 r = lo + (hi - lo) * u;
        if (r < light_radius)
            r = light_radius;
        if (r > half)
            r = half;

        out[i].x = cosf(angle) * r;
        out[i].z = sinf(angle) * r;
        out[i].approach_rate = 0.0f;
        out[i].dir = ENEMY_DIR_NONE;
        out[i].alive = 1u;
    }
    return want;
}

f32 enemy_harass_drain(u32 harass_count, const BalanceConfig *cfg) {
    if (cfg == 0 || harass_count == 0u)
        return 0.0f;
    return (f32)harass_count * cfg->base_drain_per_sec *
           ENEMY_HARASS_DRAIN_FACTOR * SIM_DT_SEC;
}

void enemy_spawn_apply(struct ElephantState *es) {
    if (es == 0)
        return;
    const CampfireLight light =
        campfire_light_from_fuel(es->campfire_fuel, &es->balance);
    es->enemy_count = enemy_spawn_generate(es->enemies, es->world_seed,
                                           &es->balance, light.radius);
}

EnemyTickResult enemy_update(Enemy enemies[MAX_ENEMIES], u32 enemy_count,
                             f32 fuel, f32 light_radius,
                             const FlashlightCone *flashlight,
                             const BalanceConfig *cfg,
                             f32 player_x, f32 player_z) {
    EnemyTickResult res;
    memset(&res, 0, sizeof res);
    res.catch_slot = 0xFFFFFFFFu; /* M9: no-catch sentinel on all early paths */
    if (enemies == 0 || cfg == 0)
        return res;

    u32 count = enemy_count;
    if (count > (u32)MAX_ENEMIES)
        count = (u32)MAX_ENEMIES;

    const f32 rate = enemy_approach_rate(fuel, cfg);
    const f32 approach_step = rate * SIM_DT_SEC;
    const f32 flashlight_step = cfg->flashlight_repel_speed * SIM_DT_SEC;
    const f32 half = cfg->world_half_size;
    const f32 light_r = (light_radius > 0.0f) ? light_radius : 0.0f;
    const bool light_on = light_r > 0.0f;
    const bool destroy = (cfg->enemy_light_mode == ENEMY_LIGHT_MODE_DESTROY);
    const f32 reach = cfg->enemy_reach_radius;
    const f32 reach2 = reach * reach;

    const f32 dx[] = { 0.0f, 0.0f, 0.0f, 1.0f, -1.0f }; // NONE, N, S, E, W
    const f32 dz[] = { 0.0f, 1.0f, -1.0f, 0.0f, 0.0f };

    for (u32 i = 0u; i < count; i++) {
        Enemy *e = &enemies[i];
        if (!e->alive)
            continue;

        e->approach_rate = rate;

        /* 1. Determine/Update Direction (Pac-Man style). An unset direction
         *    picks the axis that closes on the player; later direction changes
         *    only happen at grid junctions below. */
        if (e->dir == ENEMY_DIR_NONE) {
            const f32 to_px = player_x - e->x;
            const f32 to_pz = player_z - e->z;
            if (fabsf(to_px) > fabsf(to_pz)) {
                e->dir = (to_px > 0.0f) ? ENEMY_DIR_EAST : ENEMY_DIR_WEST;
            } else {
                e->dir = (to_pz >= 0.0f) ? ENEMY_DIR_NORTH : ENEMY_DIR_SOUTH;
            }
        }

        /* 2. Predicted position (movement). */
        f32 nx = e->x + dx[e->dir] * approach_step;
        f32 nz = e->z + dz[e->dir] * approach_step;

        /* 3. Junction decision (on predicted position). */
        if ((floorf(e->x / ENEMY_GRID_SIZE) != floorf(nx / ENEMY_GRID_SIZE)) ||
            (floorf(e->z / ENEMY_GRID_SIZE) != floorf(nz / ENEMY_GRID_SIZE))) {
            u8 best_dir = e->dir;
            const u8 opposite =
                (e->dir == ENEMY_DIR_NORTH) ? ENEMY_DIR_SOUTH :
                (e->dir == ENEMY_DIR_SOUTH) ? ENEMY_DIR_NORTH :
                (e->dir == ENEMY_DIR_EAST)  ? ENEMY_DIR_WEST  :
                                              ENEMY_DIR_EAST;
            f32 min_dist_sq;

            /* Establish current direction as the baseline for 'favoring'. */
            f32 cur_test_nx = nx + dx[e->dir] * 0.5f;
            f32 cur_test_nz = nz + dz[e->dir] * 0.5f;
            f32 cur_dx = cur_test_nx - player_x;
            f32 cur_dz = cur_test_nz - player_z;
            min_dist_sq = cur_dx * cur_dx + cur_dz * cur_dz;

            for (u8 d = 1u; d <= 4u; d++) {
                if (d == opposite || d == e->dir) continue;

                f32 test_nx = nx + dx[d] * 0.5f;
                f32 test_nz = nz + dz[d] * 0.5f;
                f32 test_dx = test_nx - player_x;
                f32 test_dz = test_nz - player_z;
                f32 dist_sq = test_dx * test_dx + test_dz * test_dz;

                /* Use a small epsilon to ensure we only change if significantly better. */
                if (dist_sq < min_dist_sq - 0.001f) {
                    min_dist_sq = dist_sq;
                    best_dir = d;
                }
            }
            e->dir = best_dir;
            // Re-calculate predicted position with new direction
            nx = e->x + dx[e->dir] * approach_step;
            nz = e->z + dz[e->dir] * approach_step;
        }

        /* 4. Repulsion (on predicted position). */
        bool has_f = false;
        f32 fx = 0.0f;
        f32 fz = 0.0f;
        if (flashlight != 0 && flashlight->active &&
            flashlight_contains(flashlight, nx, nz)) {
            f32 ox = nx - flashlight->origin_x;
            f32 oz = nz - flashlight->origin_z;
            const f32 om2 = ox * ox + oz * oz;
            if (om2 > 1e-12f) {
                const f32 om = sqrtf(om2);
                ox /= om;
                oz /= om;
            } else {
                ox = flashlight->dir_x;
                oz = flashlight->dir_z;
            }
            fx = nx + ox * flashlight_step;
            fz = nz + oz * flashlight_step;
            has_f = true;
        }

        /* 5. Light repulsion/destruction (on predicted position). */
        bool has_l = false;
        f32 lx = 0.0f;
        f32 lz = 0.0f;
        if (light_on) {
            const f32 pd2 = nx * nx + nz * nz;
            if (pd2 < light_r * light_r) {
                if (destroy) {
                    e->alive = 0u;
                    e->x = 0.0f;
                    e->z = 0.0f;
                    continue;
                }
                const f32 pd = sqrtf(pd2);
                if (pd > 0.0f) {
                    lx = (nx / pd) * light_r;
                    lz = (nz / pd) * light_r;
                } else {
                    lx = light_r;
                    lz = 0.0f;
                }
                has_l = true;
            }
        }

        /* 6. Composition (combine predicted and repelled). */
        f32 final_x = nx;
        f32 final_z = nz;
        if (has_l && has_f) {
            const f32 dl2 = lx * lx + lz * lz;
            const f32 df2 = fx * fx + fz * fz;
            if (dl2 >= df2) {
                final_x = lx; final_z = lz;
            } else {
                final_x = fx; final_z = fz;
            }
        } else if (has_l) {
            final_x = lx; final_z = lz;
        } else if (has_f) {
            final_x = fx; final_z = fz;
        }

        /* 7. World clamp. */
        if (final_x > half) final_x = half; else if (final_x < -half) final_x = -half;
        if (final_z > half) final_z = half; else if (final_z < -half) final_z = -half;
        e->x = final_x;
        e->z = final_z;

        /* 8. Contact detection (on current (final) position). */
        if (fuel <= cfg->fuel_min && e->x * e->x + e->z * e->z <= reach2)
            res.contact = 1u;

        /* 9. Harass + catch detection: enemy within reach of the player
         *    siphons fuel in sim_tick and is the M9 catch candidate. Catch is
         *    independent of fuel, light and campfire contact; ascending scan
         *    naturally yields the lowest alive slot. */
        const f32 pdx = e->x - player_x;
        const f32 pdz = e->z - player_z;
        if (pdx * pdx + pdz * pdz <= reach2) {
            res.harass_count++;
            if (res.player_catch == 0u || i < res.catch_slot) {
                res.player_catch = 1u;
                res.catch_slot = i;
            }
        }
    }

    for (u32 i = 0u; i < count; i++) {
        if (enemies[i].alive)
            res.alive_count++;
    }
    return res;
}
