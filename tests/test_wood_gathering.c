/* M3 wood-gathering suite — US2 (pickup/carry/stoke) + US3 (sparks) +
 * FR-016 BalanceConfig tunables (host-only, native clang).
 *
 * Covers FR-017/018/019/020/021 and SC-010/011/012 host-side: pickup nearest
 * prop, inclusive range boundary, carry-limit rejection, stoke fuel rule
 * (+15 branch / +30 log, clamp 100, excess discarded), spark burst count /
 * lifetimes / ring wrap / expiry, transient isolation, and 10,000-action
 * carry-limit fuzzing.
 */
#include <string.h>

#include "test_harness.h"

#include "balance_config.h"
#include "core_types.h"
#include "elephant_state.h"
#include "goldfish_ctx.h"
#include "hud_format.h"
#include "prop_scatter.h"
#include "rng.h"
#include "sim.h"
#include "spark.h"
#include "wood_gathering.h"

static void clear_props(ElephantState *es) {
    memset(es->static_props, 0, sizeof es->static_props);
}

static void add_prop(ElephantState *es, u32 idx, f32 x, f32 z, u16 kind) {
    es->static_props[idx].x = x;
    es->static_props[idx].z = z;
    es->static_props[idx].kind = kind;
    es->static_props[idx].active = 1u;
}

static void give_carried(GoldfishContext *gc, u32 kind) {
    gc->carried_kinds[gc->carried_count] = kind;
    gc->carried_count++;
}

/* ---- US2 pickup --------------------------------------------------------- */

TEST(test_pickup_removes_prop_and_increments_carry) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    prop_scatter_apply(&es);
    goldfish_ctx_init(&gc);

    int pick = -1;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (es.static_props[i].active) {
            pick = i;
            break;
        }
    }
    ASSERT_TRUE(pick >= 0);

    const ElephantState before = es;
    const f32 fuel_before = es.campfire_fuel;
    const u16 kind = es.static_props[pick].kind;
    const f32 px = es.static_props[pick].x;
    const f32 pz = es.static_props[pick].z;

    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, px, pz));
    ASSERT_EQ_INT(0, (int)es.static_props[pick].active);
    ASSERT_EQ_U32(WOOD_RESPAWN_TICKS, es.static_props[pick].respawn_timer);
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_INT((int)kind, (int)gc.carried_kinds[0]);
    ASSERT_EQ_F(fuel_before, es.campfire_fuel); /* pickup never touches fuel */
    /* Only the picked prop's active/timer fields changed. */
    for (int i = 0; i < MAX_PROPS; i++) {
        if (i == pick)
            continue;
        ASSERT_EQ_F(before.static_props[i].x, es.static_props[i].x);
        ASSERT_EQ_F(before.static_props[i].z, es.static_props[i].z);
        ASSERT_EQ_INT((int)before.static_props[i].kind,
                      (int)es.static_props[i].kind);
        ASSERT_EQ_INT((int)before.static_props[i].active,
                      (int)es.static_props[i].active);
    }
    ASSERT_EQ_F(before.session_time_sec, es.session_time_sec);
    ASSERT_MEM_EQ(before.best_times, es.best_times, sizeof before.best_times);
    ASSERT_EQ_U32(before.world_seed, es.world_seed);
}

TEST(test_pickup_nearest_prop_selected) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 1u);
    clear_props(&es);
    add_prop(&es, 0u, 2.0f, 0.0f, WOOD_KIND_LOG);
    add_prop(&es, 1u, 1.0f, 0.0f, WOOD_KIND_BRANCH);
    goldfish_ctx_init(&gc);

    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_INT(0, (int)es.static_props[1].active); /* nearest picked */
    ASSERT_EQ_INT(1, (int)es.static_props[0].active); /* farther remains */
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_INT((int)WOOD_KIND_BRANCH, (int)gc.carried_kinds[0]);
}

