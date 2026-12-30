/* US2 — EGM state structure tests (T020, data-model.md).
 *
 * Per-field value/size/invariant assertions for BalanceConfig defaults,
 * ElephantState initial state, GoldfishContext ring invariants, and the
 * deterministic RNG. These encode the data-model contracts.
 */
#include <string.h>

#include "test_harness.h"

#include "balance_config.h"
#include "campfire_light.h"
#include "core_types.h"
#include "elephant_state.h"
#include "enemy.h"
#include "goldfish_ctx.h"
#include "prop_scatter.h"
#include "rng.h"
#include "sim.h"

/* ---- constants ----------------------------------------------------------- */

TEST(test_constants_frozen) {
    ASSERT_EQ_INT(60, TICK_HZ);
    ASSERT_EQ_INT(64, MAX_PROPS);
    ASSERT_EQ_INT(128, MAX_PARTICLES);
    ASSERT_EQ_INT(32, MAX_VISIBLE);
    ASSERT_EQ_INT(32, INPUT_HISTORY);
    ASSERT_EQ_INT(4, MAX_CATCHUP_TICKS);
    ASSERT_EQ_INT(8, MAX_CARRIED);
    ASSERT_EQ_F(1.0f / 60.0f, SIM_DT_SEC);
}

/* ---- BalanceConfig (data-model §2) -------------------------------------- */

TEST(test_balance_config_defaults) {
    BalanceConfig cfg = balance_config_default();
    ASSERT_EQ_INT(60, cfg.tick_hz);
    ASSERT_EQ_F(0.15f, cfg.analog_deadzone);
    ASSERT_EQ_F(8.0f, cfg.player_speed_units_per_sec);
    ASSERT_EQ_F(30.0f, cfg.world_half_size);
    ASSERT_EQ_F(100.0f, cfg.fuel_start);
    ASSERT_EQ_F(0.0f, cfg.fuel_min);
    ASSERT_EQ_F(100.0f, cfg.fuel_max);
    ASSERT_EQ_F(0.85f, cfg.base_drain_per_sec);
    ASSERT_EQ_F(0.035f, cfg.difficulty_factor);
    ASSERT_EQ_F(18.0f, cfg.campfire_light_radius_max);
    ASSERT_EQ_F(1.0f, cfg.campfire_light_intensity_max);
    ASSERT_EQ_INT(3, cfg.carry_limit);
    ASSERT_EQ_F(15.0f, cfg.stoke_min);
    ASSERT_EQ_F(30.0f, cfg.stoke_max);
    /* M3 wood-gathering tunables. */
    ASSERT_EQ_F(2.5f, cfg.pickup_range);
    ASSERT_EQ_F(3.0f, cfg.stoke_range);
    ASSERT_EQ_F(0.10f, cfg.carry_slow_per_prop);
    /* M3 scatter tunables (FR-016: live in BalanceConfig). */
    ASSERT_EQ_U32(32u, cfg.prop_count);
    ASSERT_EQ_F(2.0f, cfg.prop_min_spacing);
    ASSERT_EQ_F(4.0f, cfg.prop_exclusion_radius);
    ASSERT_EQ_F(0.25f, cfg.prop_log_fraction);
    ASSERT_EQ_U32(32u, cfg.prop_max_attempts);
    /* M3 spark burst tunables. */
    ASSERT_EQ_U32(16u, cfg.spark_burst_count);
    ASSERT_EQ_F(0.25f, cfg.spark_life_min_sec);
    ASSERT_EQ_F(0.60f, cfg.spark_life_max_sec);
    ASSERT_EQ_F(1.5f, cfg.spark_speed_min);
    ASSERT_EQ_F(4.0f, cfg.spark_speed_max);
    ASSERT_EQ_F(9.0f, cfg.spark_gravity);
    ASSERT_EQ_F(0.35f, cfg.spark_spawn_radius);
    ASSERT_EQ_F(0.30f, cfg.spark_spawn_y);
    /* M4 enemy threat tunables (M9 retuned defaults). */
    ASSERT_EQ_U32(4u, cfg.enemy_count);
    ASSERT_EQ_F(20.0f, cfg.enemy_spawn_min_radius);
    ASSERT_EQ_F(28.0f, cfg.enemy_spawn_max_radius);
    ASSERT_EQ_F(0.20f, cfg.enemy_approach_rate_min);
    ASSERT_EQ_F(2.20f, cfg.enemy_approach_rate_max);
    ASSERT_EQ_F(1.5f, cfg.enemy_reach_radius);
    ASSERT_EQ_U32(0u, cfg.enemy_light_mode);
    ASSERT_EQ_F(60.0f, cfg.enemy_worst_case_sec);
    /* M4 flashlight tunables. */
    ASSERT_EQ_F(14.0f, cfg.flashlight_range);
    ASSERT_EQ_F(0.9063078f, cfg.flashlight_cos_half_angle);
    ASSERT_EQ_F(4.0f, cfg.flashlight_repel_speed);
    /* M4 audio tunables. */
    ASSERT_EQ_F(70.0f, cfg.audio_threshold_high);
    ASSERT_EQ_F(40.0f, cfg.audio_threshold_mid);
    ASSERT_EQ_F(15.0f, cfg.audio_threshold_low);
    ASSERT_EQ_U32(180u, cfg.audio_cue_interval_ticks);
    ASSERT_EQ_U32(60u, cfg.audio_cue_min_interval_ticks);
    ASSERT_EQ_F(0.35f, cfg.audio_ambience_intensity);
    /* M6 control tunables. */
    ASSERT_EQ_F(2.0f, cfg.dash_distance);
    ASSERT_EQ_F(6.0f, cfg.dash_repel_radius);
    ASSERT_EQ_F(3.0f, cfg.dash_repel_push);
    ASSERT_EQ_U32(120u, cfg.dash_cooldown_ticks);
    ASSERT_EQ_F(1.6f, cfg.swing_accel_threshold_g);
    ASSERT_EQ_U32(18u, cfg.swing_debounce_ticks);
    /* M9 tunables appended after swing_debounce_ticks. */
    ASSERT_EQ_U32(120u, cfg.theft_protection_ticks);
    ASSERT_EQ_U32(30u, cfg.feedback_flash_ticks);
}

