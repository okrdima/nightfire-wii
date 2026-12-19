/* ElephantState — persistent world state implementation (FR-004).
 * Pure mutation only: no heap, no globals, no wall-clock access.
 */
#include "elephant_state.h"

#include <string.h>

BalanceConfig balance_config_default(void) {
    BalanceConfig cfg;
    cfg.tick_hz = TICK_HZ;
    cfg.analog_deadzone = 0.15f;
    cfg.player_speed_units_per_sec = 8.0f;
    cfg.world_half_size = 30.0f;
    cfg.fuel_start = 100.0f;
    cfg.fuel_min = 0.0f;
    cfg.fuel_max = 100.0f;
    cfg.base_drain_per_sec = 1.0f;
    cfg.difficulty_factor = 0.05f;
    cfg.campfire_light_radius_max = 18.0f;
    cfg.campfire_light_intensity_max = 1.0f;
    cfg.carry_limit = 3u;
    cfg.stoke_min = 15.0f;
    cfg.stoke_max = 30.0f;
    return cfg;
}

void elephant_state_init(ElephantState *es, u32 world_seed) {
    memset(es, 0, sizeof *es); /* zeroes props and padding deterministically */
    es->world_seed = world_seed;
    es->best_time_sec = 0.0f;
    es->session_time_sec = 0.0f;
    es->balance = balance_config_default();
    es->campfire_fuel = es->balance.fuel_start;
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