TEST(test_pickup_range_boundary_inclusive) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 2u);
    const f32 range = es.balance.pickup_range;
    clear_props(&es);
    add_prop(&es, 0u, range, 0.0f, WOOD_KIND_BRANCH); /* exactly on boundary */
    goldfish_ctx_init(&gc);

    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_INT(0, (int)es.static_props[0].active);
    ASSERT_EQ_U32(1u, gc.carried_count);

    /* Just outside the range is rejected and the prop stays active. */
    goldfish_ctx_init(&gc);
    clear_props(&es);
    add_prop(&es, 0u, range + 0.01f, 0.0f, WOOD_KIND_BRANCH);
    ASSERT_EQ_U32(0u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_INT(1, (int)es.static_props[0].active);
    ASSERT_EQ_U32(0u, gc.carried_count);
}

TEST(test_pickup_rejected_at_carry_limit) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 3u);
    clear_props(&es);
    for (u32 i = 0u; i < 5u; i++)
        add_prop(&es, i, 1.0f + (f32)i * 0.2f, 0.0f, (u16)(i % 2u));
    goldfish_ctx_init(&gc);

    for (u32 i = 0u; i < es.balance.carry_limit; i++)
        ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_U32(es.balance.carry_limit, gc.carried_count);

    const f32 fuel_before = es.campfire_fuel;
    ASSERT_EQ_U32(0u, wood_pickup(&es, &gc, 0.0f, 0.0f)); /* 4th rejected */
    ASSERT_EQ_U32(es.balance.carry_limit, gc.carried_count);
    ASSERT_EQ_F(fuel_before, es.campfire_fuel);
    /* Two props remain active (5 total - 3 carried). */
    u32 active = 0u;
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++)
        if (es.static_props[i].active)
            active++;
    ASSERT_EQ_U32(2u, active);
}

/* ---- US2 stoke ---------------------------------------------------------- */

TEST(test_stoke_zero_carried_noop) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 4u);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = 50.0f;

    ASSERT_EQ_F(0.0f, wood_stoke(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_F(50.0f, es.campfire_fuel);
    ASSERT_EQ_U32(0u, spark_active_count(&gc));
    ASSERT_EQ_U32(0u, gc.spark_head);
}

TEST(test_stoke_consumes_carried_branch_and_log) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 5u);
    clear_props(&es);
    add_prop(&es, 0u, 1.0f, 0.0f, WOOD_KIND_BRANCH);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = 50.0f;

    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_NEAR(15.0f, wood_stoke(&es, &gc, 0.0f, 0.0f), 1e-5f);
    ASSERT_NEAR(65.0f, es.campfire_fuel, 1e-5f);
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_U32(es.balance.spark_burst_count, spark_active_count(&gc));

    /* Log (kind 1) adds stoke_max = 30. */
    goldfish_ctx_init(&gc);
    clear_props(&es);
    add_prop(&es, 0u, 1.0f, 0.0f, WOOD_KIND_LOG);
    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_NEAR(30.0f, wood_stoke(&es, &gc, 0.0f, 0.0f), 1e-5f);
    ASSERT_NEAR(95.0f, es.campfire_fuel, 1e-5f);
    ASSERT_EQ_U32(0u, gc.carried_count);
}

TEST(test_stoke_clamps_at_fuel_max_and_discards_excess) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 6u);
    clear_props(&es);
    add_prop(&es, 0u, 1.0f, 0.0f, WOOD_KIND_LOG);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = 95.0f;

    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));
    ASSERT_NEAR(5.0f, wood_stoke(&es, &gc, 0.0f, 0.0f), 1e-5f); /* only +5 applied */
    ASSERT_EQ_F(100.0f, es.campfire_fuel); /* clamped, excess discarded */
    ASSERT_EQ_U32(0u, gc.carried_count);

    /* Stoke at max still consumes the prop and emits sparks; no gain. */
    give_carried(&gc, WOOD_KIND_LOG);
    ASSERT_EQ_F(0.0f, wood_stoke(&es, &gc, 0.0f, 0.0f));
    ASSERT_EQ_F(100.0f, es.campfire_fuel);
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_U32(2u * es.balance.spark_burst_count, spark_active_count(&gc));
}

