/* platform_capture.c - M7/M9 scripted input timeline (contract §7/§8).
 *
 * Diagnostic-only (-DNF_CAPTURE): platform_capture_input() is a pure function
 * of the tick number, so repeated runs of the same build produce identical
 * frames. The shipping build compiles this to an empty translation unit.
 *
 * Standard timeline (60 Hz):
 *   ticks 0-29    mode select, no input (menu orbit)
 *   tick 30       A confirms Survival (buttons_down edge; flow reads edges)
 *   ticks 31-599  deterministic movement (smooth circle + forward aim)
 *   tick 600      pause pressed -> PAUSED
 *   ticks 601-659 paused, no navigation
 *   tick 660      pause toggles back -> PLAYING
 *   ticks 661-3599 movement pattern, no stoking
 *   ticks 3600+   fuel exhausted -> game over; no input, stable overlay
 *
 * Under -DNF_CAPTURE_M9 (also -DNF_CAPTURE) the diagnostic build selects the
 * extended M9 evidence timeline below; shipping never defines either macro.
 */
#include "platform_capture.h"

#ifdef NF_CAPTURE

#include <math.h>

/* Clear one sample so the script is a pure function of tick. */
static void capture_clear(SimInput *out)
{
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
}

#ifndef NF_CAPTURE_M9
/* One full circle every 400 ticks (~6.67 s): the walk traces a circle of
 * radius player_speed / (phase_step * 60), staying near the campfire. */
#define CAPTURE_PHASE_STEP 0.015707963f /* 2*pi / 400 */

