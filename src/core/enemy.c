/* enemy.c — deterministic enemy spawn, fuel-scaled approach, light/flashlight
 * interactions and session-end contact (M4, FR-022..FR-024, research D2–D6).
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
        out[i].alive = 1u;
    }
    return want;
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
                             const BalanceConfig *cfg) {
    EnemyTickResult res;
    res.contact = 0u;
    res.alive_count = 0u;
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

    for (u32 i = 0u; i < count; i++) {
        Enemy *e = &enemies[i];
        if (!e->alive)
            continue;

        const f32 sx = e->x;
        const f32 sz = e->z;
        e->approach_rate = rate;

        /* 1. Approach the campfire origin (never overshoot). */
        f32 p0x = sx;
        f32 p0z = sz;
        const f32 sd2 = sx * sx + sz * sz;
        if (sd2 > 0.0f) {
            const f32 sd = sqrtf(sd2);
            if (approach_step >= sd) {
                p0x = 0.0f;
                p0z = 0.0f;
            } else {
                p0x = sx - (sx / sd) * approach_step;
                p0z = sz - (sz / sd) * approach_step;
            }
        }

        /* 2. Flashlight candidate: test the start-of-tick position, push P0
         *    directly away from the flashlight origin (cone.dir fallback if
         *    the enemy is exactly at the origin). */
        bool has_f = false;
        f32 fx = 0.0f;
        f32 fz = 0.0f;
        if (flashlight != 0 && flashlight->active &&
            flashlight_contains(flashlight, sx, sz)) {
            f32 ox = sx - flashlight->origin_x;
            f32 oz = sz - flashlight->origin_z;
            const f32 om2 = ox * ox + oz * oz;
            if (om2 > 1e-12f) {
                const f32 om = sqrtf(om2);
                ox /= om;
                oz /= om;
            } else {
                ox = flashlight->dir_x;
                oz = flashlight->dir_z;
            }
            fx = p0x + ox * flashlight_step;
            fz = p0z + oz * flashlight_step;
            has_f = true;
        }

        /* 3. Light candidate: tested on the approach-only base P0. Destroy
         *    mode takes precedence over any flashlight effect. */
        bool has_l = false;
        f32 lx = 0.0f;
        f32 lz = 0.0f;
        if (light_on) {
            const f32 pd2 = p0x * p0x + p0z * p0z;
            if (pd2 < light_r * light_r) {
                if (destroy) {
                    e->alive = 0u;
                    e->x = 0.0f;
                    e->z = 0.0f;
                    continue;
                }
                const f32 pd = sqrtf(pd2);
                if (pd > 0.0f) {
                    lx = (p0x / pd) * light_r;
                    lz = (p0z / pd) * light_r;
                } else {
                    lx = light_r;
                    lz = 0.0f;
                }
                has_l = true;
            }
        }

        /* 4. Composition (D6): max effect wins; tie favors campfire light.
         *    Candidates are never summed. */
        f32 nx = p0x;
        f32 nz = p0z;
        if (has_l && has_f) {
            const f32 dl2 = lx * lx + lz * lz;
            const f32 df2 = fx * fx + fz * fz;
            if (dl2 >= df2) {
                nx = lx;
                nz = lz;
            } else {
                nx = fx;
                nz = fz;
            }
        } else if (has_l) {
            nx = lx;
            nz = lz;
        } else if (has_f) {
            nx = fx;
            nz = fz;
        }

        /* 5. World clamp. */
        if (nx > half)
            nx = half;
        else if (nx < -half)
            nx = -half;
        if (nz > half)
            nz = half;
        else if (nz < -half)
            nz = -half;
        e->x = nx;
        e->z = nz;

        /* 6. Session-end contact: fuel_min and inside reach radius. */
        if (fuel <= cfg->fuel_min && nx * nx + nz * nz <= reach2)
            res.contact = 1u;
    }

    for (u32 i = 0u; i < count; i++) {
        if (enemies[i].alive)
            res.alive_count++;
    }
    return res;
}