TEST(test_stoke_out_of_range_noop_and_boundary_inclusive) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 7u);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = 40.0f;
    give_carried(&gc, WOOD_KIND_BRANCH);

    const f32 range = es.balance.stoke_range;
    ASSERT_EQ_F(0.0f, wood_stoke(&es, &gc, range + 0.01f, 0.0f));
    ASSERT_EQ_F(40.0f, es.campfire_fuel);
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32(0u, spark_active_count(&gc));

    /* Exactly on the stoke range boundary is accepted (pinned rule). */
    ASSERT_NEAR(15.0f, wood_stoke(&es, &gc, range, 0.0f), 1e-5f);
    ASSERT_NEAR(55.0f, es.campfire_fuel, 1e-5f);
    ASSERT_EQ_U32(0u, gc.carried_count);
}

TEST(test_stoke_emits_sparks_without_writing_other_elephant_fields) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 8u);
    clear_props(&es);
    add_prop(&es, 0u, 1.0f, 0.0f, WOOD_KIND_BRANCH);
    goldfish_ctx_init(&gc);
    es.campfire_fuel = 33.0f;
    es.best_times[GAME_MODE_SURVIVAL] = 12.5f;
    es.session_time_sec = 7.25f;
    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 0.0f, 0.0f));

    ElephantState before = es;
    (void)wood_stoke(&es, &gc, 0.0f, 0.0f);

    /* FR-019: only campfire_fuel changes; spark burst lives in Goldfish. */
    ASSERT_EQ_F(before.campfire_fuel + es.balance.stoke_min, es.campfire_fuel);
    before.campfire_fuel = es.campfire_fuel;
    ASSERT_MEM_EQ(&before, &es, sizeof es);
    ASSERT_EQ_U32(es.balance.spark_burst_count, spark_active_count(&gc));
}

/* ---- US3 spark burst / pool / lifecycle --------------------------------- */

TEST(test_spark_burst_count_and_lifetime_bounds) {
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    const BalanceConfig cfg = balance_config_default();

    spark_emit_burst(&gc, &cfg);
    ASSERT_EQ_U32(cfg.spark_burst_count, spark_active_count(&gc));
    ASSERT_EQ_U32(cfg.spark_burst_count % MAX_PARTICLES, gc.spark_head);
    for (u32 i = 0u; i < MAX_PARTICLES; i++) {
        const Spark *s = &gc.sparks[i];
        if (!s->active)
            continue;
        ASSERT_TRUE(s->life_sec >= cfg.spark_life_min_sec - 1e-6f);
        ASSERT_TRUE(s->life_sec <= cfg.spark_life_max_sec + 1e-6f);
        ASSERT_TRUE(s->y >= 0.0f);
    }
}

TEST(test_spark_ring_wraps_without_overflow) {
    typedef struct GuardedGc {
        GoldfishContext gc;
        u32 canary;
    } GuardedGc;
    GuardedGc g;
    memset(&g, 0xA5, sizeof g);
    g.canary = 0xDEADBEEFu;
    goldfish_ctx_init(&g.gc);
    const BalanceConfig cfg = balance_config_default();

    spark_emit_burst(&g.gc, &cfg); /* fills slots 0..15 */
    const Spark first_slot_before = g.gc.sparks[0];
    for (int burst = 1; burst < 10; burst++) { /* 160 particles > 128 slots */
        g.gc.telemetry.tick_index = (u64)burst; /* distinct burst per tick */
        spark_emit_burst(&g.gc, &cfg);
    }

    ASSERT_EQ_U32(0xDEADBEEFu, g.canary); /* no out-of-bounds writes */
    ASSERT_EQ_U32((10u * cfg.spark_burst_count) % MAX_PARTICLES, g.gc.spark_head);
    ASSERT_EQ_U32((u32)MAX_PARTICLES, spark_active_count(&g.gc));
    /* Slot 0 was overwritten by the 9th burst (ring wrap, oldest evicted). */
    ASSERT_TRUE(memcmp(&first_slot_before, &g.gc.sparks[0], sizeof(Spark)) != 0);
    for (u32 i = 0u; i < MAX_PARTICLES; i++) {
        ASSERT_TRUE(g.gc.sparks[i].active == 1u);
        ASSERT_TRUE(g.gc.sparks[i].life_sec >= cfg.spark_life_min_sec - 1e-6f);
        ASSERT_TRUE(g.gc.sparks[i].life_sec <= cfg.spark_life_max_sec + 1e-6f);
    }
}