TEST(test_balance_config_validation_invariants) {
    BalanceConfig cfg = balance_config_default();
    ASSERT_TRUE(cfg.fuel_min < cfg.fuel_start);
    ASSERT_TRUE(cfg.fuel_start <= cfg.fuel_max);
    ASSERT_TRUE(cfg.analog_deadzone > 0.0f && cfg.analog_deadzone < 1.0f);
    ASSERT_TRUE(cfg.tick_hz > 0);
    ASSERT_TRUE(cfg.world_half_size > 0.0f);
    ASSERT_TRUE(cfg.campfire_light_radius_max > 0.0f);
    ASSERT_TRUE(cfg.campfire_light_intensity_max >= 0.0f);
    ASSERT_TRUE(cfg.stoke_min <= cfg.stoke_max);
    ASSERT_TRUE(cfg.pickup_range > 0.0f);
    ASSERT_TRUE(cfg.stoke_range > 0.0f);
    ASSERT_TRUE(cfg.carry_slow_per_prop >= 0.0f && cfg.carry_slow_per_prop < 1.0f);
    ASSERT_TRUE(cfg.prop_count > 0u && cfg.prop_count <= (u32)MAX_PROPS);
    ASSERT_TRUE(cfg.prop_min_spacing > 0.0f);
    ASSERT_TRUE(cfg.prop_exclusion_radius >= 0.0f);
    ASSERT_TRUE(cfg.prop_log_fraction >= 0.0f && cfg.prop_log_fraction <= 1.0f);
    ASSERT_TRUE(cfg.prop_max_attempts > 0u);
    ASSERT_TRUE(cfg.spark_burst_count > 0u);
    ASSERT_TRUE(cfg.spark_life_min_sec > 0.0f);
    ASSERT_TRUE(cfg.spark_life_min_sec <= cfg.spark_life_max_sec);
    ASSERT_TRUE(cfg.spark_speed_min >= 0.0f);
    ASSERT_TRUE(cfg.spark_speed_min <= cfg.spark_speed_max);
    ASSERT_TRUE(cfg.spark_gravity >= 0.0f);
    ASSERT_TRUE(cfg.spark_spawn_radius >= 0.0f);
    /* M4 validation invariants (research D10). */
    ASSERT_TRUE(cfg.enemy_count > 0u &&
                cfg.enemy_count <= (u32)MAX_ENEMIES);
    ASSERT_TRUE(cfg.enemy_spawn_min_radius <= cfg.enemy_spawn_max_radius);
    ASSERT_TRUE(cfg.enemy_spawn_min_radius >= cfg.campfire_light_radius_max);
    ASSERT_TRUE(cfg.enemy_spawn_max_radius <= cfg.world_half_size);
    ASSERT_TRUE(cfg.enemy_approach_rate_min > 0.0f &&
                cfg.enemy_approach_rate_min <= cfg.enemy_approach_rate_max);
    ASSERT_TRUE(cfg.enemy_reach_radius > 0.0f);
    ASSERT_TRUE(cfg.enemy_light_mode == 0u || cfg.enemy_light_mode == 1u);
    ASSERT_TRUE(cfg.enemy_worst_case_sec > 0.0f);
    ASSERT_TRUE(cfg.flashlight_range > 0.0f);
    ASSERT_TRUE(cfg.flashlight_cos_half_angle > 0.0f &&
                cfg.flashlight_cos_half_angle < 1.0f);
    ASSERT_TRUE(cfg.flashlight_repel_speed > 0.0f);
    ASSERT_TRUE(cfg.audio_threshold_low < cfg.audio_threshold_mid);
    ASSERT_TRUE(cfg.audio_threshold_mid < cfg.audio_threshold_high);
    ASSERT_TRUE(cfg.audio_threshold_high <= cfg.fuel_max);
    ASSERT_TRUE(cfg.audio_threshold_low >= cfg.fuel_min);
    ASSERT_TRUE(cfg.audio_cue_min_interval_ticks > 0u);
    ASSERT_TRUE(cfg.audio_cue_min_interval_ticks <=
                cfg.audio_cue_interval_ticks);
    ASSERT_TRUE(cfg.audio_ambience_intensity >= 0.0f &&
                cfg.audio_ambience_intensity <= 1.0f);
    /* M6 control tunable invariants. */
    ASSERT_TRUE(cfg.dash_distance > 0.0f);
    ASSERT_TRUE(cfg.dash_repel_radius >= 0.0f);
    ASSERT_TRUE(cfg.dash_repel_push >= 0.0f);
    ASSERT_TRUE(cfg.dash_cooldown_ticks > 0u);
    ASSERT_TRUE(cfg.swing_accel_threshold_g > 0.0f);
    ASSERT_TRUE(cfg.swing_debounce_ticks > 0u);
}

