/* M4 shadows & audio suite — FR-022..FR-028, SC-013/014/016 (host-only,
 * native clang, zero devkitPro dependencies).
 *
 * Covers seeded enemy spawn, monotonic fuel→approach scaling, light
 * repel/destroy, flashlight cone geometry and composition, session-end
 * contact latch, deterministic enemy simulation, audio event emission /
 * ordering / ring wrap, proximity tiers and intervals, fire-out latch, and
 * derived audio bed intensities.
 */
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "test_harness.h"

#include "audio.h"
#include "audio_events.h"
#include "balance_config.h"
#include "campfire_light.h"
#include "core_types.h"
#include "elephant_state.h"
#include "enemy.h"
#include "flashlight.h"
#include "goldfish_ctx.h"
#include "sim.h"
#include "wood_gathering.h"

#define NF_PI 3.14159265358979323846f
#define NF_DEG2RAD (NF_PI / 180.0f)

static void clear_props(ElephantState *es) {
    memset(es->static_props, 0, sizeof es->static_props);
}

static void add_prop(ElephantState *es, u32 idx, f32 x, f32 z, u16 kind) {
    es->static_props[idx].x = x;
    es->static_props[idx].z = z;
    es->static_props[idx].kind = kind;
    es->static_props[idx].active = 1u;
}

static FlashlightCone make_cone(f32 ox, f32 oz, f32 ax, f32 az,
                                const BalanceConfig *cfg) {
    return flashlight_cone_from_aim(ox, oz, ax, az, true, cfg);
}

static void set_one_enemy(ElephantState *es, f32 x, f32 z) {
    memset(es->enemies, 0, sizeof es->enemies);
    es->enemies[0].x = x;
    es->enemies[0].z = z;
    es->enemies[0].alive = 1u;
    es->enemy_count = 1u;
}

static u32 count_cue_in_ring(const GoldfishContext *gc, u32 cue) {
    AudioEvent evs[MAX_AUDIO_EVENTS];
    const u32 n = audio_events_after(gc, 0u, evs, (u32)MAX_AUDIO_EVENTS);
    u32 c = 0u;
    for (u32 i = 0u; i < n; i++) {
        if (evs[i].cue == cue)
            c++;
    }
    return c;
}

/* ---- M9 shape pin: EnemyTickResult -------------------------------------- */

TEST(test_enemy_tick_result_layout) {
    ASSERT_EQ_INT(16, (int)sizeof(EnemyTickResult));
    ASSERT_EQ_INT(0, (int)offsetof(EnemyTickResult, alive_count));
    ASSERT_EQ_INT(4, (int)offsetof(EnemyTickResult, harass_count));
    ASSERT_EQ_INT(8, (int)offsetof(EnemyTickResult, catch_slot));
    ASSERT_EQ_INT(12, (int)offsetof(EnemyTickResult, contact));
    ASSERT_EQ_INT(13, (int)offsetof(EnemyTickResult, player_catch));
    ASSERT_EQ_INT(14, (int)offsetof(EnemyTickResult, pad));
}

/* ---- US1 / FR-022: seeded enemy spawn ----------------------------------- */

TEST(test_enemy_spawn_deterministic_and_outside_light) {
    const BalanceConfig cfg = balance_config_default();
    Enemy a[MAX_ENEMIES];
    Enemy b[MAX_ENEMIES];
    Enemy c[MAX_ENEMIES];

    const u32 na = enemy_spawn_generate(a, 0x12345678u, &cfg, 18.0f);
    const u32 nb = enemy_spawn_generate(b, 0x12345678u, &cfg, 18.0f);
    const u32 nc = enemy_spawn_generate(c, 0x9E3779B9u, &cfg, 18.0f);

    ASSERT_EQ_U32(cfg.enemy_count, na);
    ASSERT_EQ_U32(na, nb);
    ASSERT_EQ_U32(na, nc);
    ASSERT_TRUE(na <= (u32)MAX_ENEMIES);
    ASSERT_TRUE(na <= (u32)(MAX_VISIBLE - 1));
    ASSERT_MEM_EQ(a, b, sizeof a); /* same seed => bit-identical spawn */
    ASSERT_TRUE(memcmp(a, c, sizeof a) != 0); /* seeds diverge */

    const f32 light = 18.0f;
    const f32 min_r = cfg.enemy_spawn_min_radius;
    const f32 max_r = cfg.enemy_spawn_max_radius;
    const f32 half = cfg.world_half_size;
    for (u32 i = 0u; i < na; i++) {
        ASSERT_EQ_INT(1, (int)a[i].alive);
        ASSERT_EQ_INT(0, (int)a[i].approach_rate);
        const f32 r2 = a[i].x * a[i].x + a[i].z * a[i].z;
        const f32 r = sqrtf(r2);
        ASSERT_TRUE(r >= light - 1e-3f);
        ASSERT_TRUE(r >= min_r - 1e-3f);
        ASSERT_TRUE(r <= max_r + 1e-3f);
        ASSERT_TRUE(a[i].x >= -half && a[i].x <= half);
        ASSERT_TRUE(a[i].z >= -half && a[i].z <= half);
    }
    /* Tail beyond returned count is zero-filled. */
    for (u32 i = na; i < (u32)MAX_ENEMIES; i++) {
        ASSERT_EQ_F(0.0f, a[i].x);
        ASSERT_EQ_F(0.0f, a[i].z);
        ASSERT_EQ_INT(0, (int)a[i].approach_rate);
        ASSERT_EQ_INT(0, (int)a[i].alive);
    }
}

TEST(test_enemy_spawn_tunables_capacity_and_clamps) {
    BalanceConfig cfg = balance_config_default();

    /* Spawn band comes from BalanceConfig. */
    cfg.enemy_count = 8u;
    cfg.enemy_spawn_min_radius = 5.0f;
    cfg.enemy_spawn_max_radius = 6.0f;
    Enemy out[MAX_ENEMIES];
    u32 n = enemy_spawn_generate(out, 42u, &cfg, 0.0f);
    ASSERT_EQ_U32(8u, n);
    for (u32 i = 0u; i < n; i++) {
        const f32 r = sqrtf(out[i].x * out[i].x + out[i].z * out[i].z);
        ASSERT_TRUE(r >= 5.0f - 1e-3f && r <= 6.0f + 1e-3f);
        ASSERT_EQ_INT(1, (int)out[i].alive);
    }

    /* Spawn radius is clamped to at least the light radius. */
    cfg.enemy_spawn_min_radius = 2.0f;
    cfg.enemy_spawn_max_radius = 3.0f;
    n = enemy_spawn_generate(out, 43u, &cfg, 10.0f);
    ASSERT_EQ_U32(8u, n);
    for (u32 i = 0u; i < n; i++) {
        const f32 r = sqrtf(out[i].x * out[i].x + out[i].z * out[i].z);
        ASSERT_TRUE(r >= 10.0f - 1e-3f);
    }

    /* Spawn radius is clamped to world_half_size. */
    cfg.enemy_spawn_min_radius = 50.0f;
    cfg.enemy_spawn_max_radius = 60.0f;
    cfg.world_half_size = 30.0f;
    n = enemy_spawn_generate(out, 44u, &cfg, 0.0f);
    for (u32 i = 0u; i < n; i++) {
        ASSERT_TRUE(out[i].x >= -30.0f && out[i].x <= 30.0f);
        ASSERT_TRUE(out[i].z >= -30.0f && out[i].z <= 30.0f);
        const f32 r = sqrtf(out[i].x * out[i].x + out[i].z * out[i].z);
        ASSERT_TRUE(r <= 30.0f + 1e-3f);
    }

    /* Capacity clamp: never exceeds MAX_ENEMIES or MAX_VISIBLE-1. */
    cfg = balance_config_default();
    cfg.enemy_count = 1000u;
    n = enemy_spawn_generate(out, 1u, &cfg, 18.0f);
    ASSERT_TRUE(n <= (u32)MAX_ENEMIES);
    ASSERT_TRUE(n <= (u32)(MAX_VISIBLE - 1));
    ASSERT_EQ_U32((u32)MAX_ENEMIES, n);
    for (u32 i = n; i < (u32)MAX_ENEMIES; i++)
        ASSERT_EQ_INT(0, (int)out[i].alive);

    /* Zero desired count: fully zeroed output, count 0. */
    cfg.enemy_count = 0u;
    memset(out, 0xAA, sizeof out);
    n = enemy_spawn_generate(out, 1u, &cfg, 18.0f);
    ASSERT_EQ_U32(0u, n);
    Enemy zero[MAX_ENEMIES];
    memset(zero, 0, sizeof zero);
    ASSERT_MEM_EQ(zero, out, sizeof out);
}

