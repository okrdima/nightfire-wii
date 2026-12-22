/* platform_capture.c - M7 scripted input timeline (contract §7, research D15).
 *
 * Diagnostic-only (-DNF_CAPTURE): platform_capture_input() is a pure function
 * of the tick number, so repeated runs of the same build produce identical
 * frames. The shipping build compiles this to an empty translation unit.
 *
 * Timeline (60 Hz):
 *   ticks 0-29    mode select, no input (menu orbit)
 *   tick 30       A confirms Survival (buttons_down edge; flow reads edges)
 *   ticks 31-599  deterministic movement (smooth circle + forward aim)
 *   tick 600      pause pressed -> PAUSED
 *   ticks 601-659 paused, no navigation
 *   tick 660      pause toggles back -> PLAYING
 *   ticks 661-3599 movement pattern, no stoking
 *   ticks 3600+   fuel exhausted -> game over; no input, stable overlay
 */
#include "platform_capture.h"

#ifdef NF_CAPTURE

#include <math.h>

/* One full circle every 400 ticks (~6.67 s): the walk traces a circle of
 * radius player_speed / (phase_step * 60), staying near the campfire. */
#define CAPTURE_PHASE_STEP 0.015707963f /* 2*pi / 400 */

void platform_capture_input(u64 tick, SimInput *out)
{
    /* Always start from a clean sample: the shipping loop keeps one reused
     * SimInput, and the capture script must be a pure function of tick. */
    out->move_x = 0.0f;
    out->move_z = 0.0f;
    out->aim_valid = false;
    out->aim_screen_x = 0.0f;
    out->aim_screen_y = 0.0f;
    out->buttons_held = 0u;
    out->buttons_down = 0u;
    out->accel_x = 0.0f;
    out->accel_y = 0.0f;
    out->accel_z = 0.0f;

    if (tick == 30u) {
        /* Confirm Survival on the mode-select screen (edge-only input). */
        out->buttons_down = SIM_BUTTON_INTERACT;
        return;
    }

    if (tick == 600u || tick == 660u) {
        /* Pause at 600, toggle back at 660 (edge-only input). */
        out->buttons_down = SIM_BUTTON_PAUSE;
        return;
    }

    const bool moving = (tick >= 31u && tick <= 599u) ||
                        (tick >= 661u && tick <= 3599u);
    if (!moving)
        return; /* menu orbit (0-29), paused (601-659), game over (3600+) */

    /* Smooth circular walk; aim tracks the travel direction so the player
     * faces forward and the flashlight cone points where they walk. */
    const f32 phase = (f32)tick * CAPTURE_PHASE_STEP;
    const f32 sx = sinf(phase);
    const f32 sy = cosf(phase);

    out->move_x = sx;
    out->move_z = sy;
    out->aim_valid = true;
    /* Screen-space aim: +x right, -z "up" on screen (sim.c §3b mapping). */
    out->aim_screen_x = AIM_SCREEN_CENTER_X + sx * 0.5f * AIM_SCREEN_HALF_W;
    out->aim_screen_y = AIM_SCREEN_CENTER_Y - sy * 0.5f * AIM_SCREEN_HALF_H;
}

#else /* !NF_CAPTURE */

/* Intentionally empty translation unit in the shipping build (contract §7);
 * the header include above keeps the TU non-empty and warning-free. */

#endif /* NF_CAPTURE */