/* ---- ElephantState (data-model §3/§4) ------------------------------------ */

TEST(test_elephant_state_init_seed_zero) {
    ElephantState es;
    memset(&es, 0xAA, sizeof es); /* garbage must be fully overwritten */
    elephant_state_init(&es, 0u);
    ASSERT_EQ_U32(0u, es.world_seed);
    ASSERT_EQ_INT(GAME_MODE_SURVIVAL, (int)es.mode);
    ASSERT_EQ_F(0.0f, es.session_time_sec);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_CHILL]);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_HARDCORE]);
    ASSERT_EQ_F(100.0f, es.campfire_fuel);
    for (int i = 0; i < MAX_PROPS; i++) {
        ASSERT_EQ_F(0.0f, es.static_props[i].x);
        ASSERT_EQ_F(0.0f, es.static_props[i].z);
        ASSERT_EQ_INT(0, (int)es.static_props[i].kind);
        ASSERT_EQ_INT(0, (int)es.static_props[i].active);
    }
    BalanceConfig def = balance_config_default();
    ASSERT_MEM_EQ(&def, &es.balance, sizeof def);
}

TEST(test_elephant_state_init_seed_max) {
    ElephantState es;
    memset(&es, 0x55, sizeof es);
    elephant_state_init(&es, UINT32_MAX);
    ASSERT_EQ_U32(UINT32_MAX, es.world_seed);
    ASSERT_EQ_F(0.0f, es.session_time_sec);
    ASSERT_EQ_F(100.0f, es.campfire_fuel);
}

TEST(test_elephant_state_seeds_valid_distinct_stable) {
    ElephantState a, b, c;
    elephant_state_init(&a, 0u);
    elephant_state_init(&b, UINT32_MAX);
    elephant_state_init(&c, 0u);
    ASSERT_TRUE(memcmp(&a, &b, sizeof a) != 0); /* distinct states */
    ASSERT_MEM_EQ(&a, &c, sizeof a);            /* stable re-init */
}

