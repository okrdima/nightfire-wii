/* GoldfishContext — per-tick transient context implementation (FR-005).
 * Nothing here is ever written to storage; init erases every prior-session
 * value so no residue is observable.
 */
#include "goldfish_ctx.h"

#include <string.h>

void goldfish_ctx_init(GoldfishContext *gc) {
    memset(gc, 0, sizeof *gc);
}

void goldfish_record_frame(GoldfishContext *gc, u16 ticks_run, bool overrun) {
    gc->telemetry.catchup_ticks = ticks_run;
    if (overrun) {
        gc->telemetry.overrun_count++;
        /* One input sample per frame: clamping drops the surplus ticks' worth. */
        gc->telemetry.input_dropped_count++;
    }
}
