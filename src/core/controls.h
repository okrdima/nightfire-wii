/* controls.h — dash/repel and swing-to-interact controls (M6, FR-045..FR-047).
 *
 * Pure C11 over explicit EGM state: no heap, no globals, no wall clock, no
 * hardware headers. Cooldown state is transient Goldfish state.
 */
#ifndef NF_CORE_CONTROLS_H
#define NF_CORE_CONTROLS_H

#include "balance_config.h"
#include "core_types.h"
#include "sim.h" /* opaque ElephantState/GoldfishContext typedefs */

typedef struct ControlsState {
    u32 dash_cooldown_ticks;
    u32 swing_cooldown_ticks;
} ControlsState;

typedef struct ControlsTickResult {
    u8 dash_triggered;
    u8 swing_triggered;
    u8 pad[2];
} ControlsTickResult;

/* Called only while screen == PLAYING, after player movement/aim and after
 * the current SimInput has been pushed to input_history. Decrements both
 * cooldowns (saturating at 0), applies dash/repel on B/Z when ready, and
 * detects a swing rising edge from the newest two input_history samples.
 * All tunables come from es->balance. Deterministic, no allocation. */
ControlsTickResult controls_tick(ElephantState *es, GoldfishContext *gc,
                                 const SimInput *input);

#endif /* NF_CORE_CONTROLS_H */