TEST(test_elephant_state_size_layout) {
    /* Exact layout pin: no padding surprises and no room for extra fields.
     * M9 appends two u32 tunables to BalanceConfig (212 -> 220); since
     * ElephantState embeds BalanceConfig by value it grows to 1276 (the
     * save codec serializes only best_times, so the save layout/layout
     * version is unchanged). EnemyTickResult reorders with explicit padding
     * (12 -> 16). */
    ASSERT_EQ_INT(1276, (int)sizeof(ElephantState));
    ASSERT_EQ_INT(220, (int)sizeof(BalanceConfig));
    ASSERT_EQ_INT(16, (int)sizeof(EnemyTickResult));
    ASSERT_EQ_INT(12, (int)sizeof(StaticProp));
    ASSERT_EQ_INT(16, (int)sizeof(Enemy));
    ASSERT_EQ_INT(16, (int)(sizeof(((ElephantState *)0)->enemies) /
                            sizeof(Enemy)));
}

TEST(test_elephant_state_tick_time_and_fuel_clamp) {
    ElephantState es;
    elephant_state_init(&es, 42u);
    for (int i = 0; i < 60; i++)
        elephant_state_tick(&es);
    ASSERT_NEAR(1.0f, es.session_time_sec, 1e-4f); /* 60 × 1/60 */
    /* M9 default config (0.85 + 0.035 drift) drains to ~99.132797 after
     * 60 idle ticks (FR-008; M8 was ~98.9754). */
    ASSERT_NEAR(99.132797f, es.campfire_fuel, 1e-4f);
    ASSERT_TRUE(es.session_time_sec >= 0.0f);

    es.campfire_fuel = -5.0f;
    elephant_state_tick(&es);
    ASSERT_EQ_F(0.0f, es.campfire_fuel); /* clamped to fuel_min */

    es.campfire_fuel = 150.0f;
    elephant_state_tick(&es);
    ASSERT_EQ_F(100.0f, es.campfire_fuel); /* clamped to fuel_max */
}

/* ---- GoldfishContext (data-model §6/§7/§8/§9) ---------------------------- */

TEST(test_goldfish_ctx_init_erases_prior_session) {
    GoldfishContext gc;
    memset(&gc, 0x5A, sizeof gc); /* stale prior-session values */
    goldfish_ctx_init(&gc);
    /* M9: every byte is zero except the documented last_theft_enemy
     * sentinel (0xFFFFFFFFu), including FeedbackState and tail padding. */
    GoldfishContext expected;
    memset(&expected, 0, sizeof expected);
    expected.feedback.last_theft_enemy = 0xFFFFFFFFu;
    ASSERT_MEM_EQ(&expected, &gc, sizeof gc);
    ASSERT_EQ_U32(0u, gc.input_head);
    ASSERT_EQ_U32(0u, gc.spark_head);
    ASSERT_EQ_INT(0, (int)gc.visible_count);
    ASSERT_EQ_U32(0u, (u32)gc.telemetry.tick_index);
    ASSERT_FALSE(gc.player.aim_valid);
    ASSERT_EQ_U32(0u, gc.feedback.theft_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.theft_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.pickup_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.stoke_flash_ticks);
    ASSERT_EQ_U32(0u, gc.feedback.total_stolen);
    ASSERT_EQ_U32(0xFFFFFFFFu, gc.feedback.last_theft_enemy);
}

TEST(test_goldfish_ctx_layout) {
    /* Exact layout pin — no seed/record/fuel field can fit in the bucket.
     * M2 appended CampfireLight (8 bytes); M3 appended the transient carried
     * stack (20 bytes); M4 appended session_over (4 bytes) + AudioState
     * (32 bytes) + 16×AudioEvent (384 bytes) + head/seq (8 bytes) = 428.
     * M9 appends transient FeedbackState (24 bytes at offset 5988) plus
     * 4 bytes tail padding: 5992 -> 6016. */
    ASSERT_EQ_INT(40, (int)sizeof(SimInput));
    ASSERT_EQ_INT(32, (int)sizeof(Spark));
    ASSERT_EQ_INT(24, (int)sizeof(FrameTelemetry));
    ASSERT_EQ_INT(24, (int)sizeof(PlayerTransform));
    ASSERT_EQ_INT(8, (int)sizeof(CampfireLight));
    ASSERT_EQ_INT(32, (int)sizeof(AudioState));
    ASSERT_EQ_INT(24, (int)sizeof(AudioEvent));
    ASSERT_EQ_INT(28, (int)sizeof(FlashlightCone));
    ASSERT_EQ_INT(20, (int)sizeof(GameFlowState));
    ASSERT_EQ_INT(8, (int)sizeof(ControlsState));
    ASSERT_EQ_INT(24, (int)sizeof(FeedbackState));
    ASSERT_EQ_INT(6016, (int)sizeof(GoldfishContext));
}

