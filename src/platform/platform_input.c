/* platform_input.c — libogc WPAD polling → plain SimInput (research D7). */
#include "platform_input.h"

#include <gccore.h>
#include <wiiuse/wpad.h>

/* Nunchuk stick raw samples: libogc's joystick_t.pos is vec2b_t (u8 0..255,
 * rest ≈128). Handshake calibration populates js.center with the factory
 * rest value (fallback 128). Normalize into [-1,1] with half-range 128.
 * The deadzone itself is core's job (BalanceConfig.analog_deadzone). */
#define NUNCHUK_AXIS_HALF_RANGE      128.0f
#define NUNCHUK_AXIS_CENTER_FALLBACK 128.0f

static f32 normalize_axis(u8 raw, u8 center) {
    const f32 c = (center != 0u) ? (f32)center : NUNCHUK_AXIS_CENTER_FALLBACK;
    f32 v = ((f32)raw - c) / NUNCHUK_AXIS_HALF_RANGE;
    if (v < -1.0f)
        v = -1.0f;
    else if (v > 1.0f)
        v = 1.0f;
    return v;
}

void platform_input_poll(SimInput *out) {
    WPADData *pad;

    if (out == NULL)
        return;

    WPAD_ScanPads();
    pad = WPAD_Data(0);

    out->buttons_held = WPAD_ButtonsHeld(0);
    out->buttons_down = WPAD_ButtonsDown(0);

    /* M6 accelerometer sample (g units); zero when no controller data. */
    if (pad != NULL) {
        out->accel_x = pad->gforce.x;
        out->accel_y = pad->gforce.y;
        out->accel_z = pad->gforce.z;
    } else {
        out->accel_x = 0.0f;
        out->accel_y = 0.0f;
        out->accel_z = 0.0f;
    }

    /* Missing Nunchuk: keep ticking with zeroed analog input, never crash. */
    out->move_x = 0.0f;
    out->move_z = 0.0f;
    if (pad != NULL && pad->exp.type == WPAD_EXP_NUNCHUK) {
        const joystick_t *js = &pad->exp.nunchuk.js;
        out->move_x = normalize_axis(js->pos.x, js->center.x);
        out->move_z = normalize_axis(js->pos.y, js->center.y);
    }

    if (pad != NULL && pad->ir.valid) {
        out->aim_valid = true;
        out->aim_screen_x = pad->ir.x;
        out->aim_screen_y = pad->ir.y;
    } else {
        /* aim_screen_* stays stale when the IR dot is not tracked. */
        out->aim_valid = false;
    }
}
