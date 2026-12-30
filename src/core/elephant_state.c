/* ElephantState — persistent world state implementation (FR-004).
 * Pure mutation only: no heap, no globals, no wall-clock access.
 */
#include "elephant_state.h"

#include <string.h>

#include "enemy.h"
#include "game_mode.h"

BalanceConfig balance_config_default(void) {
    BalanceConfig cfg;
    cfg.tick_hz = TICK_HZ;
    cfg.analog_deadzone = 0.15f;
    cfg.player_speed_units_per_sec = 8.0f;
    cfg.world_half_size = 30.0f;
    cfg.fuel_start = 100.0f;
    cfg.fuel_min = 0.0f;
    cfg.fuel_max = 100.0f;
    cfg.base_drain_per_sec = 0.85f;
    cfg.difficulty_factor = 0.035f;
    cfg.campfire_light_radius_max = 18.0f;
    cfg.campfire_light_intensity_max = 1.0f;
    cfg.carry_limit = 3u;
    cfg.stoke_min = 15.0f;
    cfg.stoke_max = 30.0f;
    cfg.pickup_range = 2.5f;
    cfg.stoke_range = 3.0f;
    cfg.carry_slow_per_prop = 0.10f;
    cfg.prop_count = 32u;
    cfg.prop_min_spacing = 2.0f;
    cfg.prop_exclusion_radius = 4.0f;
    cfg.prop_log_fraction = 0.25f;
    cfg.prop_max_attempts = 32u;
    cfg.spark_burst_count = 16u;
    cfg.spark_life_min_sec = 0.25f;
    cfg.spark_life_max_sec = 0.60f;
    cfg.spark_speed_min = 1.5f;
    cfg.spark_speed_max = 4.0f;
    cfg.spark_gravity = 9.0f;
    cfg.spark_spawn_radius = 0.35f;
    cfg.spark_spawn_y = 0.30f;
    /* M4 enemy/flashlight/audio tunables (research D10/M9). */
    cfg.enemy_count = 4u;
    cfg.enemy_spawn_min_radius = 20.0f;
    cfg.enemy_spawn_max_radius = 28.0f;
    cfg.enemy_approach_rate_min = 0.20f;
    cfg.enemy_approach_rate_max = 2.20f;
    cfg.enemy_reach_radius = 1.5f;
    cfg.enemy_light_mode = 0u;
    cfg.enemy_worst_case_sec = 60.0f;
    cfg.flashlight_range = 14.0f;
    cfg.flashlight_cos_half_angle = 0.9063078f;
    cfg.flashlight_repel_speed = 4.0f;
    cfg.audio_threshold_high = 70.0f;
    cfg.audio_threshold_mid = 40.0f;
    cfg.audio_threshold_low = 15.0f;
    cfg.audio_cue_interval_ticks = 180u;
    cfg.audio_cue_min_interval_ticks = 60u;
    cfg.audio_ambience_intensity = 0.35f;
    /* M6 control tunables (research D6/D7). */
    cfg.dash_distance = 2.0f;
    cfg.dash_repel_radius = 6.0f;
    cfg.dash_repel_push = 3.0f;
    cfg.dash_cooldown_ticks = 120u;
    cfg.swing_accel_threshold_g = 1.6f;
    cfg.swing_debounce_ticks = 18u;
    /* M9 theft/feedback tunables (FR-087/FR-088). */
    cfg.theft_protection_ticks = 120u;
    cfg.feedback_flash_ticks = 30u;
    return cfg;
}

void elephant_state_init(ElephantState *es, u32 world_seed) {
    memset(es, 0, sizeof *es); /* zeroes props, records, and padding */
    es->world_seed = world_seed;
    es->mode = GAME_MODE_SURVIVAL;
    es->balance = balance_config_for_mode(GAME_MODE_SURVIVAL);
    es->session_time_sec = 0.0f;
    es->campfire_fuel = es->balance.fuel_start;
    /* M4 FR-022: deterministic seeded enemy spawn outside the init light
     * radius. enemy_spawn_apply writes only enemies[] / enemy_count. */
    enemy_spawn_apply(es);
}

void elephant_state_tick(ElephantState *es) {
    const BalanceConfig *cfg = &es->balance;

    /* FR-008/009/010 pinned order (research D1):
     *   1. drain from the PRE-increment session_time_sec
     *   2. subtract drain * SIM_DT_SEC
     *   3. clamp to [fuel_min, fuel_max]
     *   4. session_time_sec += SIM_DT_SEC
     * The order is load-bearing: tick 0 decays at exactly base_drain_per_sec. */
    const f32 drain = cfg->base_drain_per_sec
                    + es->session_time_sec * cfg->difficulty_factor;
    f32 fuel = es->campfire_fuel - drain * SIM_DT_SEC;
    if (fuel < cfg->fuel_min)
        fuel = cfg->fuel_min;
    else if (fuel > cfg->fuel_max)
        fuel = cfg->fuel_max;
    es->campfire_fuel = fuel;
    es->session_time_sec += SIM_DT_SEC;
}

f32 elephant_best_time_for_mode(const ElephantState *es, GameMode mode) {
    if (es == NULL || (u32)mode >= (u32)GAME_MODE_COUNT)
        return 0.0f;
    return es->best_times[(u32)mode];
}

f32 elephant_best_time(const ElephantState *es) {
    if (es == NULL)
        return 0.0f;
    return elephant_best_time_for_mode(es, es->mode);
}