TEST(test_elephant_state_init_spawns_seeded_enemies) {
    const u32 seeds[4] = {0u, 1u, 0x12345678u, UINT32_MAX};
    for (int s = 0; s < 4; s++) {
        ElephantState es;
        elephant_state_init(&es, seeds[s]);
        const BalanceConfig *cfg = &es.balance;
        ASSERT_EQ_U32(cfg->enemy_count, es.enemy_count);
        ASSERT_TRUE(es.enemy_count <= (u32)MAX_ENEMIES);
        const f32 light_r =
            campfire_light_from_fuel(es.campfire_fuel, cfg).radius;
        for (u32 i = 0u; i < es.enemy_count; i++) {
            ASSERT_EQ_INT(1, (int)es.enemies[i].alive);
            const f32 r2 = es.enemies[i].x * es.enemies[i].x +
                           es.enemies[i].z * es.enemies[i].z;
            ASSERT_TRUE(r2 >= (light_r - 1e-3f) * (light_r - 1e-3f));
        }
    }

    ElephantState a;
    ElephantState b;
    elephant_state_init(&a, 0xABCDEF01u);
    elephant_state_init(&b, 0xABCDEF01u);
    ASSERT_MEM_EQ(&a, &b, sizeof a);
}

TEST(test_enemy_spawn_apply_writes_only_enemy_fields) {
    ElephantState es;
    elephant_state_init(&es, 0x55AA55AAu);
    es.best_times[GAME_MODE_SURVIVAL] = 12.5f;
    es.session_time_sec = 4.25f;
    es.campfire_fuel = 33.0f;
    es.static_props[3].x = 1.0f;
    es.static_props[3].z = 2.0f;
    es.static_props[3].active = 1u;

    const ElephantState before = es;
    enemy_spawn_apply(&es);

    ASSERT_EQ_U32(before.world_seed, es.world_seed);
    ASSERT_MEM_EQ(before.best_times, es.best_times, sizeof before.best_times);
    ASSERT_EQ_F(before.session_time_sec, es.session_time_sec);
    ASSERT_EQ_F(before.campfire_fuel, es.campfire_fuel);
    ASSERT_MEM_EQ(&before.balance, &es.balance, sizeof es.balance);
    ASSERT_MEM_EQ(before.static_props, es.static_props,
                  sizeof es.static_props);
    ASSERT_EQ_U32(es.balance.enemy_count, es.enemy_count);
}

/* ---- US1 / FR-023: approach rate scales monotonically with fuel -------- */

TEST(test_enemy_approach_rate_endpoints_and_monotonicity) {
    const BalanceConfig cfg = balance_config_default();
    ASSERT_EQ_F(cfg.enemy_approach_rate_max,
                enemy_approach_rate(cfg.fuel_min, &cfg));
    ASSERT_EQ_F(cfg.enemy_approach_rate_min,
                enemy_approach_rate(cfg.fuel_max, &cfg));
    ASSERT_NEAR(0.5f * (cfg.enemy_approach_rate_min +
                        cfg.enemy_approach_rate_max),
                (double)enemy_approach_rate(0.5f * (cfg.fuel_min + cfg.fuel_max),
                                            &cfg),
                1e-5);

    /* Clamping outside [fuel_min, fuel_max]. */
    ASSERT_EQ_F(cfg.enemy_approach_rate_max,
                enemy_approach_rate(-25.0f, &cfg));
    ASSERT_EQ_F(cfg.enemy_approach_rate_min,
                enemy_approach_rate(250.0f, &cfg));

    /* Monotonically non-increasing with increasing fuel (increasing as fuel
     * drops). */
    f32 prev = enemy_approach_rate(cfg.fuel_min, &cfg);
    for (int i = 1; i <= 100; i++) {
        const f32 r = enemy_approach_rate((f32)i * 0.01f *
                                              (cfg.fuel_max - cfg.fuel_min) +
                                          cfg.fuel_min,
                                          &cfg);
        ASSERT_TRUE(r <= prev + 1e-6f);
        prev = r;
    }
    ASSERT_TRUE(enemy_approach_rate(10.0f, &cfg) >
                enemy_approach_rate(90.0f, &cfg));

    /* Custom endpoints are honored. */
    BalanceConfig custom = cfg;
    custom.enemy_approach_rate_min = 0.5f;
    custom.enemy_approach_rate_max = 3.5f;
    ASSERT_EQ_F(3.5f, enemy_approach_rate(custom.fuel_min, &custom));
    ASSERT_EQ_F(0.5f, enemy_approach_rate(custom.fuel_max, &custom));
}

/* ---- US1: light interaction, session end, SC-013 ------------------------ */

TEST(test_enemy_light_repel_and_destroy_modes) {
    BalanceConfig cfg = balance_config_default();
    cfg.enemy_approach_rate_min = 0.0f;
    cfg.enemy_approach_rate_max = 0.0f;

    Enemy enemies[MAX_ENEMIES];
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 4.9f;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;
    enemies[1].x = 5.0f; /* exactly on light boundary: not inside */
    enemies[1].z = 0.0f;
    enemies[1].alive = 1u;

    /* Repel mode: strictly-inside enemy is projected out to light radius. */
    EnemyTickResult r = enemy_update(enemies, 2u, 50.0f, 5.0f, 0, &cfg, 0.0f, 0.0f);
    ASSERT_EQ_INT(1, (int)enemies[0].alive);
    ASSERT_NEAR(5.0f, enemies[0].x, 1e-4);
    ASSERT_NEAR(0.0f, enemies[0].z, 1e-4);
    ASSERT_EQ_INT(1, (int)enemies[1].alive);
    ASSERT_EQ_F(5.0f, enemies[1].x); /* boundary not inside */
    ASSERT_EQ_U32(2u, r.alive_count);
    ASSERT_EQ_U32(0u, r.contact);

    /* Destroy mode: inside enemy dies and is zeroed; outside survives. */
    cfg.enemy_light_mode = ENEMY_LIGHT_MODE_DESTROY;
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 3.0f;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;
    enemies[1].x = 10.0f;
    enemies[1].z = 0.0f;
    enemies[1].alive = 1u;
    r = enemy_update(enemies, 2u, 50.0f, 5.0f, 0, &cfg, 0.0f, 0.0f);
    ASSERT_EQ_INT(0, (int)enemies[0].alive);
    ASSERT_EQ_F(0.0f, enemies[0].x);
    ASSERT_EQ_F(0.0f, enemies[0].z);
    ASSERT_EQ_INT(1, (int)enemies[1].alive);
    ASSERT_EQ_U32(1u, r.alive_count);
    ASSERT_EQ_U32(0u, r.contact);
}

