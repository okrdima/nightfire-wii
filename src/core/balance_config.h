/* BalanceConfig — single source of truth for tunables (data-model §2,
 * contracts/core-api.md). Values frozen per research D4; M2 reads tick_hz,
 * analog_deadzone, player_speed_units_per_sec, world_half_size, the fuel
 * block, and the campfire light endpoints (research D3).
 */
#ifndef NF_CORE_BALANCE_CONFIG_H
#define NF_CORE_BALANCE_CONFIG_H

#include "core_types.h"

#define TICK_HZ 60
#define SIM_DT_SEC (1.0f / (f32)TICK_HZ)

typedef struct BalanceConfig {
    u32 tick_hz;                    /* 60                        */
    f32 analog_deadzone;            /* 0.15f                     */
    f32 player_speed_units_per_sec; /* 8.0f                      */
    f32 world_half_size;            /* 30.0f                     */
    f32 fuel_start, fuel_min, fuel_max;   /* 100, 0, 100         */
    f32 base_drain_per_sec;         /* 1.0f   (M2)               */
    f32 difficulty_factor;          /* 0.05f  (M2)               */
    f32 campfire_light_radius_max;  /* 18.0f  (M2, D3)           */
    f32 campfire_light_intensity_max; /* 1.0f (M2, D3)           */
    u32 carry_limit;                /* 3      (M3)               */
    f32 stoke_min, stoke_max;       /* 15, 30 (M3)               */
} BalanceConfig;

/* Returns the frozen default table (research D4). Pure, returns by value. */
BalanceConfig balance_config_default(void);

#endif /* NF_CORE_BALANCE_CONFIG_H */