TEST(test_input_history_ring_wraps_at_32) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 7u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    for (int i = 0; i < 40; i++) {
        in.move_x = (f32)(i % 10) * 0.05f;
        in.move_z = -(f32)(i % 7) * 0.05f;
        sim_tick(&es, &gc, &in);
    }
    ASSERT_EQ_U32(40u % INPUT_HISTORY, gc.input_head); /* 8 */
    ASSERT_EQ_INT(40, (int)gc.telemetry.tick_index);
    /* slot 0 overwritten by tick 32, slot 7 by tick 39; slot 8 keeps tick 8 */
    ASSERT_EQ_F((f32)(32 % 10) * 0.05f, gc.input_history[0].move_x);
    ASSERT_EQ_F((f32)(39 % 10) * 0.05f, gc.input_history[7].move_x);
    ASSERT_EQ_F((f32)(8 % 10) * 0.05f, gc.input_history[8].move_x);
}

TEST(test_spark_pool_capacity_and_init) {
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    ASSERT_EQ_INT(MAX_PARTICLES, (int)(sizeof gc.sparks / sizeof gc.sparks[0]));
    ASSERT_EQ_U32(0u, gc.spark_head);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        ASSERT_EQ_INT(0, (int)gc.sparks[i].active);
        ASSERT_EQ_F(0.0f, gc.sparks[i].life_sec);
    }
}

TEST(test_visible_set_includes_player_and_alive_enemies) {
    /* M4: visible_entity_ids carries id 0 (player) + alive enemy ids
     * 1..enemy_count, capped at MAX_VISIBLE. */
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 1u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_INT(1 + (int)es.enemy_count, (int)gc.visible_count);
    ASSERT_EQ_INT(0, (int)gc.visible_entity_ids[0]); /* player entity id */
    for (u32 i = 0u; i < es.enemy_count; i++) {
        ASSERT_EQ_INT(1, (int)es.enemies[i].alive);
        ASSERT_EQ_INT((int)(i + 1u), (int)gc.visible_entity_ids[i + 1u]);
    }
    ASSERT_TRUE(gc.visible_count <= MAX_VISIBLE);
}

TEST(test_goldfish_record_frame_updates_telemetry) {
    GoldfishContext gc;
    goldfish_ctx_init(&gc);
    goldfish_record_frame(&gc, 2u, false);
    ASSERT_EQ_INT(2, (int)gc.telemetry.catchup_ticks);
    ASSERT_EQ_U32(0u, gc.telemetry.overrun_count);
    ASSERT_EQ_U32(0u, gc.telemetry.input_dropped_count);
    goldfish_record_frame(&gc, 4u, true);
    ASSERT_EQ_INT(4, (int)gc.telemetry.catchup_ticks);
    ASSERT_EQ_U32(1u, gc.telemetry.overrun_count);
    ASSERT_EQ_U32(1u, gc.telemetry.input_dropped_count);
    ASSERT_EQ_U32(0u, (u32)gc.telemetry.tick_index); /* no sim advance */
}

TEST(test_player_aim_valid_mirrors_input) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 3u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.aim_valid = true;
    in.aim_screen_x = 512.0f;
    in.aim_screen_y = 384.0f;
    sim_tick(&es, &gc, &in);
    ASSERT_TRUE(gc.player.aim_valid);
    in.aim_valid = false;
    sim_tick(&es, &gc, &in);
    ASSERT_FALSE(gc.player.aim_valid);
}

TEST(test_player_yaw_follows_aim_vector) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 5u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.aim_valid = true;
    in.aim_screen_x = 768.0f; /* +0.5 normalized: aim to the player's right */
    in.aim_screen_y = 384.0f; /* screen center height */
    sim_tick(&es, &gc, &in);
    ASSERT_TRUE(gc.player.aim_valid);
    ASSERT_TRUE(gc.player.aim_x > gc.player.pos_x);
    ASSERT_NEAR(0.0f, gc.player.aim_z - gc.player.pos_z, 1e-5f);
    ASSERT_NEAR(1.5707964f, gc.player.yaw, 1e-4f); /* +X → π/2 */
}