TEST(test_enemy_grid_movement_axis_aligned_and_targets_player) {
    BalanceConfig cfg = balance_config_default();
    cfg.enemy_approach_rate_min = 2.0f;
    cfg.enemy_approach_rate_max = 2.0f;
    cfg.enemy_light_mode = ENEMY_LIGHT_MODE_REPEL;
    cfg.world_half_size = 30.0f;

    Enemy enemies[MAX_ENEMIES];
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 10.0f;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;

    /* Player straight north of the enemy: initial direction must target the
     * player (+Z), not the origin (-X). */
    EnemyTickResult r = enemy_update(enemies, 1u, 50.0f, 0.0f, 0, &cfg,
                                     10.0f, 10.0f);
    ASSERT_EQ_U32(1u, r.alive_count);
    ASSERT_EQ_U32(0u, r.contact);
    ASSERT_EQ_INT((int)ENEMY_DIR_NORTH, (int)enemies[0].dir);
    ASSERT_EQ_F(10.0f, enemies[0].x);
    ASSERT_TRUE(enemies[0].z > 0.0f);
    ASSERT_NEAR(2.0f * SIM_DT_SEC, enemies[0].z, 1e-5f);

    /* Each tick moves along exactly one axis, even across junctions. */
    enemies[0].x = 0.0f;
    enemies[0].z = 0.0f;
    enemies[0].dir = ENEMY_DIR_NONE;
    for (int i = 0; i < 240; i++) {
        const f32 px = enemies[0].x;
        const f32 pz = enemies[0].z;
        r = enemy_update(enemies, 1u, 50.0f, 0.0f, 0, &cfg, 7.3f, -5.1f);
        ASSERT_EQ_U32(1u, r.alive_count);
        ASSERT_TRUE(enemies[0].dir >= ENEMY_DIR_NORTH &&
                    enemies[0].dir <= ENEMY_DIR_WEST);
        const bool x_moved = enemies[0].x != px;
        const bool z_moved = enemies[0].z != pz;
        if (x_moved || z_moved)
            ASSERT_FALSE(x_moved && z_moved);
    }
    ASSERT_TRUE(enemies[0].x != 0.0f || enemies[0].z != 0.0f);
}

TEST(test_enemy_grid_junction_favors_forward_and_avoids_reversal) {
    BalanceConfig cfg = balance_config_default();
    cfg.enemy_approach_rate_min = 6.0f; /* 0.1 units/tick at 60 Hz */
    cfg.enemy_approach_rate_max = 6.0f;
    cfg.world_half_size = 30.0f;

    Enemy enemies[MAX_ENEMIES];
    const f32 step = 6.0f * SIM_DT_SEC;
    const f32 z_before = 2.0f - 0.5f * step;

    /* Moving north across the z=2 junction toward a player due north: keep
     * favoring the current direction. */
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 0.0f;
    enemies[0].z = z_before;
    enemies[0].dir = ENEMY_DIR_NORTH;
    enemies[0].alive = 1u;
    enemy_update(enemies, 1u, 50.0f, 0.0f, 0, &cfg, 0.0f, 20.0f);
    ASSERT_EQ_INT((int)ENEMY_DIR_NORTH, (int)enemies[0].dir);
    ASSERT_EQ_F(0.0f, enemies[0].x);
    ASSERT_NEAR(z_before + step, enemies[0].z, 1e-5f);

    /* Player to the east of the junction: turn toward the player. */
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 0.0f;
    enemies[0].z = z_before;
    enemies[0].dir = ENEMY_DIR_NORTH;
    enemies[0].alive = 1u;
    enemy_update(enemies, 1u, 50.0f, 0.0f, 0, &cfg, 10.0f, 2.0f);
    ASSERT_EQ_INT((int)ENEMY_DIR_EAST, (int)enemies[0].dir);
    ASSERT_NEAR(step, enemies[0].x, 1e-5f);
    ASSERT_EQ_F(z_before, enemies[0].z);

    /* Player directly behind: never immediately reverse south; take a
     * perpendicular turn instead. */
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 0.0f;
    enemies[0].z = z_before;
    enemies[0].dir = ENEMY_DIR_NORTH;
    enemies[0].alive = 1u;
    enemy_update(enemies, 1u, 50.0f, 0.0f, 0, &cfg, 0.0f, -20.0f);
    ASSERT_TRUE(enemies[0].dir == ENEMY_DIR_EAST ||
                enemies[0].dir == ENEMY_DIR_WEST);
    ASSERT_EQ_F(z_before, enemies[0].z);
    ASSERT_NEAR(step, fabsf(enemies[0].x), 1e-5f);
}

TEST(test_sim_stoke_repels_enemy_same_tick) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = 10.0f;
    set_one_enemy(&es, 4.0f, 0.0f);
    gc.carried_kinds[0] = WOOD_KIND_LOG;
    gc.carried_count = 1u;

    SimInput in;
    memset(&in, 0, sizeof in);
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);

    const f32 R = gc.campfire_light.radius;
    ASSERT_TRUE(R > 7.0f && R < 7.3f); /* +30 log relights the same tick */
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_INT(1, (int)es.enemies[0].alive);
    ASSERT_NEAR(R, es.enemies[0].x, 1e-3);
    ASSERT_NEAR(0.0f, es.enemies[0].z, 1e-3);
}

TEST(test_contact_only_at_fuel_min_and_reach_boundary_inclusive) {
    BalanceConfig cfg = balance_config_default();
    cfg.enemy_approach_rate_min = 0.0f;
    cfg.enemy_approach_rate_max = 0.0f;
    Enemy enemies[MAX_ENEMIES];
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 0.0f;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;

    /* Fuel above fuel_min: contact never triggers. */
    EnemyTickResult r = enemy_update(enemies, 1u, 50.0f, 0.0f, 0, &cfg, 0.0f, 0.0f);
    ASSERT_EQ_U32(0u, r.contact);

    /* Fuel at fuel_min: inside reach triggers exactly at the boundary. */
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = cfg.enemy_reach_radius;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;
    r = enemy_update(enemies, 1u, cfg.fuel_min, 0.0f, 0, &cfg, 0.0f, 0.0f);
    ASSERT_EQ_U32(1u, r.contact);

    /* Just outside reach does not trigger. */
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = cfg.enemy_reach_radius + 0.1f;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;
    r = enemy_update(enemies, 1u, cfg.fuel_min, 0.0f, 0, &cfg, 0.0f, 0.0f);
    ASSERT_EQ_U32(0u, r.contact);
}

TEST(test_sc013_session_ends_within_worst_case_and_freezes) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = es.balance.fuel_min;

    SimInput in;
    memset(&in, 0, sizeof in);
    const u32 max_ticks =
        (u32)(es.balance.enemy_worst_case_sec * (f32)es.balance.tick_hz);
    u32 ticks = 0u;
    while (!gc.session_over && ticks < max_ticks) {
        sim_tick(&es, &gc, &in);
        ticks++;
    }
    ASSERT_TRUE(gc.session_over == 1u);
    ASSERT_TRUE(ticks < max_ticks); /* within PRD worst-case 60 s */

    /* After session end enemy simulation is skipped and bit-frozen. */
    Enemy snap[MAX_ENEMIES];
    memcpy(snap, es.enemies, sizeof snap);
    for (int i = 0; i < 120; i++)
        sim_tick(&es, &gc, &in);
    ASSERT_TRUE(gc.session_over == 1u);
    ASSERT_MEM_EQ(snap, es.enemies, sizeof snap);
}

