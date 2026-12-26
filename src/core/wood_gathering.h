/* wood_gathering.h — pickup / carry / stoke state transitions (M3, US2).
 *
 * Pure core functions over explicit EGM state (FR-017/FR-018/FR-020):
 *  - ElephantState writes are limited to static_props[i].active (pickup) and
 *    campfire_fuel (stoke), both through these sanctioned transitions.
 *  - GoldfishContext carries the transient carried kinds/count and receives
 *    the stoke spark burst (FR-019); it never stores persistent data.
 *  - No heap, no globals, no wall clock, no hardware headers.
 */
#ifndef NF_CORE_WOOD_GATHERING_H
#define NF_CORE_WOOD_GATHERING_H

#include <stdbool.h>

#include "balance_config.h"
#include "core_types.h"
#include "elephant_state.h"
#include "goldfish_ctx.h"

/* Prop kinds (StaticProp.kind, M3 semantics). */
#define WOOD_KIND_BRANCH 0u
#define WOOD_KIND_LOG 1u

/* Picked props respawn at their original spot after this many simulation
 * ticks (3 s at 60 Hz; fits the one-byte StaticProp respawn timer). */
#define WOOD_RESPAWN_TICKS (3u * (u32)TICK_HZ)

/* Pick up the nearest active prop within pickup_range (inclusive boundary:
 * dist^2 <= pickup_range^2; lowest index wins ties). Rejected when
 * carried_count >= min(carry_limit, MAX_CARRIED). On success the prop's
 * active flag becomes 0, its kind is pushed onto the carried LIFO stack, and
 * campfire_fuel is untouched. Returns 1 on pickup, 0 otherwise. */
u32 wood_pickup(ElephantState *es, GoldfishContext *gc, f32 player_x,
                f32 player_z);

/* Advance respawn timers for inactive props once per playing tick. When a
 * timer reaches zero the prop becomes active again at its original x/z/kind.
 * Returns the number of props respawned this tick. Deterministic. */
u32 wood_respawn_tick(ElephantState *es);

/* Stoke the campfire when the player is within stoke_range (inclusive) and
 * at least one prop is carried. Consumes one carried prop (LIFO): a branch
 * adds stoke_min fuel, a log adds stoke_max fuel, clamped to [fuel_min,
 * fuel_max] (excess discarded). Emits a spark burst into gc->sparks via the
 * Goldfish-only spark module. Returns the fuel actually added (0 on no-op). */
f32 wood_stoke(ElephantState *es, GoldfishContext *gc, f32 player_x,
               f32 player_z);

/* Context-sensitive interact action (PRD §3, A button): stoke when near the
 * campfire with carried wood, otherwise attempt a pickup. */
void wood_handle_interact(ElephantState *es, GoldfishContext *gc,
                          f32 player_x, f32 player_z);

/* True when (player_x, player_z) is within stoke_range of the campfire. */
bool wood_near_campfire(const ElephantState *es, f32 player_x,
                        f32 player_z);

#endif /* NF_CORE_WOOD_GATHERING_H */
