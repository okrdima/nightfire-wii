/* spark.c — deterministic spark burst + particle update (M3, FR-019).
 *
 * Emission uses a function-local CoreRng seeded from the deterministic tick
 * counter and ring head, so no RNG state has to live in GoldfishContext and
 * fresh sessions always start from the same stream. No heap, no globals,
 * no wall-clock access, no ElephantState writes.
 */
#include "spark.h"

#include <math.h>
#include <string.h>

#define NF_TWO_PI 6.28318530717958647692f
#define NF_SPARK_UPWARD_FRACTION 0.75f
#define NF_SPARK_SEED_CONST 0x53504152u /* "SPAR" */

#include "rng.h"

static f32 nf_lerp(f32 a, f32 b, f32 t) {
    return a + (b - a) * t;
}

void spark_emit_burst(GoldfishContext *gc, const BalanceConfig *cfg) {
    if (gc == 0 || cfg == 0 || cfg->spark_burst_count == 0u)
        return;

    CoreRng rng;
    const u32 seed = (u32)(gc->telemetry.tick_index & 0xFFFFFFFFu) *
                         0x9E3779B9u ^
                     (gc->spark_head * 0x85EBCA6Bu) ^ NF_SPARK_SEED_CONST;
    core_rng_seed(&rng, seed);

    for (u32 i = 0u; i < cfg->spark_burst_count; i++) {
        Spark *s = &gc->sparks[gc->spark_head];
        memset(s, 0, sizeof *s); /* deterministic slot incl. padding */

        const f32 dir = core_rng_next_f32(&rng) * NF_TWO_PI;
        const f32 speed = nf_lerp(cfg->spark_speed_min, cfg->spark_speed_max,
                                  core_rng_next_f32(&rng));
        const f32 jitter_angle = core_rng_next_f32(&rng) * NF_TWO_PI;
        const f32 jitter_r = core_rng_next_f32(&rng) * cfg->spark_spawn_radius;

        s->x = cosf(jitter_angle) * jitter_r;
        s->y = cfg->spark_spawn_y;
        s->z = sinf(jitter_angle) * jitter_r;
        s->vx = cosf(dir) * speed;
        s->vy = speed * NF_SPARK_UPWARD_FRACTION;
        s->vz = sinf(dir) * speed;
        s->life_sec = nf_lerp(cfg->spark_life_min_sec,
                              cfg->spark_life_max_sec,
                              core_rng_next_f32(&rng));
        s->active = 1u;

        gc->spark_head = (gc->spark_head + 1u) % MAX_PARTICLES;
    }
}

void spark_update(GoldfishContext *gc, const BalanceConfig *cfg) {
    if (gc == 0 || cfg == 0)
        return;

    for (u32 i = 0u; i < MAX_PARTICLES; i++) {
        Spark *s = &gc->sparks[i];
        if (!s->active)
            continue;

        s->life_sec -= SIM_DT_SEC;
        if (s->life_sec <= 0.0f) {
            memset(s, 0, sizeof *s); /* slot free; no residue */
            continue;
        }

        s->x += s->vx * SIM_DT_SEC;
        s->y += s->vy * SIM_DT_SEC;
        s->z += s->vz * SIM_DT_SEC;
        s->vy -= cfg->spark_gravity * SIM_DT_SEC;
        if (s->y < 0.0f) {
            s->y = 0.0f;
            s->vy = 0.0f;
        }
    }
}

u32 spark_active_count(const GoldfishContext *gc) {
    u32 n = 0u;
    if (gc == 0)
        return 0u;
    for (u32 i = 0u; i < MAX_PARTICLES; i++) {
        if (gc->sparks[i].active)
            n++;
    }
    return n;
}
