/* decor_layout.h — deterministic non-gameplay decoration descriptors (M8,
 * contracts/platform-interface.md, data-model §4).
 *
 * Hardware-free core: no heap, no CoreRng, no wall clock, no EGM writes.
 */
#ifndef NF_CORE_DECOR_LAYOUT_H
#define NF_CORE_DECOR_LAYOUT_H

#include "core_types.h"
#include "elephant_state.h" /* StaticProp, MAX_PROPS */

#define MAX_DECOR 192
#define DECOR_TARGET_COUNT 180
#define DECOR_PINE_RING_COUNT 48
#define DECOR_PINE_RING_MIN_FRAC 0.68f
#define DECOR_PINE_RING_MAX_FRAC 0.94f
#define DECOR_MID_PINE_COUNT 36
#define DECOR_MID_PINE_MIN_FRAC 0.42f
#define DECOR_MID_PINE_MAX_FRAC 0.68f
#define DECOR_RIDGE_COUNT 24
#define DECOR_RIDGE_MIN_FRAC 0.98f
#define DECOR_RIDGE_MAX_FRAC 1.35f
#define DECOR_RIDGE_MIN_SPACING 3.0f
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
    DECOR_FALLEN_LOG,
    DECOR_FERN,           /* M9 */
    DECOR_RIDGE,          /* M9 */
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
 * deterministic decor instances from world_seed. Phases in order: (A) outer
 * 48-pine ring, (B) 36-pine mid wall over 40 sectors skipping cardinal
 * sectors 0/10/20/30, (C) 24 distant ridge silhouettes in [0.98,1.35]*half
 * with 3.0 pair spacing, (D) mixed scatter up to the remaining target slots
 * including ferns. Non-ridge instances respect bounds, fire keep-out,
 * active-prop clearance, minimum spacing, inner-band kind restrictions and
 * the overall lantern cap; ridge is exempt from non-ridge rules.
 * Returns placed count. */
u32 decor_layout_generate(DecorInstance *out, u32 cap,
                          u32 world_seed, f32 world_half_size,
                          const StaticProp *props, u32 prop_count);

#endif /* NF_CORE_DECOR_LAYOUT_H */