TEST(test_spark_update_integrates_and_expires) {
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    const BalanceConfig cfg = balance_config_default();
    spark_emit_burst(&gc, &cfg);

    Spark before = gc.sparks[0];
    spark_update(&gc, &cfg);
    ASSERT_NEAR(before.life_sec - SIM_DT_SEC, gc.sparks[0].life_sec, 1e-6f);
    ASSERT_NEAR(before.x + before.vx * SIM_DT_SEC, gc.sparks[0].x, 1e-5f);
    ASSERT_NEAR(before.y + before.vy * SIM_DT_SEC, gc.sparks[0].y, 1e-5f);
    ASSERT_NEAR(before.vy - cfg.spark_gravity * SIM_DT_SEC, gc.sparks[0].vy,
                1e-4f);

    /* After enough ticks every particle expires and slots are fully cleared. */
    const int ticks = (int)(cfg.spark_life_max_sec / SIM_DT_SEC) + 4;
    for (int i = 0; i < ticks; i++)
        spark_update(&gc, &cfg);
    ASSERT_EQ_U32(0u, spark_active_count(&gc));
    Spark zero_sparks[MAX_PARTICLES];
    memset(zero_sparks, 0, sizeof zero_sparks);
    ASSERT_MEM_EQ(zero_sparks, gc.sparks, sizeof zero_sparks);
}

TEST(test_spark_state_does_not_carry_over_between_sessions) {
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    const BalanceConfig cfg = balance_config_default();
    spark_emit_burst(&gc, &cfg);
    give_carried(&gc, WOOD_KIND_LOG);
    ASSERT_TRUE(spark_active_count(&gc) > 0u);

    goldfish_ctx_init(&gc); /* fresh session */
    ASSERT_EQ_U32(0u, gc.spark_head);
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_U32(0u, spark_active_count(&gc));

    /* Same scripted action from a fresh session ⇒ bit-identical Goldfish. */
    ElephantState ea, eb;
    GoldfishContext ga, gb;
    elephant_state_init(&ea, 0x4E465749u);
    elephant_state_init(&eb, 0x4E465749u);
    prop_scatter_apply(&ea);
    prop_scatter_apply(&eb);
    goldfish_ctx_init(&ga);
    goldfish_ctx_init(&gb);
    SimInput in;
    memset(&in, 0, sizeof in);
    for (int tick = 0; tick < 120; tick++) {
        in.move_x = (f32)((tick * 37) % 201 - 100) / 100.0f;
        in.move_z = (f32)((tick * 53) % 201 - 100) / 100.0f;
        in.buttons_down = ((tick % 17) == 0) ? SIM_BUTTON_INTERACT : 0u;
        sim_tick(&ea, &ga, &in);
        sim_tick(&eb, &gb, &in);
    }
    ASSERT_MEM_EQ(&ga, &gb, sizeof ga);
}

/* ---- deterministic prop respawn (M3 follow-up) ------------------------- */

