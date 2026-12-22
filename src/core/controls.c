/* controls.c — dash/repel and swing-to-interact implementation (M6, research D6/D7).
 *
 * Deterministic, hardware-free, no heap/globals/clock.
 */
#include "controls.h"

#include <math.h>
#include <stddef.h>

#include "elephant_state.h"
#include "enemy.h"
#include "goldfish_ctx.h"

static f32 clamp_unit(f32 v) {
    if (v < -1.0f)
        return -1.0f;
    if (v > 1.0f)
        return 1.0f;
    return v;
}

static f32 clamp_world(f32 v, f32 half) {
    if (v > half)
        return half;
    if (v < -half)
        return -half;
    return v;
}

static f32 accel_mag(const SimInput *in) {
    const f32 x = in->accel_x;
    const f32 y = in->accel_y;
    const f32 z = in->accel_z;
    return sqrtf(x * x + y * y + z * z);
}

ControlsTickResult controls_tick(ElephantState *es, GoldfishContext *gc,
                                 const SimInput *input) {
    ControlsTickResult result;
    result.dash_triggered = 0u;
    result.swing_triggered = 0u;
    result.pad[0] = 0u;
    result.pad[1] = 0u;

    if (es == NULL || gc == NULL || input == NULL)
        return result;

    const BalanceConfig *cfg = &es->balance;
    ControlsState *ctl = &gc->controls;

    /* 1. Cooldowns saturate at zero at the start of the controls step. */
    if (ctl->dash_cooldown_ticks > 0u)
        ctl->dash_cooldown_ticks--;
    if (ctl->swing_cooldown_ticks > 0u)
        ctl->swing_cooldown_ticks--;

    /* 2. Dash/repel on B/Z press edge when ready (never queued). */
    if ((input->buttons_down & SIM_BUTTON_DASH) != 0u &&
        ctl->dash_cooldown_ticks == 0u) {
        const f32 mx = clamp_unit(input->move_x);
        const f32 mz = clamp_unit(input->move_z);
        const f32 move_mag = hypotf(mx, mz);
        f32 dx;
        f32 dz;

        if (move_mag > cfg->analog_deadzone) {
            dx = mx / move_mag;
            dz = mz / move_mag;
        } else {
            dx = sinf(gc->player.yaw);
            dz = cosf(gc->player.yaw);
        }

        const f32 half = cfg->world_half_size;
        const f32 px = clamp_world(gc->player.pos_x + dx * cfg->dash_distance,
                                   half);
        const f32 pz = clamp_world(gc->player.pos_z + dz * cfg->dash_distance,
                                   half);
        gc->player.pos_x = px;
        gc->player.pos_z = pz;

        /* 3. Radial repel for alive enemies within the inclusive radius. */
        for (u32 i = 0u; i < (u32)MAX_ENEMIES && i < es->enemy_count; i++) {
            Enemy *e = &es->enemies[i];
            if (!e->alive)
                continue;
            const f32 ex = e->x - px;
            const f32 ez = e->z - pz;
            const f32 d = hypotf(ex, ez);
            if (d > cfg->dash_repel_radius)
                continue;
            f32 ux;
            f32 uz;
            if (d > 0.0f) {
                ux = ex / d;
                uz = ez / d;
            } else {
                ux = dx;
                uz = dz;
            }
            e->x = clamp_world(e->x + ux * cfg->dash_repel_push, half);
            e->z = clamp_world(e->z + uz * cfg->dash_repel_push, half);
        }

        ctl->dash_cooldown_ticks = cfg->dash_cooldown_ticks;
        result.dash_triggered = 1u;
    }

    /* 4. Swing rising edge from the newest two history samples. */
    if (ctl->swing_cooldown_ticks == 0u) {
        const u32 head = gc->input_head;
        const u32 newest_i = (head + (u32)INPUT_HISTORY - 1u) %
                             (u32)INPUT_HISTORY;
        const u32 prev_i = (head + (u32)INPUT_HISTORY - 2u) %
                           (u32)INPUT_HISTORY;
        const f32 cur_mag = accel_mag(&gc->input_history[newest_i]);
        const f32 prev_mag = accel_mag(&gc->input_history[prev_i]);
        if (cur_mag >= cfg->swing_accel_threshold_g &&
            prev_mag < cfg->swing_accel_threshold_g) {
            ctl->swing_cooldown_ticks = cfg->swing_debounce_ticks;
            result.swing_triggered = 1u;
        }
    }

    return result;
}
