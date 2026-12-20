/* BalanceConfig — single source of truth for tunables (data-model §2,
 * contracts/core-api.md). Values frozen per research D4; M2 reads tick_hz,
 * analog_deadzone, player_speed_units_per_sec, world_half_size, the fuel
 * block, and the campfire light endpoints (research D3). M3 reads the prop
 * scatter block (FR-016), the pickup/stoke/carry block (FR-017/FR-018), and
 * the spark burst block (FR-019).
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
    /* M3 wood-gathering tunables (FR-016/017/018/019). */
    f32 pickup_range;               /* 2.5f   nearest-prop reach */
    f32 stoke_range;                /* 3.0f   campfire reach     */
    f32 carry_slow_per_prop;        /* 0.10f  speed penalty/prop */
    /* M3 scatter tunables (FR-016: single source of truth). */
    u32 prop_count;                 /* 32     clamped to MAX_PROPS */
    f32 prop_min_spacing;           /* 2.0f                       */
    f32 prop_exclusion_radius;      /* 4.0f   campfire keep-out   */
    f32 prop_log_fraction;          /* 0.25f  P(kind == 1)        */
    u32 prop_max_attempts;          /* 32     per-prop budget     */
    /* M3 spark burst tunables (FR-019). */
    u32 spark_burst_count;          /* 16     particles per stoke */
    f32 spark_life_min_sec;         /* 0.25f                      */
    f32 spark_life_max_sec;         /* 0.60f                      */
    f32 spark_speed_min;            /* 1.5f   units/sec           */
    f32 spark_speed_max;            /* 4.0f   units/sec           */
    f32 spark_gravity;              /* 9.0f   units/sec^2         */
    f32 spark_spawn_radius;         /* 0.35f  horizontal jitter   */
    f32 spark_spawn_y;              /* 0.30f  spawn height        */
} BalanceConfig;

/* Returns the frozen default table (research D4). Pure, returns by value. */
BalanceConfig balance_config_default(void);

#endif /* NF_CORE_BALANCE_CONFIG_H */