TEST(test_pickup_starts_respawn_timer_and_prop_returns) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    clear_props(&es);
    add_prop(&es, 5u, 1.0f, 0.0f, WOOD_KIND_BRANCH);
    add_prop(&es, 7u, -2.0f, 1.0f, WOOD_KIND_LOG);
    goldfish_ctx_init(&gc);

    const StaticProp before = es.static_props[5];
    ASSERT_EQ_U32(1u, wood_pickup(&es, &gc, 1.0f, 0.0f));
    ASSERT_EQ_INT(0, (int)es.static_props[5].active);
    ASSERT_EQ_U32(WOOD_RESPAWN_TICKS, es.static_props[5].respawn_timer);
    ASSERT_EQ_F(before.x, es.static_props[5].x);
    ASSERT_EQ_F(before.z, es.static_props[5].z);
    ASSERT_EQ_U32(before.kind, es.static_props[5].kind);
    ASSERT_EQ_INT(1, (int)es.static_props[7].active);
    ASSERT_EQ_U32(0u, es.static_props[7].respawn_timer);

    /* The prop stays absent until the full delay elapses. */
    for (u32 t = 1u; t < WOOD_RESPAWN_TICKS; t++) {
        ASSERT_EQ_U32(0u, wood_respawn_tick(&es));
        ASSERT_EQ_INT(0, (int)es.static_props[5].active);
        ASSERT_EQ_U32(WOOD_RESPAWN_TICKS - t,
                      es.static_props[5].respawn_timer);
    }
    ASSERT_EQ_U32(1u, wood_respawn_tick(&es));
    ASSERT_EQ_INT(1, (int)es.static_props[5].active);
    ASSERT_EQ_U32(0u, es.static_props[5].respawn_timer);
    ASSERT_EQ_F(before.x, es.static_props[5].x);
    ASSERT_EQ_F(before.z, es.static_props[5].z);
    ASSERT_EQ_U32(before.kind, es.static_props[5].kind);

    /* Active props are untouched by further respawn ticks. */
    const StaticProp returned = es.static_props[5];
    ASSERT_EQ_U32(0u, wood_respawn_tick(&es));
    ASSERT_MEM_EQ(&returned, &es.static_props[5], sizeof returned);
    ASSERT_EQ_U32(0u, wood_respawn_tick(NULL));
}

TEST(test_respawn_via_sim_tick_is_deterministic) {
    ElephantState ea, eb;
    GoldfishContext ga, gb;
    elephant_state_init(&ea, 0x5EED1234u);
    elephant_state_init(&eb, 0x5EED1234u);
    prop_scatter_apply(&ea);
    prop_scatter_apply(&eb);
    goldfish_ctx_init(&ga);
    goldfish_ctx_init(&gb);

    int pick = -1;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (ea.static_props[i].active) {
            pick = i;
            break;
        }
    }
    ASSERT_TRUE(pick >= 0);
    ga.player.pos_x = ea.static_props[pick].x;
    ga.player.pos_z = ea.static_props[pick].z;
    gb.player.pos_x = eb.static_props[pick].x;
    gb.player.pos_z = eb.static_props[pick].z;

    SimInput in;
    memset(&in, 0, sizeof in);
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&ea, &ga, &in);
    sim_tick(&eb, &gb, &in);
    ASSERT_EQ_INT(0, (int)ea.static_props[pick].active);
    ASSERT_EQ_U32(WOOD_RESPAWN_TICKS, ea.static_props[pick].respawn_timer);

    memset(&in, 0, sizeof in);
    for (u32 t = 1u; t < WOOD_RESPAWN_TICKS; t++) {
        sim_tick(&ea, &ga, &in);
        sim_tick(&eb, &gb, &in);
        ASSERT_EQ_INT(0, (int)ea.static_props[pick].active);
    }
    sim_tick(&ea, &ga, &in);
    sim_tick(&eb, &gb, &in);
    ASSERT_EQ_INT(1, (int)ea.static_props[pick].active);
    ASSERT_EQ_U32(0u, ea.static_props[pick].respawn_timer);
    ASSERT_MEM_EQ(&ea, &eb, sizeof ea);
    ASSERT_MEM_EQ(&ga, &gb, sizeof ga);
}