TEST(test_sc013_well_stoked_session_delays_threat_past_worst_case) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);

    const u32 ticks =
        2u * (u32)(es.balance.enemy_worst_case_sec * (f32)es.balance.tick_hz);
    for (u32 t = 0u; t < ticks; t++) {
        if ((t % (u32)es.balance.tick_hz) == 0u)
            es.campfire_fuel = es.balance.fuel_max; /* stoked every second */
        sim_tick(&es, &gc, &in);
    }
    ASSERT_EQ_U32(0u, gc.session_over);
    ASSERT_TRUE(es.enemy_count > 0u);
    for (u32 i = 0u; i < es.enemy_count; i++)
        ASSERT_EQ_INT(1, (int)es.enemies[i].alive);
}

/* ---- SC-014: deterministic enemies over a 60 s fuel series -------------- */

TEST(test_sc014_enemy_positions_bit_identical_over_60_seconds) {
    ElephantState a;
    ElephantState b;
    elephant_state_init(&a, 0x0BADF00Du);
    elephant_state_init(&b, 0x0BADF00Du);

    const BalanceConfig *cfg = &a.balance;

    /* Deterministic 60 s fuel series: sawtooth drain with scripted stokes so
     * positions stay non-trivial and the flashlight alternates across them. */
    for (u32 t = 0u; t < 3600u; t++) {
        f32 fuel = 100.0f - (f32)(t % 600u) * (85.0f / 600.0f);
        if (fuel < 15.0f)
            fuel = 15.0f;
        const f32 light_r = campfire_light_from_fuel(fuel, cfg).radius;
        const FlashlightCone cone = make_cone(0.0f, 0.0f, 10.0f,
                                              (t % 240u < 120u) ? 2.0f : -2.0f,
                                              cfg);
        const EnemyTickResult ra = enemy_update(a.enemies, a.enemy_count,
                                                fuel, light_r, &cone, cfg,
                                                0.0f, 0.0f);
        const EnemyTickResult rb = enemy_update(b.enemies, b.enemy_count,
                                                fuel, light_r, &cone, cfg,
                                                0.0f, 0.0f);
        ASSERT_EQ_U32(ra.alive_count, rb.alive_count);
        ASSERT_EQ_U32(ra.contact, rb.contact);
        ASSERT_MEM_EQ(a.enemies, b.enemies, sizeof a.enemies);
    }

    /* End state is still bit-identical after 3,600 ticks (SC-014). */
    ASSERT_MEM_EQ(a.enemies, b.enemies, sizeof a.enemies);
    bool non_origin = false;
    for (u32 i = 0u; i < a.enemy_count; i++) {
        if (a.enemies[i].x != 0.0f || a.enemies[i].z != 0.0f)
            non_origin = true;
    }
    ASSERT_TRUE(non_origin);
}

/* ---- US2 / FR-024: flashlight cone geometry ----------------------------- */

TEST(test_flashlight_cone_geometry_and_boundaries) {
    const BalanceConfig cfg = balance_config_default();

    /* Inactive aim cases: invalid flag, degenerate aim, or tiny vector. */
    FlashlightCone c = flashlight_cone_from_aim(0.0f, 0.0f, 10.0f, 0.0f,
                                                false, &cfg);
    ASSERT_EQ_INT(0, (int)c.active);
    ASSERT_EQ_F(0.0f, c.dir_x);
    ASSERT_EQ_F(0.0f, c.dir_z);

    c = flashlight_cone_from_aim(2.0f, 3.0f, 2.0f, 3.0f, true, &cfg);
    ASSERT_EQ_INT(0, (int)c.active);

    c = flashlight_cone_from_aim(0.0f, 0.0f,
                                 0.5f * FLASHLIGHT_AIM_EPSILON, 0.0f, true,
                                 &cfg);
    ASSERT_EQ_INT(0, (int)c.active);

    c = flashlight_cone_from_aim(0.0f, 0.0f, 2.0f * FLASHLIGHT_AIM_EPSILON,
                                 0.0f, true, &cfg);
    ASSERT_EQ_INT(1, (int)c.active);
    ASSERT_NEAR(1.0f, c.dir_x, 1e-6);
    ASSERT_NEAR(0.0f, c.dir_z, 1e-6);

    c = flashlight_cone_from_aim(0.0f, 0.0f, 10.0f, 0.0f, true, 0);
    ASSERT_EQ_INT(0, (int)c.active);

    /* Active cone from origin aimed +X. */
    c = make_cone(0.0f, 0.0f, 10.0f, 0.0f, &cfg);
    ASSERT_EQ_INT(1, (int)c.active);
    ASSERT_EQ_F(cfg.flashlight_range, c.range);
    ASSERT_EQ_F(cfg.flashlight_cos_half_angle, c.cos_half_angle);

    /* Range boundaries are inclusive. */
    ASSERT_TRUE(flashlight_contains(&c, cfg.flashlight_range, 0.0f));
    ASSERT_FALSE(flashlight_contains(&c, cfg.flashlight_range + 0.01f, 0.0f));
    /* Origin counts as inside the active cone. */
    ASSERT_TRUE(flashlight_contains(&c, 0.0f, 0.0f));
    /* Behind the cone is outside. */
    ASSERT_FALSE(flashlight_contains(&c, -1.0f, 0.0f));

    /* Half-angle boundaries: 24 deg inside, 26 deg outside (25 deg edge). */
    const f32 r = 10.0f;
    ASSERT_TRUE(flashlight_contains(&c, r * cosf(24.0f * NF_DEG2RAD),
                                    r * sinf(24.0f * NF_DEG2RAD)));
    ASSERT_FALSE(flashlight_contains(&c, r * cosf(26.0f * NF_DEG2RAD),
                                     r * sinf(26.0f * NF_DEG2RAD)));

    /* Explicit half-angle boundary check with an exact binary cosine: with
     * cos=0.5 (60 deg) a point along +X is inside and a steeper point is out. */
    BalanceConfig wide = cfg;
    wide.flashlight_cos_half_angle = 0.5f;
    const FlashlightCone wc = make_cone(0.0f, 0.0f, 10.0f, 0.0f, &wide);
    ASSERT_TRUE(flashlight_contains(&wc, 1.0f, 0.0f));
    ASSERT_FALSE(flashlight_contains(&wc, 0.4f, 1.0f));

    /* Inactive / null cones never contain anything. */
    const FlashlightCone off =
        flashlight_cone_from_aim(0.0f, 0.0f, 10.0f, 0.0f, false, &cfg);
    ASSERT_FALSE(flashlight_contains(&off, 1.0f, 0.0f));
    ASSERT_FALSE(flashlight_contains(0, 0.0f, 0.0f));

    /* Player wrapper is pure and read-only. */
    PlayerTransform p;
    memset(&p, 0, sizeof p);
    p.pos_x = 1.0f;
    p.pos_z = 2.0f;
    p.aim_x = 4.0f;
    p.aim_z = 2.0f;
    p.aim_valid = true;
    const PlayerTransform p_before = p;
    const FlashlightCone pc = flashlight_cone_from_player(&p, &cfg);
    ASSERT_EQ_INT(1, (int)pc.active);
    ASSERT_NEAR(1.0f, pc.dir_x, 1e-6);
    ASSERT_NEAR(0.0f, pc.dir_z, 1e-6);
    ASSERT_MEM_EQ(&p_before, &p, sizeof p);
    p.aim_valid = false;
    ASSERT_EQ_INT(0,
                  (int)flashlight_cone_from_player(&p, &cfg).active);
    ASSERT_EQ_INT(0, (int)flashlight_cone_from_player(0, &cfg).active);
}