static void capture_standard_input(u64 tick, SimInput *out)
{
    /* Always start from a clean sample: the shipping loop keeps one reused
     * SimInput, and the capture script must be a pure function of tick. */
    capture_clear(out);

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
#endif /* !NF_CAPTURE_M9 */

#ifdef NF_CAPTURE_M9
/* M9 extended diagnostic timeline (T024/T039): Stage 2 UI/mode/bundle coverage
 * through real input/flow only. Pure tick -> input; no EGM access. Tick
 * constants are verified in Dolphin and recorded in evidence.md. */
#define M9_DOWN_CHILL             10u  /* Survival -> Chill */
#define M9_DOWN_HARDCORE          20u  /* Chill -> Hardcore */
#define M9_UP_CHILL               30u  /* Hardcore -> Chill */
#define M9_CONFIRM_CHILL          40u  /* start Chill */

/* Chill gameplay: deterministic bundle 0/1/2/3 (carry limit 3) via real
 * movement/pickup/stoke. Stable windows double as chase/close-up frames. */
#define M9_CHILL_WALK_PROP_START  41u
#define M9_CHILL_WALK_PROP_END    62u  /* 22 ticks toward prop 27 (4.9158,2.0467) */
#define M9_CHILL_PICKUP_1         90u  /* carried 0 -> 1 (log) */
#define M9_CHILL_WALK_CLUSTER_START 141u
#define M9_CHILL_WALK_CLUSTER_END 195u /* 55 ticks toward prop 1/10 cluster */
#define M9_CHILL_PICKUP_2         210u /* carried 1 -> 2 (branch) */
#define M9_CHILL_PICKUP_3         260u /* carried 2 -> 3 (branch, carry limit) */
#define M9_CHILL_WALK_FIRE_START  311u
#define M9_CHILL_WALK_FIRE_END    346u /* 36 ticks back inside stoke range */
#define M9_CHILL_STOKE            420u /* carried 3 -> 2, fuel restored */
#define M9_CHILL_PAUSE            450u /* PAUSED (Chill) */
#define M9_CHILL_PAUSE_DOWN_RESTART 510u
#define M9_CHILL_PAUSE_CONFIRM_RESTART 520u /* restart Chill: carried resets to 0 */

/* Chill game over -> Change Mode -> Hardcore. */
#define M9_CHILL_OVER_DOWN        4900u
#define M9_CHILL_OVER_CONFIRM     4920u
#define M9_CHILL_TO_HARDCORE_DOWN 4940u
#define M9_CHILL_TO_HARDCORE_CONFIRM 4960u

/* Hardcore pause/resume, then game over -> Change Mode -> Survival. */
#define M9_HARDCORE_PAUSE         5050u
#define M9_HARDCORE_RESUME        5110u
#define M9_HARDCORE_OVER_DOWN     7200u
#define M9_HARDCORE_OVER_CONFIRM  7220u
#define M9_HARDCORE_TO_SURVIVAL_DOWN 7240u /* Hardcore -> Survival (wrap) */
#define M9_HARDCORE_TO_SURVIVAL_CONFIRM 7260u

/* Survival pause/resume, then drains to game over (tick 10082 verified in
 * host sim + Dolphin); Down/confirm return to mode select for the tail. */
#define M9_SURVIVAL_PAUSE         7350u
#define M9_SURVIVAL_RESUME        7410u
#define M9_SURVIVAL_OVER_DOWN     10150u
#define M9_SURVIVAL_OVER_CONFIRM  10170u

/* ---- Stage 3 tail (T039): real gameplay only, no EGM fabrication. ----
 * The mode-select tail after 10170 sits on Hardcore; Down wraps to Survival.
 * Survival session: pick up 3 sticks, pause at the respawned prop to show
 * CARRY FULL, then walk into an enemy to trigger catch theft (3->2 and, after
 * the 120-tick cooldown, 2->1). Exact capture/collision ticks are verified in
 * host sim + Dolphin and recorded in evidence.md. */
#define M9_S3_MENU_SURVIVAL_DOWN  10200u
#define M9_S3_CONFIRM_SURVIVAL    10220u
#define M9_S3_WALK_PROP1_START    10221u
#define M9_S3_WALK_PROP1_END      10242u
#define M9_S3_PICKUP_1            10260u
#define M9_S3_WALK_CLUSTER_START  10270u
#define M9_S3_WALK_CLUSTER_END    10324u
#define M9_S3_PICKUP_2            10330u
#define M9_S3_PICKUP_3            10360u
#define M9_S3_WALK_ENEMY_START    10560u
#define M9_S3_WALK_ENEMY_END      10755u
#define M9_S3_SURV_PAUSE          10800u
#define M9_S3_SURV_RESUME         10880u

/* Survival game over -> Change Mode -> Chill session for near/far fire at
 * normal and low fuel, Chill pause/game-over after balance retune. */
#define M9_S3_SURV_OVER_DOWN      13680u
#define M9_S3_SURV_OVER_CONFIRM   13700u
#define M9_S3_MENU_CHILL_DOWN     13720u
#define M9_S3_CONFIRM_CHILL       13740u
#define M9_S3_CHILL_NEAR_START    13745u
#define M9_S3_CHILL_NEAR_END      13764u
#define M9_S3_CHILL_FAR_START     13820u
#define M9_S3_CHILL_FAR_END       13929u
#define M9_S3_CHILL_RETURN_START  18170u
#define M9_S3_CHILL_RETURN_END    18279u

/* Close-up camera windows live in platform_capture.h (shared with
 * platform_render.c) during the same stable bundle 0/1/2/3 windows. */

static void m9_aim_down_screen(SimInput *out)
{
    /* Face -Z (away from the chase camera): bundle visible from behind. */
    out->aim_valid = true;
    out->aim_screen_x = AIM_SCREEN_CENTER_X;
    out->aim_screen_y = AIM_SCREEN_CENTER_Y + 0.5f * AIM_SCREEN_HALF_H;
}

static void m9_move(SimInput *out, f32 x, f32 z)
{
    out->move_x = x;
    out->move_z = z;
    m9_aim_down_screen(out);
}

static void m9_aim_dir(SimInput *out, f32 dx, f32 dz)
{
    const f32 len = sqrtf(dx * dx + dz * dz);
    if (len <= 1e-6f)
        return;
    const f32 nx = dx / len;
    const f32 nz = dz / len;
    out->aim_valid = true;
    out->aim_screen_x = AIM_SCREEN_CENTER_X + nx * 0.5f * AIM_SCREEN_HALF_W;
    out->aim_screen_y = AIM_SCREEN_CENTER_Y - nz * 0.5f * AIM_SCREEN_HALF_H;
}

static void m9_move_facing(SimInput *out, f32 mx, f32 mz, f32 fx, f32 fz)
{
    out->move_x = mx;
    out->move_z = mz;
    m9_aim_dir(out, fx, fz);
}

static void capture_m9_input(u64 tick, SimInput *out)
{
    capture_clear(out);

    /* Mode select: Survival (default), Down -> Chill, Down -> Hardcore,
     * Up -> Chill, A confirms Chill. */
    if (tick == M9_DOWN_CHILL || tick == M9_DOWN_HARDCORE ||
        tick == M9_CHILL_OVER_DOWN || tick == M9_CHILL_TO_HARDCORE_DOWN ||
        tick == M9_HARDCORE_OVER_DOWN ||
        tick == M9_HARDCORE_TO_SURVIVAL_DOWN ||
        tick == M9_SURVIVAL_OVER_DOWN ||
        tick == M9_S3_MENU_SURVIVAL_DOWN ||
        tick == M9_S3_SURV_OVER_DOWN || tick == M9_S3_MENU_CHILL_DOWN ||
        tick == M9_CHILL_PAUSE_DOWN_RESTART) {
        out->buttons_down = SIM_BUTTON_DOWN;
        return;
    }
    if (tick == M9_UP_CHILL) {
        out->buttons_down = SIM_BUTTON_UP;
        return;
    }
    if (tick == M9_CONFIRM_CHILL || tick == M9_CHILL_OVER_CONFIRM ||
        tick == M9_CHILL_TO_HARDCORE_CONFIRM ||
        tick == M9_HARDCORE_OVER_CONFIRM ||
        tick == M9_HARDCORE_TO_SURVIVAL_CONFIRM ||
        tick == M9_SURVIVAL_OVER_CONFIRM ||
        tick == M9_S3_CONFIRM_SURVIVAL ||
        tick == M9_S3_SURV_OVER_CONFIRM || tick == M9_S3_CONFIRM_CHILL ||
        tick == M9_S3_PICKUP_1 || tick == M9_S3_PICKUP_2 ||
        tick == M9_S3_PICKUP_3 ||
        tick == M9_CHILL_PICKUP_1 || tick == M9_CHILL_PICKUP_2 ||
        tick == M9_CHILL_PICKUP_3 || tick == M9_CHILL_STOKE ||
        tick == M9_CHILL_PAUSE_CONFIRM_RESTART) {
        out->buttons_down = SIM_BUTTON_INTERACT;
        m9_aim_down_screen(out);
        return;
    }
    if (tick == M9_CHILL_PAUSE || tick == M9_HARDCORE_PAUSE ||
        tick == M9_SURVIVAL_PAUSE || tick == M9_HARDCORE_RESUME ||
        tick == M9_SURVIVAL_RESUME ||
        tick == M9_S3_SURV_PAUSE || tick == M9_S3_SURV_RESUME) {
        out->buttons_down = SIM_BUTTON_PAUSE;
        m9_aim_down_screen(out);
        return;
    }

    if (tick >= M9_CHILL_WALK_PROP_START && tick <= M9_CHILL_WALK_PROP_END) {
        m9_move(out, 0.923180f, 0.384367f);
        return;
    }
    if (tick >= M9_CHILL_WALK_CLUSTER_START &&
        tick <= M9_CHILL_WALK_CLUSTER_END) {
        m9_move(out, -0.786686f, 0.617354f);
        return;
    }
    if (tick >= M9_CHILL_WALK_FIRE_START &&
        tick <= M9_CHILL_WALK_FIRE_END) {
        m9_move(out, 0.4309f, -0.9024f);
        return;
    }
    if (tick >= M9_S3_WALK_PROP1_START && tick <= M9_S3_WALK_PROP1_END) {
        m9_move(out, 0.923180f, 0.384367f);
        return;
    }
    if (tick >= M9_S3_WALK_ENEMY_START && tick <= M9_S3_WALK_ENEMY_END) {
        m9_move(out, 0.8691f, 0.4952f);
        return;
    }
    if (tick >= M9_S3_CHILL_NEAR_START && tick <= M9_S3_CHILL_NEAR_END) {
        m9_move_facing(out, 0.832050f, 0.554700f, -0.832050f, -0.554700f);
        return;
    }
    if (tick > M9_S3_CHILL_NEAR_END && tick < M9_S3_CHILL_FAR_START) {
        m9_aim_dir(out, -0.832050f, -0.554700f);
        return;
    }
    if (tick >= M9_S3_CHILL_FAR_START && tick <= M9_S3_CHILL_FAR_END) {
        m9_move_facing(out, 1.0f, 0.0f, 1.0f, 0.0f);
        return;
    }
    if (tick > M9_S3_CHILL_FAR_END && tick < M9_S3_CHILL_RETURN_START) {
        m9_aim_dir(out, 1.0f, 0.0f);
        return;
    }
    if (tick >= M9_S3_CHILL_RETURN_START &&
        tick <= M9_S3_CHILL_RETURN_END) {
        m9_move_facing(out, -0.9962f, -0.0872f, -0.9962f, -0.0872f);
        return;
    }
    if (tick > M9_S3_CHILL_RETURN_END) {
        m9_aim_dir(out, -0.9962f, -0.0872f);
        return;
    }
    if (tick >= M9_S3_WALK_CLUSTER_START &&
        tick <= M9_S3_WALK_CLUSTER_END) {
        m9_move(out, -0.786686f, 0.617354f);
        return;
    }
    if (tick >= M9_CONFIRM_CHILL) {
        /* Standing still in gameplay keeps the hero facing away from chase. */
        m9_aim_down_screen(out);
    }
}
#endif /* NF_CAPTURE_M9 */

void platform_capture_input(u64 tick, SimInput *out)
{
#ifdef NF_CAPTURE_M9
    capture_m9_input(tick, out);
#else
    capture_standard_input(tick, out);
#endif
}

#else /* !NF_CAPTURE */

/* Intentionally empty translation unit in the shipping build (contract §7);
 * the header include above keeps the TU non-empty and warning-free. */

#endif /* NF_CAPTURE */
