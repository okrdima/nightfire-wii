/* theft.c — deterministic enemy stick theft and feedback timers (M9).
 *
 * Normative rule table: specs/009-mood-ui-gameplay-polish/contracts/
 * core-api.md §4.3. Pure C11, no heap/globals/wall clock/CoreRng.
 */
#include "theft.h"

#include <stddef.h>

#include "audio.h"

static void decrement_timer(u32 *timer) {
    if (*timer > 0u)
        (*timer)--;
}

void theft_timers_tick(GoldfishContext *gc) {
    if (gc == NULL)
        return;
    decrement_timer(&gc->feedback.theft_cooldown_ticks);
    decrement_timer(&gc->feedback.theft_flash_ticks);
    decrement_timer(&gc->feedback.pickup_flash_ticks);
    decrement_timer(&gc->feedback.stoke_flash_ticks);
}

void theft_step(ElephantState *es, GoldfishContext *gc,
                const EnemyTickResult *er) {
    if (es == NULL || gc == NULL || er == NULL)
        return;
    if (gc->session_over != 0u)
        return; /* contact-latch tick never steals */
    if (er->player_catch == 0u)
        return;
    if (gc->feedback.theft_cooldown_ticks > 0u)
        return; /* protection window active */
    if (gc->carried_count == 0u)
        return; /* nothing to steal: no feedback, cooldown or counter change */

    /* LIFO pop of exactly one carried stick. */
    gc->carried_count--;
    gc->carried_kinds[gc->carried_count] = 0u;
    gc->feedback.theft_cooldown_ticks = es->balance.theft_protection_ticks;
    gc->feedback.theft_flash_ticks = es->balance.feedback_flash_ticks;
    gc->feedback.total_stolen++;
    gc->feedback.last_theft_enemy = er->catch_slot;
    (void)audio_emit_event(gc, (u32)AUDIO_CUE_THEFT, 1.0f);
}