/* ---- sim_tick wiring + movement penalty -------------------------------- */

TEST(test_interact_action_pickup_then_stoke_via_sim_tick) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x5EED1234u);
    prop_scatter_apply(&es);
    goldfish_ctx_init(&gc);

    int pick = -1;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (es.static_props[i].active) {
            pick = i;
            break;
        }
    }
    ASSERT_TRUE(pick >= 0);
    gc.player.pos_x = es.static_props[pick].x;
    gc.player.pos_z = es.static_props[pick].z;

    SimInput in;
    memset(&in, 0, sizeof in);
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in); /* pickup */
    ASSERT_EQ_INT(0, (int)es.static_props[pick].active);
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32(0u, spark_active_count(&gc));

    /* Walk to the campfire and press A again: context-sensitive stoke. */
    gc.player.pos_x = 0.0f;
    gc.player.pos_z = 0.0f;
    const f32 fuel_before = es.campfire_fuel;
    memset(&in, 0, sizeof in);
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_TRUE(es.campfire_fuel > fuel_before); /* stoke outpaces decay */
    ASSERT_EQ_U32(es.balance.spark_burst_count, spark_active_count(&gc));
    /* Light tracks the stoked fuel in the same tick (FR-011). */
    ASSERT_NEAR(es.campfire_fuel / es.balance.fuel_max *
                    es.balance.campfire_light_radius_max,
                gc.campfire_light.radius, 1e-4f);
}

TEST(test_carry_slows_movement) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 9u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.move_x = 1.0f;

    sim_tick(&es, &gc, &in);
    const f32 empty_dx = gc.player.pos_x;
    goldfish_ctx_init(&gc);
    give_carried(&gc, WOOD_KIND_BRANCH);
    give_carried(&gc, WOOD_KIND_BRANCH);
    sim_tick(&es, &gc, &in);
    const f32 loaded_dx = gc.player.pos_x;
    ASSERT_TRUE(loaded_dx > 0.0f);
    ASSERT_TRUE(loaded_dx < empty_dx);
    const f32 expected = empty_dx * (1.0f - 2.0f * es.balance.carry_slow_per_prop);
    ASSERT_NEAR(expected, loaded_dx, 1e-4f);
}

/* ---- FR-016: scatter tunables come from BalanceConfig ------------------ */

TEST(test_scatter_uses_balance_config_tunables) {
    BalanceConfig cfg = balance_config_default();
    cfg.prop_count = 7u;
    cfg.prop_min_spacing = 3.0f;
    cfg.prop_exclusion_radius = 6.0f;
    cfg.prop_log_fraction = 1.0f;
    StaticProp props[MAX_PROPS];
    const u32 n = prop_scatter_generate(props, 0xBEEF1234u, &cfg, 30.0f);
    ASSERT_EQ_U32(7u, n);
    const f32 spacing2 = cfg.prop_min_spacing * cfg.prop_min_spacing;
    const f32 excl2 = cfg.prop_exclusion_radius * cfg.prop_exclusion_radius;
    for (u32 i = 0u; i < n; i++) {
        ASSERT_EQ_INT(1, (int)props[i].active);
        ASSERT_EQ_INT(1, (int)props[i].kind); /* log_fraction = 1.0 */
        ASSERT_TRUE(props[i].x * props[i].x + props[i].z * props[i].z >= excl2);
        for (u32 j = i + 1u; j < n; j++) {
            const f32 dx = props[i].x - props[j].x;
            const f32 dz = props[i].z - props[j].z;
            ASSERT_TRUE(dx * dx + dz * dz >= spacing2);
        }
    }

    /* prop_scatter_apply honors the ElephantState's own balance copy. */
    ElephantState es;
    elephant_state_init(&es, 0xBEEF1234u);
    es.balance.prop_count = 5u;
    prop_scatter_apply(&es);
    u32 active = 0u;
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++)
        if (es.static_props[i].active)
            active++;
    ASSERT_EQ_U32(5u, active);
}

