/* campfire_light.c — pure linear fuel → light mapping (FR-011, research D3).
 *
 * t = clamp(fuel, fuel_min, fuel_max) / fuel_max;
 * radius = t * cfg->campfire_light_radius_max;
 * intensity = t * cfg->campfire_light_intensity_max.
 * No state, no allocation, no hardware headers.
 */
#include "campfire_light.h"

CampfireLight campfire_light_from_fuel(f32 fuel, const BalanceConfig *cfg) {
    CampfireLight out;
    out.radius = 0.0f;
    out.intensity = 0.0f;

    if (cfg == 0)
        return out;

    f32 f = fuel;
    if (!(f >= cfg->fuel_min)) /* also maps NaN to the low endpoint */
        f = cfg->fuel_min;
    else if (f > cfg->fuel_max)
        f = cfg->fuel_max;

    if (f <= cfg->fuel_min || cfg->fuel_max <= 0.0f)
        return out; /* fuel <= fuel_min => exactly {0.0f, 0.0f} */

    const f32 t = f / cfg->fuel_max;
    out.radius = t * cfg->campfire_light_radius_max;
    out.intensity = t * cfg->campfire_light_intensity_max;
    return out;
}