TEST(test_flashlight_repels_only_inside_cone_with_configured_force) {
    BalanceConfig cfg = balance_config_default();
    cfg.enemy_approach_rate_min = 0.0f;
    cfg.enemy_approach_rate_max = 0.0f;
    cfg.flashlight_range = 5.0f;
    cfg.flashlight_repel_speed = 6.0f;

    const FlashlightCone cone = make_cone(0.0f, 0.0f, 5.0f, 0.0f, &cfg);
    Enemy enemies[MAX_ENEMIES];
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 5.0f; /* inclusive range boundary -> inside */
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;
    enemies[1].x = 5.01f; /* outside range -> unaffected */
    enemies[1].z = 0.0f;
    enemies[1].alive = 1u;
    enemies[2].x = 2.0f; /* inside range but outside half-angle */
    enemies[2].z = 4.0f;
    enemies[2].alive = 1u;

    const f32 step = cfg.flashlight_repel_speed * SIM_DT_SEC;
    EnemyTickResult r = enemy_update(enemies, 3u, 100.0f, 0.0f, &cone, &cfg,
                                     0.0f, 0.0f);
    ASSERT_EQ_U32(3u, r.alive_count);
    ASSERT_NEAR(5.0f + step, enemies[0].x, 1e-4);
    ASSERT_NEAR(0.0f, enemies[0].z, 1e-4);
    ASSERT_EQ_F(5.01f, enemies[1].x);
    ASSERT_EQ_F(4.0f, enemies[2].z);
    ASSERT_EQ_F(2.0f, enemies[2].x);

    /* Repulsion works at fuel 0 with no campfire light: default speed beats
     * the fuel-0 approach rate, moving the enemy away from the player. */
    const BalanceConfig cfg2 = balance_config_default();
    const FlashlightCone cone2 =
        make_cone(0.0f, 0.0f, 10.0f, 0.0f, &cfg2);
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 10.0f;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;
    r = enemy_update(enemies, 1u, 0.0f, 0.0f, &cone2, &cfg2, 0.0f, 0.0f);
    ASSERT_EQ_INT(1, (int)enemies[0].alive);
    ASSERT_TRUE(enemies[0].x > 10.0f);
    const f32 expected =
        10.0f - cfg2.enemy_approach_rate_max * SIM_DT_SEC +
        cfg2.flashlight_repel_speed * SIM_DT_SEC;
    ASSERT_NEAR(expected, enemies[0].x, 1e-4);
    ASSERT_EQ_U32(0u, r.contact);
}

/* ---- US2: composition rule (max wins, ties favor light, destroy wins) --- */

TEST(test_flashlight_light_composition_rules) {
    BalanceConfig cfg = balance_config_default();
    cfg.enemy_approach_rate_min = 0.0f;
    cfg.enemy_approach_rate_max = 0.0f;
    const f32 step = cfg.flashlight_repel_speed * SIM_DT_SEC;

    Enemy enemies[MAX_ENEMIES];
    memset(enemies, 0, sizeof enemies);
    enemies[0].alive = 1u;

    /* Light candidate farther than flashlight candidate -> light wins. */
    const FlashlightCone cone = make_cone(0.0f, 0.0f, 10.0f, 0.0f, &cfg);
    enemies[0].x = 3.0f;
    enemies[0].z = 0.0f;
    EnemyTickResult r =
        enemy_update(enemies, 1u, 50.0f, 5.0f, &cone, &cfg, 0.0f, 0.0f);
    ASSERT_NEAR(5.0f, enemies[0].x, 1e-4);
    ASSERT_EQ_U32(1u, r.alive_count);

    /* Flashlight candidate farther than light candidate -> flashlight wins. */
    enemies[0].x = 4.96f;
    enemies[0].z = 0.0f;
    r = enemy_update(enemies, 1u, 50.0f, 5.0f, &cone, &cfg, 0.0f, 0.0f);
    ASSERT_NEAR(4.96f + step, enemies[0].x, 1e-4);
    ASSERT_TRUE(enemies[0].x > 5.0f);

    /* Exact tie: light radius 4, origin enemy -> PL=(4,0), PF=(0,4) with
     * repel step exactly 4 (speed 240 × 1/60 = 4.0f), both squared distance 16.
     * Tie must favor the campfire light. */
    BalanceConfig tie_cfg = balance_config_default();
    tie_cfg.enemy_approach_rate_min = 0.0f;
    tie_cfg.enemy_approach_rate_max = 0.0f;
    tie_cfg.flashlight_repel_speed = 240.0f;
    const FlashlightCone tie_cone =
        make_cone(0.0f, -10.0f, 0.0f, 0.0f, &tie_cfg);
    ASSERT_EQ_INT(1, (int)tie_cone.active);
    enemies[0].x = 0.0f;
    enemies[0].z = 0.0f;
    r = enemy_update(enemies, 1u, 50.0f, 4.0f, &tie_cone, &tie_cfg, 0.0f,
                     0.0f);
    ASSERT_NEAR(4.0f, enemies[0].x, 1e-5);
    ASSERT_NEAR(0.0f, enemies[0].z, 1e-5);

    /* Destroy mode takes precedence even inside the flashlight cone. */
    BalanceConfig destroy_cfg = balance_config_default();
    destroy_cfg.enemy_approach_rate_min = 0.0f;
    destroy_cfg.enemy_approach_rate_max = 0.0f;
    destroy_cfg.enemy_light_mode = ENEMY_LIGHT_MODE_DESTROY;
    const FlashlightCone dcone =
        make_cone(0.0f, -10.0f, 0.0f, 0.0f, &destroy_cfg);
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 3.0f;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;
    r = enemy_update(enemies, 1u, 50.0f, 5.0f, &dcone, &destroy_cfg, 0.0f,
                     0.0f);
    ASSERT_EQ_INT(0, (int)enemies[0].alive);
    ASSERT_EQ_F(0.0f, enemies[0].x);
    ASSERT_EQ_F(0.0f, enemies[0].z);
    ASSERT_EQ_U32(0u, r.alive_count);
}

/* ---- US4 / FR-025: audio events, tiers, derived mix -------------------- */

TEST(test_audio_emit_event_fields_and_clamp) {
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    gc.telemetry.tick_index = 7u;

    AudioEvent *e = audio_emit_event(&gc, (u32)AUDIO_CUE_PICKUP, 2.5f);
    ASSERT_TRUE(e != 0);
    ASSERT_EQ_U32((u32)AUDIO_CUE_PICKUP, e->cue);
    ASSERT_EQ_F(1.0f, e->intensity);
    ASSERT_EQ_U32(7u, (u32)e->tick);
    ASSERT_EQ_U32(1u, e->seq);
    ASSERT_EQ_U32(1u, gc.audio_event_seq);
    ASSERT_EQ_U32(1u, gc.audio_event_head);

    e = audio_emit_event(&gc, (u32)AUDIO_CUE_STOKE, -3.0f);
    ASSERT_TRUE(e != 0);
    ASSERT_EQ_U32((u32)AUDIO_CUE_STOKE, e->cue);
    ASSERT_EQ_F(0.0f, e->intensity);
    ASSERT_EQ_U32(7u, (u32)e->tick);
    ASSERT_EQ_U32(2u, e->seq);
    ASSERT_EQ_U32(2u, gc.audio_event_head);

    ASSERT_TRUE(audio_emit_event(0, 0u, 0.5f) == 0);
}

