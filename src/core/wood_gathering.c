/* wood_gathering.c — pickup / carry / stoke state transitions (M3, US2).
 *
 * Deterministic pure functions over explicit state; no heap, no globals, no
 * wall clock. Fuel gain rule (pinned by tests): branch (kind 0) -> stoke_min,
 * log (kind 1) -> stoke_max, both from BalanceConfig (FR-018).
 */
#include "wood_gathering.h"

#include <string.h>

#include "audio.h"
#include "spark.h"

_Static_assert(WOOD_RESPAWN_TICKS <= 255u,
               "WOOD_RESPAWN_TICKS must fit StaticProp.respawn_timer");

static u32 effective_carry_limit(const ElephantState *es) {
    const u32 limit = es->balance.carry_limit;
    return (limit < (u32)MAX_CARRIED) ? limit : (u32)MAX_CARRIED;
}

bool wood_near_campfire(const ElephantState *es, f32 player_x,
                        f32 player_z) {
    if (es == 0)
        return false;
    const f32 r = es->balance.stoke_range;
    return player_x * player_x + player_z * player_z <= r * r;
}

u32 wood_pickup(ElephantState *es, GoldfishContext *gc, f32 player_x,
                f32 player_z) {
    if (es == 0 || gc == 0)
        return 0u;
    if (gc->carried_count >= effective_carry_limit(es))
        return 0u; /* carry cap enforced at the state-transition level */

    const f32 range = es->balance.pickup_range;
    const f32 range2 = range * range;
    int best = -1;
    f32 best_d2 = 0.0f;

    for (u32 i = 0u; i < (u32)MAX_PROPS; i++) {
        const StaticProp *p = &es->static_props[i];
        if (!p->active)
            continue;
        const f32 dx = p->x - player_x;
        const f32 dz = p->z - player_z;
        const f32 d2 = dx * dx + dz * dz;
        if (d2 > range2)
            continue; /* strictly outside pickup range */
        if (best < 0 || d2 < best_d2) {
            best = (int)i;
            best_d2 = d2;
        }
    }
    if (best < 0)
        return 0u;

    es->static_props[best].active = 0u; /* removed from the world */
    es->static_props[best].respawn_timer = (u8)WOOD_RESPAWN_TICKS;
    const u16 kind = es->static_props[best].kind;
    gc->carried_kinds[gc->carried_count] =
        (kind == WOOD_KIND_LOG) ? (u16)WOOD_KIND_LOG : (u16)WOOD_KIND_BRANCH;
    gc->carried_count++;
    /* M9: immediate HUD feedback flash on successful pickup only. */
    gc->feedback.pickup_flash_ticks = es->balance.feedback_flash_ticks;
    /* FR-025: pickup feedback is a core-emitted audio event. */
    (void)audio_emit_event(gc, (u32)AUDIO_CUE_PICKUP, 1.0f);
    return 1u;
}

u32 wood_respawn_tick(ElephantState *es) {
    if (es == 0)
        return 0u;
    u32 respawned = 0u;
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++) {
        StaticProp *p = &es->static_props[i];
        if (p->active || p->respawn_timer == 0u)
            continue;
        p->respawn_timer--;
        if (p->respawn_timer == 0u) {
            p->active = 1u;
            respawned++;
        }
    }
    return respawned;
}

f32 wood_stoke(ElephantState *es, GoldfishContext *gc, f32 player_x,
               f32 player_z) {
    if (es == 0 || gc == 0)
        return 0.0f;
    if (gc->carried_count == 0u)
        return 0.0f; /* nothing to throw */
    if (!wood_near_campfire(es, player_x, player_z))
        return 0.0f;

    const BalanceConfig *cfg = &es->balance;
    gc->carried_count--;
    const u16 kind = gc->carried_kinds[gc->carried_count];
    gc->carried_kinds[gc->carried_count] = 0u;

    const f32 add = (kind == WOOD_KIND_LOG) ? cfg->stoke_max : cfg->stoke_min;
    const f32 before = es->campfire_fuel;
    f32 fuel = before + add;
    if (fuel < cfg->fuel_min)
        fuel = cfg->fuel_min;
    else if (fuel > cfg->fuel_max)
        fuel = cfg->fuel_max;
    es->campfire_fuel = fuel;

    /* FR-019: spark emission writes GoldfishContext only, never ElephantState. */
    spark_emit_burst(gc, cfg);

    /* M9: immediate HUD feedback flash on every successful stoke, including
     * a clamped stoke that adds zero or partial fuel. */
    gc->feedback.stoke_flash_ticks = cfg->feedback_flash_ticks;

    /* FR-025: stoke feedback is a core-emitted audio event (ordering pinned:
     * STOKE precedes any audio_update cues emitted later in the same tick). */
    (void)audio_emit_event(gc, (u32)AUDIO_CUE_STOKE, 1.0f);

    return fuel - before;
}

void wood_interact_target(const ElephantState *es, const GoldfishContext *gc,
                          f32 player_x, f32 player_z,
                          WoodInteractTarget *out) {
    if (out == NULL)
        return;
    out->action = (u32)WOOD_ACTION_NONE;
    out->prop_index = WOOD_NO_PROP_INDEX;
    out->x = 0.0f;
    out->z = 0.0f;
    out->prompt = NULL;
    if (es == NULL || gc == NULL)
        return;

    /* STOKE takes precedence over any prop in pickup range. */
    if (gc->carried_count > 0u &&
        wood_near_campfire(es, player_x, player_z)) {
        out->action = (u32)WOOD_ACTION_STOKE;
        out->prop_index = WOOD_NO_PROP_INDEX;
        out->x = 0.0f;
        out->z = 0.0f;
        out->prompt = "A: STOKE";
        return;
    }

    /* Same selection loop/boundary/tie-break as wood_pickup. */
    const f32 range = es->balance.pickup_range;
    const f32 range2 = range * range;
    int best = -1;
    f32 best_d2 = 0.0f;
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++) {
        const StaticProp *p = &es->static_props[i];
        if (!p->active)
            continue;
        const f32 dx = p->x - player_x;
        const f32 dz = p->z - player_z;
        const f32 d2 = dx * dx + dz * dz;
        if (d2 > range2)
            continue;
        if (best < 0 || d2 < best_d2) {
            best = (int)i;
            best_d2 = d2;
        }
    }
    if (best < 0)
        return;

    const StaticProp *p = &es->static_props[best];
    out->prop_index = (u32)best;
    out->x = p->x;
    out->z = p->z;
    if (gc->carried_count < effective_carry_limit(es)) {
        out->action = (u32)WOOD_ACTION_PICKUP;
        out->prompt = "A: PICK UP";
    } else {
        out->action = (u32)WOOD_ACTION_NONE;
        out->prompt = "CARRY FULL";
    }
}

void wood_handle_interact(ElephantState *es, GoldfishContext *gc,
                          f32 player_x, f32 player_z) {
    if (es == 0 || gc == 0)
        return;
    if (gc->carried_count > 0u &&
        wood_near_campfire(es, player_x, player_z)) {
        (void)wood_stoke(es, gc, player_x, player_z);
    } else {
        (void)wood_pickup(es, gc, player_x, player_z);
    }
}