TEST(test_goldfish_independent_of_world_seed) {
    /* FR-005: no seed/record/fuel state may live in or flow into the
     * goldfish bucket. Same inputs + different world seeds ⇒ identical gc. */
    ElephantState ea, eb;
    GoldfishContext ga, gb;
    elephant_state_init(&ea, 0u);
    elephant_state_init(&eb, UINT32_MAX);
    goldfish_ctx_init(&ga);
    goldfish_ctx_init(&gb);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.aim_valid = true;
    in.aim_screen_x = 700.0f;
    in.aim_screen_y = 300.0f;
    for (int i = 0; i < 120; i++) {
        in.move_x = 0.3f + (f32)(i % 5) * 0.05f;
        in.move_z = -0.2f + (f32)(i % 3) * 0.05f;
        sim_tick(&ea, &ga, &in);
        sim_tick(&eb, &gb, &in);
    }
    ASSERT_MEM_EQ(&ga, &gb, sizeof ga);
}

/* ---- CoreRng (data-model §11, research D8) ------------------------------ */

TEST(test_rng_seed_zero_is_non_degenerate) {
    CoreRng rng;
    core_rng_seed(&rng, 0u);
    ASSERT_TRUE(rng.state != 0u);
    u32 first = core_rng_next_u32(&rng);
    u32 second = core_rng_next_u32(&rng);
    ASSERT_TRUE(first != 0u);
    ASSERT_TRUE(second != first);
}

TEST(test_rng_distinct_seeds_distinct_streams) {
    CoreRng a, b;
    core_rng_seed(&a, 0u);
    core_rng_seed(&b, UINT32_MAX);
    bool differs = false;
    for (int i = 0; i < 16; i++) {
        if (core_rng_next_u32(&a) != core_rng_next_u32(&b))
            differs = true;
    }
    ASSERT_TRUE(differs);
}

TEST(test_rng_is_deterministic) {
    CoreRng a, b;
    core_rng_seed(&a, 12345u);
    core_rng_seed(&b, 12345u);
    for (int i = 0; i < 100; i++)
        ASSERT_EQ_U32(core_rng_next_u32(&a), core_rng_next_u32(&b));
}

TEST(test_rng_next_f32_range) {
    CoreRng rng;
    core_rng_seed(&rng, 99u);
    for (int i = 0; i < 1000; i++) {
        f32 v = core_rng_next_f32(&rng);
        ASSERT_TRUE(v >= 0.0f && v < 1.0f);
    }
}

/* ---- prop scattering (M3, FR-015/FR-016, research D1–D6) ---------------- */

TEST(test_scatter_config_defaults_frozen) {
    BalanceConfig cfg = balance_config_default();
    ASSERT_EQ_U32(32u, cfg.prop_count);
    ASSERT_EQ_F(2.0f, cfg.prop_min_spacing);
    ASSERT_EQ_F(4.0f, cfg.prop_exclusion_radius);
    ASSERT_EQ_F(0.25f, cfg.prop_log_fraction);
    ASSERT_EQ_U32(32u, cfg.prop_max_attempts);
    /* validation invariants (data-model §2) */
    ASSERT_TRUE(cfg.prop_min_spacing > 0.0f);
    ASSERT_TRUE(cfg.prop_exclusion_radius >= 0.0f);
    ASSERT_TRUE(cfg.prop_log_fraction >= 0.0f && cfg.prop_log_fraction <= 1.0f);
    ASSERT_TRUE(cfg.prop_count <= (u32)MAX_PROPS);
    ASSERT_TRUE(cfg.prop_max_attempts > 0u);
}

TEST(test_scatter_positions_inside_clearing_outside_exclusion) {
    ElephantState es;
    elephant_state_init(&es, 0x5EED1234u);
    prop_scatter_apply(&es);
    const f32 half = es.balance.world_half_size;
    const BalanceConfig cfg = balance_config_default();
    const f32 excl2 = cfg.prop_exclusion_radius * cfg.prop_exclusion_radius;
    u32 placed = 0u;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (!es.static_props[i].active)
            continue;
        placed++;
        const f32 x = es.static_props[i].x;
        const f32 z = es.static_props[i].z;
        ASSERT_TRUE(x >= -half && x <= half);
        ASSERT_TRUE(z >= -half && z <= half);
        ASSERT_TRUE(x * x + z * z >= excl2); /* boundary-inclusive (D6) */
    }
    ASSERT_EQ_U32(cfg.prop_count, placed);
}

