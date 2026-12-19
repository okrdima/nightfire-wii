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
    es->session_time_sec += SIM_DT_SEC; /* fixed operation order (research D8) */
    if (es->campfire_fuel < es->balance.fuel_min)
        es->campfire_fuel = es->balance.fuel_min;
    else if (es->campfire_fuel > es->balance.fuel_max)
        es->campfire_fuel = es->balance.fuel_max;
}
