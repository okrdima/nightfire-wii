/* hud_format.c — pure HUD string formatters (FR-012, research D4).
 *
 * Digits are emitted manually into fixed-size stack buffers, then
 * bounds-copied into the caller's buffer with a guaranteed NUL. No stdio,
 * no globals, no allocation, no locale.
 */
#include "hud_format.h"

#include <string.h> /* NULL */

#include "goldfish_ctx.h"

#define HUD_TMP_CAP 16u

/* Clamp that also maps NaN to the low endpoint (defensive; inputs are f32). */
static f32 clamp_fuel(f32 v, f32 lo, f32 hi) {
    if (!(v >= lo))
        return lo;
    if (v > hi)
        return hi;
    return v;
}

/* Emit `value` in decimal (most-significant first) into dst; zero-pad to at
 * least `min_digits`. Returns the number of characters written (<= 10). */
static u32 put_uint(char *dst, u32 value, u32 min_digits) {
    char rev[10];
    u32 nd = 0u;

    if (value == 0u) {
        rev[nd++] = '0';
    } else {
        while (value > 0u && nd < sizeof rev) {
            rev[nd++] = (char)('0' + (int)(value % 10u));
            value /= 10u;
        }
    }
    while (nd < min_digits && nd < sizeof rev)
        rev[nd++] = '0';

    for (u32 i = 0u; i < nd; i++)
        dst[i] = rev[nd - 1u - i];
    return nd;
}

/* Bounds-copy `len` chars from src into out, always NUL-terminating and never
 * writing at or past `cap`. With cap == 0 nothing is written at all. */
static void copy_out(char *out, u32 cap, const char *src, u32 len) {
    if (out == NULL || cap == 0u)
        return;
    u32 n = 0u;
    while (n + 1u < cap && n < len) {
        out[n] = src[n];
        n++;
    }
    out[n] = '\0';
}

/* Total whole seconds clamped to the 99:59 ceiling (research D4). */
static u32 time_seconds(f32 seconds) {
    return (u32)clamp_fuel(seconds, 0.0f, 5999.0f);
}

void hud_format_fuel(f32 fuel, char *out, u32 cap) {
    static const char suffix[] = " / 100";
    char tmp[HUD_TMP_CAP];
    u32 len = 0u;

    /* Truncation, not rounding (research D4): 87.504 -> "87 / 100". */
    const u32 whole = (u32)clamp_fuel(fuel, 0.0f, 100.0f);
    len = put_uint(tmp, whole, 0u);
    for (u32 i = 0u; suffix[i] != '\0'; i++)
        tmp[len++] = suffix[i];
    copy_out(out, cap, tmp, len);
}

void hud_format_time(f32 seconds, char *out, u32 cap) {
    char tmp[HUD_TMP_CAP];
    const u32 total = time_seconds(seconds);
    const u32 mm = total / 60u;
    const u32 ss = total % 60u;
    u32 len = put_uint(tmp, mm, 2u);
    tmp[len++] = ':';
    len += put_uint(tmp + len, ss, 2u);
    copy_out(out, cap, tmp, len);
}

void hud_format_carried(u32 carried, u32 limit, char *out, u32 cap) {
    char tmp[HUD_TMP_CAP];
    u32 len = put_uint(tmp, carried, 0u);
    tmp[len++] = '/';
    len += put_uint(tmp + len, limit, 0u);
    copy_out(out, cap, tmp, len);
}

void hud_format_record(f32 seconds, char *out, u32 cap) {
    if (seconds <= 0.0f) {
        static const char placeholder[] = "--:--";
        copy_out(out, cap, placeholder, (u32)(sizeof placeholder - 1u));
        return;
    }
    hud_format_time(seconds, out, cap);
}

void hud_format_best(f32 best_time_sec, char *out, u32 cap) {
    static const char prefix[] = "Best: ";
    char tmp[HUD_TMP_CAP];
    char time_buf[HUD_TEXT_TIME];
    u32 len = 0u;

    for (u32 i = 0u; prefix[i] != '\0'; i++)
        tmp[len++] = prefix[i];
    hud_format_record(best_time_sec, time_buf, HUD_TEXT_TIME);
    for (u32 i = 0u; time_buf[i] != '\0'; i++)
        tmp[len++] = time_buf[i];
    copy_out(out, cap, tmp, len);
}

void hud_snapshot_build(const ElephantState *es, HudSnapshot *out) {
    if (es == NULL || out == NULL)
        return;

    hud_format_fuel(es->campfire_fuel, out->fuel_text, HUD_TEXT_FUEL);
    hud_format_time(es->session_time_sec, out->timer_text, HUD_TEXT_TIME);
    hud_format_carried(0u, es->balance.carry_limit, out->carried_text,
                       HUD_TEXT_CARRIED);
    hud_format_best(elephant_best_time(es), out->best_text, HUD_TEXT_BEST);
}

void hud_snapshot_build_gc(const ElephantState *es, const GoldfishContext *gc,
                           HudSnapshot *out) {
    if (es == NULL || out == NULL)
        return;
    hud_snapshot_build(es, out);
    const u32 carried = (gc != NULL) ? gc->carried_count : 0u;
    hud_format_carried(carried, es->balance.carry_limit, out->carried_text,
                       HUD_TEXT_CARRIED);
}
