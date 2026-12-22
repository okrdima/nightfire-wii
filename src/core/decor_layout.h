/* decor_layout.h — deterministic non-gameplay decoration descriptors (M7,
 * contracts/core-api.md §3, research D10).
 *
 * Hardware-free core: no heap, no CoreRng, no wall clock, no EGM writes.
 */
#ifndef NF_CORE_DECOR_LAYOUT_H
#define NF_CORE_DECOR_LAYOUT_H

#include "core_types.h"
#include "elephant_state.h" /* StaticProp, MAX_PROPS */

#define MAX_DECOR 96
#define DECOR_TARGET_COUNT 72
#define DECOR_INNER_CLEAR_RADIUS 6.0f
#define DECOR_PROP_CLEARANCE 2.5f
#define DECOR_MIN_SPACING 1.6f
#define DECOR_EDGE_MARGIN 1.0f
#define DECOR_MAX_ATTEMPTS 24

typedef enum DecorKind {
    DECOR_PINE = 0,
    DECOR_BUSH,
    DECOR_ROCK,
    DECOR_GRASS,
    DECOR_MUSHROOM,
    DECOR_LANTERN,
    DECOR_KIND_COUNT
} DecorKind;

typedef struct DecorInstance {
    f32 x, z;
    f32 yaw_deg;
    f32 scale;
    u8  kind;
    u8  variant;
    u8  active;
    u8  pad;
} DecorInstance;

/* Zero-fills out[0..cap) and places up to min(cap, DECOR_TARGET_COUNT)
 * deterministic decor instances from world_seed, respecting bounds, fire
 * keep-out, active-prop clearance and minimum spacing. Returns placed count. */
u32 decor_layout_generate(DecorInstance *out, u32 cap,
                          u32 world_seed, f32 world_half_size,
                          const StaticProp *props, u32 prop_count);

#endif /* NF_CORE_DECOR_LAYOUT_H */