TEST(test_scatter_minimum_spacing_holds) {
    ElephantState es;
    elephant_state_init(&es, 0x5EED1234u);
    prop_scatter_apply(&es);
    const BalanceConfig cfg = balance_config_default();
    const f32 spacing2 = cfg.prop_min_spacing * cfg.prop_min_spacing;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (!es.static_props[i].active)
            continue;
        for (int j = i + 1; j < MAX_PROPS; j++) {
            if (!es.static_props[j].active)
                continue;
            const f32 dx = es.static_props[i].x - es.static_props[j].x;
            const f32 dz = es.static_props[i].z - es.static_props[j].z;
            ASSERT_TRUE(dx * dx + dz * dz >= spacing2);
        }
    }
}

TEST(test_scatter_count_and_flags) {
    ElephantState es;
    elephant_state_init(&es, 42u);
    prop_scatter_apply(&es);
    const BalanceConfig cfg = balance_config_default();
    u32 placed = 0u;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (es.static_props[i].active) {
            placed++;
            ASSERT_TRUE(es.static_props[i].kind == 0u ||
                        es.static_props[i].kind == 1u);
        }
    }
    ASSERT_EQ_U32(cfg.prop_count, placed);
}

TEST(test_scatter_capacity_clamped_no_overflow) {
    typedef struct GuardedProps {
        StaticProp props[MAX_PROPS];
        u32 canary;
    } GuardedProps;
    GuardedProps g;
    memset(&g, 0xA5, sizeof g); /* poison */
    g.canary = 0xDEADBEEFu;
    BalanceConfig cfg = balance_config_default();
    cfg.prop_count = (u32)MAX_PROPS + 10u;
    const u32 placed = prop_scatter_generate(g.props, 7u, &cfg, 30.0f);
    ASSERT_EQ_U32((u32)MAX_PROPS, placed);
    ASSERT_EQ_U32(0xDEADBEEFu, g.canary);
    for (int i = 0; i < MAX_PROPS; i++)
        ASSERT_EQ_INT(1, g.props[i].active);
}

TEST(test_scatter_tail_zeroed_below_count) {
    StaticProp props[MAX_PROPS];
    memset(props, 0xCC, sizeof props); /* poison to prove zero-fill */
    BalanceConfig cfg = balance_config_default();
    cfg.prop_count = 5u;
    const u32 placed = prop_scatter_generate(props, 11u, &cfg, 30.0f);
    ASSERT_EQ_U32(5u, placed);
    for (int i = 0; i < 5; i++)
        ASSERT_EQ_INT(1, props[i].active);
    for (int i = 5; i < MAX_PROPS; i++) {
        ASSERT_EQ_F(0.0f, props[i].x);
        ASSERT_EQ_F(0.0f, props[i].z);
        ASSERT_EQ_INT(0, props[i].kind);
        ASSERT_EQ_INT(0, props[i].active);
    }
}

TEST(test_scatter_kind_fractions_extremes) {
    StaticProp props[MAX_PROPS];
    BalanceConfig cfg = balance_config_default();
    cfg.prop_log_fraction = 0.0f;
    u32 n = prop_scatter_generate(props, 5u, &cfg, 30.0f);
    ASSERT_EQ_U32(cfg.prop_count, n);
    for (u32 i = 0; i < n; i++)
        ASSERT_EQ_INT(0, props[i].kind);
    cfg.prop_log_fraction = 1.0f;
    n = prop_scatter_generate(props, 5u, &cfg, 30.0f);
    ASSERT_EQ_U32(cfg.prop_count, n);
    for (u32 i = 0; i < n; i++)
        ASSERT_EQ_INT(1, props[i].kind);
}

