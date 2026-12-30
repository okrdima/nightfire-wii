/* GoldfishContext — per-tick transient context implementation (FR-005).
 * Nothing here is ever written to storage; init erases every prior-session
 * value so no residue is observable.
 */
#include "goldfish_ctx.h"

#include <string.h>

void goldfish_ctx_init(GoldfishContext *gc) {
    /* Also clears the derived campfire_light (M2): it is recomputed by the
     * first sim_tick(), so a zeroed slot is never observable as "lit". */
    memset(gc, 0, sizeof *gc);
    /* M9: every byte is zero except the documented last_theft_enemy
     * sentinel (0xFFFFFFFFu), including FeedbackState and tail padding. */
    gc->feedback.last_theft_enemy = 0xFFFFFFFFu;
}

void goldfish_record_frame(GoldfishContext *gc, u16 ticks_run, bool overrun) {
    gc->telemetry.catchup_ticks = ticks_run;
    if (overrun) {
        gc->telemetry.overrun_count++;
        /* One input sample per frame: clamping drops the surplus ticks' worth. */
        gc->telemetry.input_dropped_count++;
    }
}
