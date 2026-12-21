/* flashlight.h — pure flashlight cone geometry (M4, FR-024, research D5).
 *
 * Hardware-free core: the cone is derived each tick from the player's
 * IR-projected aim (PlayerTransform.aim_x/aim_z). No state, no heap, no
 * globals, no wall clock.
 */
#ifndef NF_CORE_FLASHLIGHT_H
#define NF_CORE_FLASHLIGHT_H

#include <stdbool.h>

#include "balance_config.h"
#include "core_types.h"

/* Minimum aim-vector length for an active cone. */
#define FLASHLIGHT_AIM_EPSILON 1e-4f

typedef struct FlashlightCone {
    f32 origin_x, origin_z; /* player position                        */
    f32 dir_x, dir_z;       /* unit direction player→aim (0,0 if off) */
    f32 range;              /* cfg->flashlight_range                  */
    f32 cos_half_angle;     /* cfg->flashlight_cos_half_angle         */
    u8  active;             /* 1 iff aim_valid and non-degenerate     */
} FlashlightCone;

/* Forward declaration for the player wrapper (defined in goldfish_ctx.h);
 * avoids an include cycle between core headers. */
struct PlayerTransform;

/* Pure cone constructor from projected ground aim (PRD §3 IR aim).
 * Active iff aim_valid and |aim - origin| > FLASHLIGHT_AIM_EPSILON. */
FlashlightCone flashlight_cone_from_aim(f32 origin_x, f32 origin_z,
                                        f32 aim_x, f32 aim_z, bool aim_valid,
                                        const BalanceConfig *cfg);

/* Wrapper using PlayerTransform; pure read-only. */
FlashlightCone flashlight_cone_from_player(const struct PlayerTransform *player,
                                           const BalanceConfig *cfg);

/* Pure cone geometry check (FR-024): true iff active, squared distance
 * <= range^2, and (at origin or dot > 0 && dot^2 >= cos^2 * d^2).
 * Boundaries are inclusive. Never reads or mutates global state. */
bool flashlight_contains(const FlashlightCone *cone, f32 x, f32 z);

#endif /* NF_CORE_FLASHLIGHT_H */