TEST(test_scatter_apply_pure_and_idempotent) {
    ElephantState es;
    elephant_state_init(&es, 0xCAFEBABEu);
    es.session_time_sec = 12.5f;
    es.campfire_fuel = 77.25f;
    es.best_times[GAME_MODE_SURVIVAL] = 3.5f;
    for (int i = 0; i < 10; i++)
        elephant_state_tick(&es);

    ElephantState before = es;
    prop_scatter_apply(&es);
    /* static_props changed ... */
    ASSERT_TRUE(memcmp(before.static_props, es.static_props,
                       sizeof es.static_props) != 0);
    /* ... and nothing else did */
    ASSERT_EQ_U32(before.world_seed, es.world_seed);
    ASSERT_EQ_F(before.best_times[GAME_MODE_SURVIVAL],
                es.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(before.session_time_sec, es.session_time_sec);
    ASSERT_EQ_F(before.campfire_fuel, es.campfire_fuel);
    ASSERT_MEM_EQ(&before.balance, &es.balance, sizeof es.balance);
    /* idempotent per seed */
    StaticProp first[MAX_PROPS];
    memcpy(first, es.static_props, sizeof first);
    prop_scatter_apply(&es);
    ASSERT_MEM_EQ(first, es.static_props, sizeof first);
}

TEST(test_scatter_custom_config_deterministic) {
    BalanceConfig cfg = balance_config_default();
    cfg.prop_count = 16u;
    cfg.prop_min_spacing = 3.0f;
    cfg.prop_exclusion_radius = 5.0f;
    cfg.prop_log_fraction = 0.5f;
    StaticProp a[MAX_PROPS], b[MAX_PROPS];
    const u32 na = prop_scatter_generate(a, 0xABCDEF01u, &cfg, 30.0f);
    const u32 nb = prop_scatter_generate(b, 0xABCDEF01u, &cfg, 30.0f);
    ASSERT_EQ_U32(16u, na);
    ASSERT_EQ_U32(na, nb);
    ASSERT_MEM_EQ(a, b, sizeof a);
    /* custom geometry rules honored */
    const f32 spacing2 = cfg.prop_min_spacing * cfg.prop_min_spacing;
    for (u32 i = 0; i < na; i++) {
        ASSERT_EQ_INT(1, a[i].active);
        for (u32 j = i + 1u; j < na; j++) {
            const f32 dx = a[i].x - a[j].x;
            const f32 dz = a[i].z - a[j].z;
            ASSERT_TRUE(dx * dx + dz * dz >= spacing2);
        }
    }
}

void nf_suite_egm_state_run(void) {
    printf("\n[suite] EGM state\n");
    RUN_TEST(test_constants_frozen);
    RUN_TEST(test_balance_config_defaults);
    RUN_TEST(test_balance_config_validation_invariants);
    RUN_TEST(test_elephant_state_init_seed_zero);
    RUN_TEST(test_elephant_state_init_seed_max);
    RUN_TEST(test_elephant_state_seeds_valid_distinct_stable);
    RUN_TEST(test_elephant_state_size_layout);
    RUN_TEST(test_elephant_state_tick_time_and_fuel_clamp);
    RUN_TEST(test_goldfish_ctx_init_erases_prior_session);
    RUN_TEST(test_goldfish_ctx_layout);
    RUN_TEST(test_input_history_ring_wraps_at_32);
    RUN_TEST(test_spark_pool_capacity_and_init);
    RUN_TEST(test_visible_set_includes_player_and_alive_enemies);
    RUN_TEST(test_goldfish_record_frame_updates_telemetry);
    RUN_TEST(test_player_aim_valid_mirrors_input);
    RUN_TEST(test_player_yaw_follows_aim_vector);
    RUN_TEST(test_goldfish_independent_of_world_seed);
    RUN_TEST(test_rng_seed_zero_is_non_degenerate);
    RUN_TEST(test_rng_distinct_seeds_distinct_streams);
    RUN_TEST(test_rng_is_deterministic);
    RUN_TEST(test_rng_next_f32_range);
    RUN_TEST(test_scatter_config_defaults_frozen);
    RUN_TEST(test_scatter_positions_inside_clearing_outside_exclusion);
    RUN_TEST(test_scatter_minimum_spacing_holds);
    RUN_TEST(test_scatter_count_and_flags);
    RUN_TEST(test_scatter_capacity_clamped_no_overflow);
    RUN_TEST(test_scatter_tail_zeroed_below_count);
    RUN_TEST(test_scatter_kind_fractions_extremes);
    RUN_TEST(test_scatter_apply_pure_and_idempotent);
    RUN_TEST(test_scatter_custom_config_deterministic);
}
