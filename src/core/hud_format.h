/* hud_format.h — pure HUD string formatters (data-model §6,
 * contracts/core-api.md, research D4).
 *
 * HudSnapshot is a transient view: built on the stack by the platform render
 * path from read-only ElephantState, never stored in either EGM struct.
 * No stdio.h, no locale, no allocation — digits are emitted manually.
 */
#ifndef NF_CORE_HUD_FORMAT_H
#define NF_CORE_HUD_FORMAT_H

#include "core_types.h"
#include "elephant_state.h"

#define HUD_TEXT_FUEL 12 /* "100 / 100" + NUL   */
#define HUD_TEXT_TIME 6  /* "99:59" + NUL       */
#define HUD_TEXT_BEST 12 /* "Best: 99:59" + NUL */

typedef struct HudSnapshot {
    char fuel_text[HUD_TEXT_FUEL];
    char timer_text[HUD_TEXT_TIME];
    char best_text[HUD_TEXT_BEST];
} HudSnapshot;

/* "MM:SS" for a non-negative seconds value; floors to whole seconds and
 * clamps to "99:59". Writes at most `cap` bytes including the NUL. */
void hud_format_time(f32 seconds, char *out, u32 cap);

/* "NN / 100" with NN = truncated integer percent of fuel, clamped 0..100.
 * Writes at most `cap` bytes including the NUL. */
void hud_format_fuel(f32 fuel, char *out, u32 cap);

/* Fills all three fields from ElephantState; never writes outside `out`. */
void hud_snapshot_build(const ElephantState *es, HudSnapshot *out);

#endif /* NF_CORE_HUD_FORMAT_H */