/* ---- SC-010: scripted session survives past the M2 death point --------- */

TEST(test_scripted_session_survives_past_natural_drain_death) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x4E465749u);
    prop_scatter_apply(&es);
    goldfish_ctx_init(&gc);

    SimInput in;
    for (int tick = 0; tick < 3600; tick++) {
        memset(&in, 0, sizeof in);
        f32 tx = 0.0f;
        f32 tz = 0.0f;
        bool press = false;
        if (gc.carried_count > 0u) {
            /* Carry wood back to the fire and stoke when in range. */
            if (wood_near_campfire(&es, gc.player.pos_x, gc.player.pos_z))
                press = true;
        } else {
            int best = -1;
            f32 best_d2 = 0.0f;
            for (int i = 0; i < MAX_PROPS; i++) {
                if (!es.static_props[i].active)
                    continue;
                const f32 dx = es.static_props[i].x - gc.player.pos_x;
                const f32 dz = es.static_props[i].z - gc.player.pos_z;
                const f32 d2 = dx * dx + dz * dz;
                if (best < 0 || d2 < best_d2) {
                    best = i;
                    best_d2 = d2;
                }
            }
            if (best >= 0) {
                tx = es.static_props[best].x;
                tz = es.static_props[best].z;
                const f32 range = es.balance.pickup_range;
                if (best_d2 <= range * range)
                    press = true;
            }
        }
        if (press) {
            in.buttons_down = SIM_BUTTON_INTERACT;
        } else {
            const f32 dx = tx - gc.player.pos_x;
            const f32 dz = tz - gc.player.pos_z;
            const f32 d2 = dx * dx + dz * dz;
            if (d2 > 1e-6f) {
                const f32 inv = 1.0f / __builtin_sqrtf(d2);
                in.move_x = dx * inv;
                in.move_z = dz * inv;
            }
        }
        sim_tick(&es, &gc, &in);
        ASSERT_TRUE(gc.carried_count <= es.balance.carry_limit);
    }

    /* Natural drain (M2) extinguishes the fire around tick 2,781; this
     * scripted gather/stoke loop is still alive after 60 s. */
    ASSERT_TRUE(es.session_time_sec >= 60.0f - 0.05f);
    ASSERT_TRUE(es.campfire_fuel > 0.0f);
    ASSERT_TRUE(spark_active_count(&gc) > 0u ||
                gc.telemetry.tick_index == 3600u); /* loop ran to completion */
}

/* ---- SC-011: 10,000 randomized actions never exceed carry_limit -------- */

TEST(test_fuzz_10000_actions_carry_limit_never_exceeded) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x13579BDFu);
    prop_scatter_apply(&es);
    goldfish_ctx_init(&gc);
    CoreRng rng;
    core_rng_seed(&rng, 0xF00DCAFEu);

    u32 max_carried = 0u;
    u32 pickups = 0u;
    u32 stokes = 0u;
    for (u32 action = 0u; action < 10000u; action++) {
        const u32 kind = core_rng_next_u32(&rng) % 4u;
        const f32 rx = (core_rng_next_f32(&rng) * 60.0f) - 30.0f;
        const f32 rz = (core_rng_next_f32(&rng) * 60.0f) - 30.0f;
        const u32 carried_before = gc.carried_count;
        if (kind == 0u) {
            pickups += wood_pickup(&es, &gc, rx, rz);
        } else if (kind == 1u) {
            (void)wood_stoke(&es, &gc, rx, rz);
        } else if (kind == 2u) {
            /* Aim pickup at a random active prop to stress the cap. */
            int idx = -1;
            const u32 start = core_rng_next_u32(&rng) % (u32)MAX_PROPS;
            for (u32 k = 0u; k < (u32)MAX_PROPS; k++) {
                const u32 i = (start + k) % (u32)MAX_PROPS;
                if (es.static_props[i].active) {
                    idx = (int)i;
                    break;
                }
            }
            if (idx >= 0) {
                pickups += wood_pickup(&es, &gc, es.static_props[idx].x,
                                       es.static_props[idx].z);
            }
        } else {
            (void)wood_stoke(&es, &gc, 0.0f, 0.0f);
        }
        if (gc.carried_count < carried_before)
            stokes++;
        if (gc.carried_count > max_carried)
            max_carried = gc.carried_count;
        ASSERT_TRUE(gc.carried_count <= es.balance.carry_limit);
        ASSERT_TRUE(gc.carried_count <= (u32)MAX_CARRIED);
        if ((action % 250u) == 249u) {
            /* Replenish the layout so the fuzz keeps stressing pickup/carry. */
            prop_scatter_apply(&es);
        }
    }
    ASSERT_TRUE(pickups > 0u);
    ASSERT_TRUE(stokes > 0u);
    ASSERT_TRUE(max_carried <= es.balance.carry_limit);
    ASSERT_TRUE(max_carried >= 1u);
}

