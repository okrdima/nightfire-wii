/* theft.h — deterministic enemy stick theft and feedback timers (M9, FR-088).
 *
 * Pure core functions over explicit EGM state: no heap, no globals, no wall
 * clock, no CoreRng. Reads es->balance, gc->feedback, gc->carried_count/kinds
 * and gc->session_over; writes only carried_count/kinds, feedback, and the
 * audio event ring via audio_emit_event.
 */
#ifndef NF_CORE_THEFT_H
#define NF_CORE_THEFT_H

#include "enemy.h"
#include "elephant_state.h"
#include "goldfish_ctx.h"

/* Decrement non-zero FeedbackState timers by 1. Called once per playing tick
 * at the start of the enemy step. Safe on NULL. */
void theft_timers_tick(GoldfishContext *gc);

/* Evaluate catch theft after enemy_update + contact latch (contracts/
 * core-api.md §4.3 rule table). Safe on NULL; no-op while session_over != 0. */
void theft_step(ElephantState *es, GoldfishContext *gc,
                const EnemyTickResult *er);

#endif /* NF_CORE_THEFT_H */