TEST(test_audio_ring_wrap_and_readonly_sorted_collector) {
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    gc.telemetry.tick_index = 33u;
    for (u32 i = 1u; i <= 20u; i++) {
        AudioEvent *e =
            audio_emit_event(&gc, i % (u32)AUDIO_CUE_COUNT, (f32)i / 10.0f);
        ASSERT_TRUE(e != 0);
        ASSERT_EQ_U32(i, e->seq);
    }
    ASSERT_EQ_U32(20u, gc.audio_event_seq);
    ASSERT_EQ_U32(20u % (u32)MAX_AUDIO_EVENTS, gc.audio_event_head);

    const GoldfishContext before = gc;
    AudioEvent out[MAX_AUDIO_EVENTS];

    /* Full ring yields the 16 retained events, sorted ascending by seq. */
    u32 n = audio_events_after(&gc, 0u, out, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32((u32)MAX_AUDIO_EVENTS, n);
    for (u32 i = 0u; i < n; i++)
        ASSERT_EQ_U32(5u + i, out[i].seq);
    ASSERT_MEM_EQ(&before, &gc, sizeof gc); /* collector is read-only */

    /* after_seq filter leaves only newer sequence numbers. */
    n = audio_events_after(&gc, 18u, out, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(2u, n);
    ASSERT_EQ_U32(19u, out[0].seq);
    ASSERT_EQ_U32(20u, out[1].seq);

    /* Small cap returns the lowest cap events, still seq-sorted. */
    n = audio_events_after(&gc, 0u, out, 4u);
    ASSERT_EQ_U32(4u, n);
    for (u32 i = 0u; i < n; i++)
        ASSERT_EQ_U32(5u + i, out[i].seq);

    ASSERT_EQ_U32(0u, audio_events_after(&gc, 0u, out, 0u));
    ASSERT_EQ_U32(0u, audio_events_after(0, 0u, out, 4u));
    ASSERT_EQ_U32(0u, audio_events_after(&gc, 100u, out, 4u));

    /* New session init clears the ring and sequence counter. */
    goldfish_ctx_init(&gc);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);
    ASSERT_EQ_U32(0u, gc.audio_event_head);
    ASSERT_EQ_U32(0u, audio_events_after(&gc, 0u, out, 4u));
}

TEST(test_audio_proximity_tier_boundaries) {
    const BalanceConfig cfg = balance_config_default();
    ASSERT_EQ_U32(0u, audio_proximity_tier(100.0f, &cfg));
    ASSERT_EQ_U32(0u, audio_proximity_tier(70.001f, &cfg));
    ASSERT_EQ_U32(1u, audio_proximity_tier(70.0f, &cfg));
    ASSERT_EQ_U32(1u, audio_proximity_tier(40.001f, &cfg));
    ASSERT_EQ_U32(2u, audio_proximity_tier(40.0f, &cfg));
    ASSERT_EQ_U32(2u, audio_proximity_tier(15.001f, &cfg));
    ASSERT_EQ_U32(3u, audio_proximity_tier(15.0f, &cfg));
    ASSERT_EQ_U32(3u, audio_proximity_tier(0.0f, &cfg));
    ASSERT_EQ_U32(3u, audio_proximity_tier(-10.0f, &cfg));
    ASSERT_EQ_U32(0u, audio_proximity_tier(10.0f, 0));
}

TEST(test_audio_update_tier_escalation_intervals_and_fire_out) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 1u);
    goldfish_ctx_init(&gc);

    /* Quiet tier 0 at full fuel: no cues, full fire bed, ambience constant. */
    es.campfire_fuel = 100.0f;
    gc.telemetry.tick_index = 0u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(0u, gc.audio.proximity_tier);
    ASSERT_EQ_F(1.0f, gc.audio.fire_intensity);
    ASSERT_EQ_F(0.35f, gc.audio.ambience_intensity);
    ASSERT_EQ_F(0.0f, gc.audio.enemy_pressure);
    ASSERT_EQ_U32(0u, gc.audio_event_seq);

    /* Crossing into tier 1 at fuel 70 emits immediately, intensity 0.3. */
    es.campfire_fuel = 70.0f;
    gc.telemetry.tick_index = 10u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(1u, gc.audio.proximity_tier);
    ASSERT_NEAR(1.0f / 3.0f, (double)gc.audio.enemy_pressure, 1e-6);
    ASSERT_NEAR(0.7f, (double)gc.audio.fire_intensity, 1e-6);
    ASSERT_EQ_U32(1u, gc.audio_event_seq);
    AudioEvent evs[MAX_AUDIO_EVENTS];
    u32 n = audio_events_after(&gc, 0u, evs, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(1u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_ENEMY_HISS, evs[0].cue);
    ASSERT_NEAR(0.3f, (double)evs[0].intensity, 1e-5);
    ASSERT_EQ_U32(10u, (u32)evs[0].tick);

    /* Tier 1 interval = 180 ticks: 179 none, 180 one. */
    gc.telemetry.tick_index = 10u + 179u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(1u, gc.audio_event_seq);
    gc.telemetry.tick_index = 10u + 180u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(2u, gc.audio_event_seq);
    n = audio_events_after(&gc, 1u, evs, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(1u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_ENEMY_HISS, evs[0].cue);
    ASSERT_NEAR(0.3f, (double)evs[0].intensity, 1e-5);

    /* Crossing into tier 2 at fuel 40: immediate cue intensity 0.6, then
     * interval = 90 ticks. */
    es.campfire_fuel = 40.0f;
    gc.telemetry.tick_index = 400u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(2u, gc.audio.proximity_tier);
    ASSERT_NEAR(2.0f / 3.0f, (double)gc.audio.enemy_pressure, 1e-6);
    ASSERT_EQ_U32(3u, gc.audio_event_seq);
    n = audio_events_after(&gc, 2u, evs, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(1u, n);
    ASSERT_NEAR(0.6f, (double)evs[0].intensity, 1e-5);
    gc.telemetry.tick_index = 400u + 89u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(3u, gc.audio_event_seq);
    gc.telemetry.tick_index = 400u + 90u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(4u, gc.audio_event_seq);

    /* Crossing into tier 3 at fuel 15: immediate cue intensity 0.85, then
     * interval = 60 ticks. */
    es.campfire_fuel = 15.0f;
    gc.telemetry.tick_index = 600u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(3u, gc.audio.proximity_tier);
    ASSERT_NEAR(1.0f, (double)gc.audio.enemy_pressure, 1e-6);
    ASSERT_EQ_U32(5u, gc.audio_event_seq);
    n = audio_events_after(&gc, 4u, evs, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(1u, n);
    ASSERT_NEAR(0.85f, (double)evs[0].intensity, 1e-5);
    gc.telemetry.tick_index = 600u + 59u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(5u, gc.audio_event_seq);
    gc.telemetry.tick_index = 600u + 60u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(6u, gc.audio_event_seq);

    /* Fuel 0: fire bed hits 0, fire-out fires once at intensity 1.0. */
    es.campfire_fuel = 0.0f;
    gc.telemetry.tick_index = 700u;
    audio_update(&es, &gc);
    ASSERT_EQ_F(0.0f, gc.audio.fire_intensity);
    ASSERT_EQ_U32(7u, gc.audio_event_seq);
    n = audio_events_after(&gc, 6u, evs, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(1u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_FIRE_OUT, evs[0].cue);
    ASSERT_EQ_F(1.0f, evs[0].intensity);
    ASSERT_EQ_U32(700u, (u32)evs[0].tick);
    ASSERT_EQ_U32(1u, gc.audio.fire_out_emitted);

    /* Re-running at the same tick emits no second fire-out. */
    audio_update(&es, &gc);
    ASSERT_EQ_U32(7u, gc.audio_event_seq);
    ASSERT_EQ_U32(1u, count_cue_in_ring(&gc, (u32)AUDIO_CUE_FIRE_OUT));

    /* Restoking and later hitting 0 again still never repeats fire-out. */
    es.campfire_fuel = 50.0f;
    gc.telemetry.tick_index = 800u;
    audio_update(&es, &gc);
    ASSERT_EQ_F(0.5f, gc.audio.fire_intensity);
    es.campfire_fuel = 0.0f;
    gc.telemetry.tick_index = 900u;
    audio_update(&es, &gc);
    ASSERT_EQ_U32(1u, count_cue_in_ring(&gc, (u32)AUDIO_CUE_FIRE_OUT));
}

TEST(test_audio_fire_out_latch_fresh_session_once) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 7u);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = es.balance.fuel_min;

    for (u32 t = 0u; t <= 200u; t++) {
        gc.telemetry.tick_index = (u64)t;
        audio_update(&es, &gc);
    }
    ASSERT_EQ_U32(1u, count_cue_in_ring(&gc, (u32)AUDIO_CUE_FIRE_OUT));
    ASSERT_EQ_U32(1u, gc.audio.fire_out_emitted);
    ASSERT_EQ_F(0.0f, gc.audio.fire_intensity);
    ASSERT_EQ_U32(3u, gc.audio.proximity_tier);
    ASSERT_NEAR(1.0f, (double)gc.audio.enemy_pressure, 1e-6);
}

TEST(test_audio_pickup_stoke_emit_only_on_success) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    goldfish_ctx_init(&gc);
    clear_props(&es);
    add_prop(&es, 0u, 1.0f, 0.0f, (u16)WOOD_KIND_BRANCH);

    /* Failed pickup (out of range) is silent. */
    ASSERT_EQ_U32(0u, wood_pickup(&es, &gc, 20.0f, 0.0f));
    ASSERT_EQ_U32(0u, gc.audio_event_seq);

    /* Successful pickup emits PICKUP at intensity 1.0. */
    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    AudioEvent out[MAX_AUDIO_EVENTS];
    u32 n = audio_events_after(&gc, 0u, out, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(1u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_PICKUP, out[0].cue);
    ASSERT_EQ_F(1.0f, out[0].intensity);
    ASSERT_EQ_U32(1u, out[0].seq);

    /* Failed stoke (player far from campfire) is silent. */
    ASSERT_EQ_F(0.0f, wood_stoke(&es, &gc, 10.0f, 0.0f));
    ASSERT_EQ_U32(1u, gc.audio_event_seq);

    /* Successful stoke emits STOKE and consumes the carried wood. */
    es.campfire_fuel = 50.0f; /* leave headroom below fuel_max */
    const f32 added = wood_stoke(&es, &gc, 0.0f, 0.0f);
    ASSERT_TRUE(added > 0.0f);
    ASSERT_EQ_U32(0u, gc.carried_count);
    n = audio_events_after(&gc, 1u, out, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(1u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_STOKE, out[0].cue);
    ASSERT_EQ_F(1.0f, out[0].intensity);
    ASSERT_EQ_U32(2u, out[0].seq);

    /* Failed stoke with nothing carried is silent. */
    ASSERT_EQ_F(0.0f, wood_stoke(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_U32(2u, gc.audio_event_seq);
}

TEST(test_audio_stoke_event_precedes_same_tick_audio_update_cue) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = 50.0f;
    es.enemy_count = 0u;
    memset(es.enemies, 0, sizeof es.enemies);
    gc.carried_kinds[0] = (u16)WOOD_KIND_BRANCH;
    gc.carried_count = 1u;
    gc.telemetry.tick_index = 42u;

    SimInput in;
    memset(&in, 0, sizeof in);
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);

    /* Fuel post-stoke is ~65 ⇒ tier 1 rise from tier 0, so audio_update emits
     * a HISS in the same tick, strictly after the STOKE event. */
    AudioEvent evs[MAX_AUDIO_EVENTS];
    const u32 n = audio_events_after(&gc, 0u, evs, (u32)MAX_AUDIO_EVENTS);
    ASSERT_EQ_U32(2u, n);
    ASSERT_EQ_U32((u32)AUDIO_CUE_STOKE, evs[0].cue);
    ASSERT_EQ_U32(1u, evs[0].seq);
    ASSERT_EQ_U32(42u, (u32)evs[0].tick);
    ASSERT_EQ_U32((u32)AUDIO_CUE_ENEMY_HISS, evs[1].cue);
    ASSERT_EQ_U32(2u, evs[1].seq);
    ASSERT_EQ_U32(42u, (u32)evs[1].tick);
    ASSERT_TRUE(evs[0].seq < evs[1].seq);
}

TEST(test_sim_tick_audio_updates_and_destroyed_enemy_hidden) {
    /* Sim tick emits FIRE_OUT only once at fuel 0 and updates the derived
     * audio bed; destroyed enemies leave the visible set. */
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = es.balance.fuel_min;
    SimInput in;
    memset(&in, 0, sizeof in);
    for (int i = 0; i < 120; i++)
        sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, count_cue_in_ring(&gc, (u32)AUDIO_CUE_FIRE_OUT));
    ASSERT_EQ_F(0.0f, gc.audio.fire_intensity);
    ASSERT_EQ_U32(3u, gc.audio.proximity_tier);

    /* Destroy mode via sim: enemy 0 inside the light dies; visible set drops
     * its id and keeps the remaining alive enemy ids. */
    ElephantState es2;
    GoldfishContext gc2;
    elephant_state_init(&es2, 0x5EED1234u);
    goldfish_ctx_init(&gc2);
    es2.balance.enemy_light_mode = ENEMY_LIGHT_MODE_DESTROY;
    memset(es2.enemies, 0, sizeof es2.enemies);
    es2.enemy_count = 3u;
    for (u32 i = 0u; i < 3u; i++) {
        es2.enemies[i].x = (i == 0u) ? 1.0f : 25.0f;
        es2.enemies[i].z = 0.0f;
        es2.enemies[i].alive = 1u;
    }
    sim_tick(&es2, &gc2, &in);
    ASSERT_EQ_INT(0, (int)es2.enemies[0].alive);
    ASSERT_EQ_INT(1, (int)es2.enemies[1].alive);
    ASSERT_EQ_INT(1, (int)es2.enemies[2].alive);
    ASSERT_EQ_U32(3u, gc2.visible_count); /* player + enemies 1 and 2 */
    ASSERT_EQ_U32(0u, gc2.visible_entity_ids[0]);
    ASSERT_EQ_U32(2u, gc2.visible_entity_ids[1]);
    ASSERT_EQ_U32(3u, gc2.visible_entity_ids[2]);
}

/* ---- enemy consequence: nearby shadows accelerate fuel drain (PRD §2) --- */

TEST(test_enemy_harass_drain_amount_and_reach_boundary) {
    const BalanceConfig cfg = balance_config_default();
    const f32 one = cfg.base_drain_per_sec * 0.5f * SIM_DT_SEC;
    ASSERT_EQ_F(0.0f, enemy_harass_drain(0u, &cfg));
    ASSERT_EQ_F(0.0f, enemy_harass_drain(2u, 0));
    ASSERT_NEAR(one, enemy_harass_drain(1u, &cfg), 1e-7f);
    ASSERT_NEAR(3.0f * one, enemy_harass_drain(3u, &cfg), 1e-7f);

    const BalanceConfig hard = balance_config_for_mode(GAME_MODE_HARDCORE);
    ASSERT_NEAR(hard.base_drain_per_sec * 0.5f * SIM_DT_SEC,
                enemy_harass_drain(1u, &hard), 1e-7f);
    const BalanceConfig chill = balance_config_for_mode(GAME_MODE_CHILL);
    ASSERT_NEAR(chill.base_drain_per_sec * 0.5f * SIM_DT_SEC,
                enemy_harass_drain(1u, &chill), 1e-7f);

    /* Reach boundary is inclusive around the player position. */
    BalanceConfig still = balance_config_default();
    still.enemy_approach_rate_min = 0.0f;
    still.enemy_approach_rate_max = 0.0f;
    Enemy enemies[MAX_ENEMIES];
    memset(enemies, 0, sizeof enemies);
    enemies[0].x = 1.0f + still.enemy_reach_radius;
    enemies[0].z = 0.0f;
    enemies[0].alive = 1u;
    EnemyTickResult r = enemy_update(enemies, 1u, 100.0f, 0.0f, 0, &still,
                                     1.0f, 0.0f);
    ASSERT_EQ_U32(1u, r.harass_count);

    enemies[0].x = 1.0f + still.enemy_reach_radius + 0.001f;
    r = enemy_update(enemies, 1u, 100.0f, 0.0f, 0, &still, 1.0f, 0.0f);
    ASSERT_EQ_U32(0u, r.harass_count);

    enemies[0].x = 1.0f;
    enemies[0].alive = 0u;
    r = enemy_update(enemies, 1u, 100.0f, 0.0f, 0, &still, 1.0f, 0.0f);
    ASSERT_EQ_U32(0u, r.harass_count);
}

TEST(test_sim_tick_enemy_harass_drains_extra_fuel_and_can_end_session) {
    ElephantState near_es, far_es;
    GoldfishContext near_gc, far_gc;
    elephant_state_init(&near_es, 0x5EED1234u);
    elephant_state_init(&far_es, 0x5EED1234u);
    goldfish_ctx_init(&near_gc);
    goldfish_ctx_init(&far_gc);
    clear_props(&near_es);
    clear_props(&far_es);

    /* Player outside the campfire light; one shadow within reach vs far. */
    near_gc.player.pos_x = 25.0f;
    far_gc.player.pos_x = 25.0f;
    set_one_enemy(&near_es, 25.0f, 0.0f);
    set_one_enemy(&far_es, 25.0f, 20.0f);
    near_es.campfire_fuel = 50.0f;
    far_es.campfire_fuel = 50.0f;

    SimInput in;
    memset(&in, 0, sizeof in);
    sim_tick(&near_es, &near_gc, &in);
    sim_tick(&far_es, &far_gc, &in);
    const f32 extra = enemy_harass_drain(1u, &near_es.balance);
    ASSERT_TRUE(extra > 0.0f);
    ASSERT_TRUE(near_es.campfire_fuel < far_es.campfire_fuel);
    ASSERT_NEAR(extra, far_es.campfire_fuel - near_es.campfire_fuel, 1e-4f);
    ASSERT_NEAR(50.0f - near_es.balance.base_drain_per_sec * SIM_DT_SEC - extra,
                near_es.campfire_fuel, 1e-4f);

    /* At the threshold, harassment flips surviving into game over. */
    ElephantState near2, far2;
    GoldfishContext near2_gc, far2_gc;
    elephant_state_init(&near2, 0x5EED1234u);
    elephant_state_init(&far2, 0x5EED1234u);
    goldfish_ctx_init(&near2_gc);
    goldfish_ctx_init(&far2_gc);
    clear_props(&near2);
    clear_props(&far2);
    near2_gc.player.pos_x = 25.0f;
    far2_gc.player.pos_x = 25.0f;
    set_one_enemy(&near2, 25.0f, 0.0f);
    set_one_enemy(&far2, 25.0f, 20.0f);
    const f32 threshold = near2.balance.base_drain_per_sec * SIM_DT_SEC * 1.2f;
    near2.campfire_fuel = threshold;
    far2.campfire_fuel = threshold;
    sim_tick(&near2, &near2_gc, &in);
    sim_tick(&far2, &far2_gc, &in);
    ASSERT_EQ_F(0.0f, near2.campfire_fuel);
    ASSERT_EQ_U32((u32)GAME_SCREEN_GAME_OVER, near2_gc.flow.screen);
    ASSERT_TRUE(far2.campfire_fuel > 0.0f);
    ASSERT_EQ_U32((u32)GAME_SCREEN_PLAYING, far2_gc.flow.screen);
}

void nf_suite_m4_shadows_audio_run(void) {
    printf("\n[suite] M4 shadows & audio\n");
    RUN_TEST(test_enemy_tick_result_layout);
    RUN_TEST(test_enemy_spawn_deterministic_and_outside_light);
    RUN_TEST(test_enemy_spawn_tunables_capacity_and_clamps);
    RUN_TEST(test_elephant_state_init_spawns_seeded_enemies);
    RUN_TEST(test_enemy_spawn_apply_writes_only_enemy_fields);
    RUN_TEST(test_enemy_approach_rate_endpoints_and_monotonicity);
    RUN_TEST(test_enemy_light_repel_and_destroy_modes);
    RUN_TEST(test_enemy_grid_movement_axis_aligned_and_targets_player);
    RUN_TEST(test_enemy_grid_junction_favors_forward_and_avoids_reversal);
    RUN_TEST(test_sim_stoke_repels_enemy_same_tick);
    RUN_TEST(test_contact_only_at_fuel_min_and_reach_boundary_inclusive);
    RUN_TEST(test_sc013_session_ends_within_worst_case_and_freezes);
    RUN_TEST(test_sc013_well_stoked_session_delays_threat_past_worst_case);
    RUN_TEST(test_sc014_enemy_positions_bit_identical_over_60_seconds);
    RUN_TEST(test_flashlight_cone_geometry_and_boundaries);
    RUN_TEST(test_flashlight_repels_only_inside_cone_with_configured_force);
    RUN_TEST(test_flashlight_light_composition_rules);
    RUN_TEST(test_audio_emit_event_fields_and_clamp);
    RUN_TEST(test_audio_ring_wrap_and_readonly_sorted_collector);
    RUN_TEST(test_audio_proximity_tier_boundaries);
    RUN_TEST(test_audio_update_tier_escalation_intervals_and_fire_out);
    RUN_TEST(test_audio_fire_out_latch_fresh_session_once);
    RUN_TEST(test_audio_pickup_stoke_emit_only_on_success);
    RUN_TEST(test_audio_stoke_event_precedes_same_tick_audio_update_cue);
    RUN_TEST(test_sim_tick_audio_updates_and_destroyed_enemy_hidden);
    RUN_TEST(test_enemy_harass_drain_amount_and_reach_boundary);
    RUN_TEST(test_sim_tick_enemy_harass_drains_extra_fuel_and_can_end_session);
}
