/* campfire_light.h — derived campfire light parameters (data-model §4,
 * contracts/core-api.md, research D3).
 *
 * CampfireLight is GOLDFISH state: recomputed from campfire_fuel every tick by
 * sim_tick(), never authoritative and never serialized. The mapping itself is
 * a pure function with no state, so M3 stoking relights with no bookkeeping.
 */
#ifndef NF_CORE_CAMPFIRE_LIGHT_H
#define NF_CORE_CAMPFIRE_LIGHT_H

#include "balance_config.h"

typedef struct CampfireLight {
    f32 radius;    /* world units, 0 .. campfire_light_radius_max   */
    f32 intensity; /* diffuse brightness, 0 .. campfire_light_intensity_max */
} CampfireLight;

/* Pure linear map (FR-011): t = clamp(fuel, fuel_min, fuel_max) / fuel_max;
 * radius = t * cfg->campfire_light_radius_max;
 * intensity = t * cfg->campfire_light_intensity_max.
 * fuel <= fuel_min => {0.0f, 0.0f}. Never reads state, never allocates. */
CampfireLight campfire_light_from_fuel(f32 fuel, const BalanceConfig *cfg);

#endif /* NF_CORE_CAMPFIRE_LIGHT_H */
