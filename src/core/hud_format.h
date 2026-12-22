/* hud_format.h — pure HUD string formatters (data-model §6,
 * contracts/core-api.md, research D4).
 *
 * HudSnapshot is a transient view: built on the stack by the platform render
 * path from read-only ElephantState, never stored in either EGM struct.
 * No stdio, no locale, no allocation — digits are emitted manually.
 */
#ifndef NF_CORE_HUD_FORMAT_H
#define NF_CORE_HUD_FORMAT_H

#include "core_types.h"
#include "elephant_state.h"

typedef struct GoldfishContext GoldfishContext; /* M3 carried count (read-only) */

#define HUD_TEXT_FUEL 12    /* "100 / 100" + NUL   */
#define HUD_TEXT_TIME 6     /* "99:59" + NUL       */
#define HUD_TEXT_BEST 12    /* "Best: 99:59" + NUL */
#define HUD_TEXT_CARRIED 12 /* "3/3" + NUL         */

typedef struct HudSnapshot {
    char fuel_text[HUD_TEXT_FUEL];
    char timer_text[HUD_TEXT_TIME];
    char best_text[HUD_TEXT_BEST];
    char carried_text[HUD_TEXT_CARRIED]; /* M3: "carried/limit" */
} HudSnapshot;

/* "MM:SS" for a non-negative seconds value; floors to whole seconds and
 * clamps to "99:59". Writes at most `cap` bytes including the NUL. */
void hud_format_time(f32 seconds, char *out, u32 cap);

/* "NN / 100" with NN = truncated integer percent of fuel, clamped 0..100.
 * Writes at most `cap` bytes including the NUL. */
void hud_format_fuel(f32 fuel, char *out, u32 cap);

/* "C/L" carried/limit (PRD §5 bottom-left carried logs). Writes at most
 * `cap` bytes including the NUL. */
void hud_format_carried(u32 carried, u32 limit, char *out, u32 cap);

/* "MM:SS" for seconds > 0, "--:--" for <= 0; bounded NUL-terminated. */
void hud_format_record(f32 seconds, char *out, u32 cap);

/* "Best: MM:SS" / "Best: --:--"; bounded NUL-terminated. */
void hud_format_best(f32 best_time_sec, char *out, u32 cap);

/* Fills fuel/timer/best from ElephantState (carried_text = "0/<limit>").
 * Never writes outside `out`. */
void hud_snapshot_build(const ElephantState *es, HudSnapshot *out);

/* M3 full snapshot: fuel/timer/best from ElephantState plus carried_text
 * from GoldfishContext (read-only). Never writes outside `out`. */
void hud_snapshot_build_gc(const ElephantState *es, const GoldfishContext *gc,
                           HudSnapshot *out);

#endif /* NF_CORE_HUD_FORMAT_H */