/* ---- HUD carried text --------------------------------------------------- */

TEST(test_hud_carried_format_and_snapshot) {
    char buf[HUD_TEXT_CARRIED];
    hud_format_carried(0u, 3u, buf, sizeof buf);
    ASSERT_TRUE(strcmp("0/3", buf) == 0);
    hud_format_carried(3u, 3u, buf, sizeof buf);
    ASSERT_TRUE(strcmp("3/3", buf) == 0);

    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 1u);
    goldfish_ctx_init(&gc);
    gc.carried_count = 2u;
    HudSnapshot snap;
    memset(&snap, 0xAA, sizeof snap);
    hud_snapshot_build_gc(&es, &gc, &snap);
    ASSERT_TRUE(strcmp("2/3", snap.carried_text) == 0);
    ASSERT_TRUE(strcmp("100 / 100", snap.fuel_text) == 0);
    ASSERT_TRUE(strcmp("00:00", snap.timer_text) == 0);
    ASSERT_TRUE(strcmp("Best: --:--", snap.best_text) == 0);
}

void nf_suite_wood_gathering_run(void) {
    printf("\n[suite] wood gathering (M3)\n");
    RUN_TEST(test_pickup_removes_prop_and_increments_carry);
    RUN_TEST(test_pickup_nearest_prop_selected);
    RUN_TEST(test_pickup_range_boundary_inclusive);
    RUN_TEST(test_pickup_rejected_at_carry_limit);
    RUN_TEST(test_stoke_zero_carried_noop);
    RUN_TEST(test_stoke_consumes_carried_branch_and_log);
    RUN_TEST(test_stoke_clamps_at_fuel_max_and_discards_excess);
    RUN_TEST(test_stoke_out_of_range_noop_and_boundary_inclusive);
    RUN_TEST(test_stoke_emits_sparks_without_writing_other_elephant_fields);
    RUN_TEST(test_spark_burst_count_and_lifetime_bounds);
    RUN_TEST(test_spark_ring_wraps_without_overflow);
    RUN_TEST(test_spark_update_integrates_and_expires);
    RUN_TEST(test_spark_state_does_not_carry_over_between_sessions);
    RUN_TEST(test_pickup_starts_respawn_timer_and_prop_returns);
    RUN_TEST(test_respawn_via_sim_tick_is_deterministic);
    RUN_TEST(test_interact_action_pickup_then_stoke_via_sim_tick);
    RUN_TEST(test_carry_slows_movement);
    RUN_TEST(test_scatter_uses_balance_config_tunables);
    RUN_TEST(test_scripted_session_survives_past_natural_drain_death);
    RUN_TEST(test_fuzz_10000_actions_carry_limit_never_exceeded);
    RUN_TEST(test_hud_carried_format_and_snapshot);
}
