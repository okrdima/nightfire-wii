/* flashlight.c — pure flashlight cone geometry (M4, FR-024, research D5). */
#include "flashlight.h"

#include <math.h>
#include <string.h>

#include "goldfish_ctx.h"

FlashlightCone flashlight_cone_from_aim(f32 origin_x, f32 origin_z,
                                        f32 aim_x, f32 aim_z, bool aim_valid,
                                        const BalanceConfig *cfg) {
    FlashlightCone cone;
    memset(&cone, 0, sizeof cone);
    cone.origin_x = origin_x;
    cone.origin_z = origin_z;
    if (cfg != 0) {
        cone.range = cfg->flashlight_range;
        cone.cos_half_angle = cfg->flashlight_cos_half_angle;
    }
    if (!aim_valid || cfg == 0)
        return cone;

    const f32 dx = aim_x - origin_x;
    const f32 dz = aim_z - origin_z;
    const f32 d2 = dx * dx + dz * dz;
    if (d2 <= 0.0f)
        return cone;
    const f32 d = sqrtf(d2);
    if (d <= FLASHLIGHT_AIM_EPSILON)
        return cone;

    cone.dir_x = dx / d;
    cone.dir_z = dz / d;
    cone.active = 1u;
    return cone;
}

FlashlightCone flashlight_cone_from_player(const struct PlayerTransform *player,
                                           const BalanceConfig *cfg) {
    if (player == 0)
        return flashlight_cone_from_aim(0.0f, 0.0f, 0.0f, 0.0f, false, cfg);
    return flashlight_cone_from_aim(player->pos_x, player->pos_z,
                                    player->aim_x, player->aim_z,
                                    player->aim_valid, cfg);
}

bool flashlight_contains(const FlashlightCone *cone, f32 x, f32 z) {
    if (cone == 0 || !cone->active)
        return false;

    const f32 dx = x - cone->origin_x;
    const f32 dz = z - cone->origin_z;
    const f32 d2 = dx * dx + dz * dz;
    if (d2 > cone->range * cone->range)
        return false;
    if (d2 <= 0.0f)
        return true; /* at the flashlight origin */

    const f32 dot = dx * cone->dir_x + dz * cone->dir_z;
    if (dot <= 0.0f)
        return false;
    const f32 c = cone->cos_half_angle;
    return dot * dot >= c * c * d2; /* inclusive cone edge */
}
