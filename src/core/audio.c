/* audio.c — core audio event emission and derived mix (M4, FR-025,
 * research D7). Deterministic, hardware-free, no heap/globals/clock. */
#include "audio.h"

#include <stdbool.h>

#include "elephant_state.h"
#include "goldfish_ctx.h"

static f32 nf_clamp01(f32 v) {
    if (v < 0.0f)
        return 0.0f;
    if (v > 1.0f)
        return 1.0f;
    return v;
}

u32 audio_proximity_tier(f32 fuel, const BalanceConfig *cfg) {
    if (cfg == 0)
        return 0u;
    if (fuel <= cfg->audio_threshold_low)
        return 3u;
    if (fuel <= cfg->audio_threshold_mid)
        return 2u;
    if (fuel <= cfg->audio_threshold_high)
        return 1u;
    return 0u;
}

AudioEvent *audio_emit_event(struct GoldfishContext *gc, u32 cue,
                             f32 intensity) {
    if (gc == 0)
        return 0;

    u32 seq = gc->audio_event_seq + 1u;
    if (seq == 0u)
        seq = 1u; /* wrap guard; practically unreachable */
    gc->audio_event_seq = seq;

    AudioEvent *ev = &gc->audio_events[gc->audio_event_head];
    ev->cue = cue;
    ev->intensity = nf_clamp01(intensity);
    ev->tick = gc->telemetry.tick_index;
    ev->seq = seq;
    gc->audio_event_head =
        (gc->audio_event_head + 1u) % (u32)MAX_AUDIO_EVENTS;
    return ev;
}

u32 audio_events_after(const struct GoldfishContext *gc, u32 after_seq,
                       AudioEvent *out, u32 cap) {
    if (gc == 0 || out == 0 || cap == 0u)
        return 0u;

    /* Collect every matching ring slot (ring slots may be rotated), sort
     * ascending by seq, then copy the lowest `cap` events to the caller. */
    AudioEvent tmp[MAX_AUDIO_EVENTS];
    u32 n = 0u;
    for (u32 i = 0u; i < (u32)MAX_AUDIO_EVENTS; i++) {
        const AudioEvent *ev = &gc->audio_events[i];
        if (ev->seq <= after_seq)
            continue;
        u32 j = n;
        while (j > 0u && tmp[j - 1u].seq > ev->seq) {
            tmp[j] = tmp[j - 1u];
            j--;
        }
        tmp[j] = *ev;
        n++;
    }
    u32 copy = n < cap ? n : cap;
    for (u32 i = 0u; i < copy; i++)
        out[i] = tmp[i];
    return copy;
}

static u64 nf_cue_interval_ticks(u32 tier, const BalanceConfig *cfg) {
    if (tier == 0u)
        return 0u;
    const u32 base = cfg->audio_cue_interval_ticks;
    const u32 min_i = cfg->audio_cue_min_interval_ticks;
    u32 interval;
    if (tier >= 3u) {
        interval = min_i;
    } else if (tier == 2u) {
        interval = base / 2u;
        if (interval < min_i)
            interval = min_i;
    } else {
        interval = base;
    }
    if (interval == 0u)
        interval = 1u;
    return (u64)interval;
}

void audio_update(const struct ElephantState *es,
                  struct GoldfishContext *gc) {
    if (es == 0 || gc == 0)
        return;
    const BalanceConfig *cfg = &es->balance;
    const f32 fuel = es->campfire_fuel;

    f32 fire_t = 0.0f;
    if (cfg->fuel_max > cfg->fuel_min) {
        fire_t = (fuel - cfg->fuel_min) / (cfg->fuel_max - cfg->fuel_min);
        fire_t = nf_clamp01(fire_t);
    }
    gc->audio.fire_intensity = fire_t;
    gc->audio.ambience_intensity = nf_clamp01(cfg->audio_ambience_intensity);

    const u32 prev_tier = gc->audio.proximity_tier;
    const bool enemies_enabled = (cfg->enemy_count != 0u);
    u32 tier = enemies_enabled ? audio_proximity_tier(fuel, cfg) : 0u;
    gc->audio.proximity_tier = tier;
    gc->audio.enemy_pressure = (f32)tier / (f32)AUDIO_PROXIMITY_TIERS;

    const u64 now = gc->telemetry.tick_index;
    if (enemies_enabled) {
        if (tier > prev_tier) {
            (void)audio_emit_event(gc, (u32)AUDIO_CUE_ENEMY_HISS,
                                   1.0f - fire_t);
            gc->audio.last_cue_tick = now;
        }
        if (tier > 0u) {
            const u64 interval = nf_cue_interval_ticks(tier, cfg);
            if (now >= gc->audio.last_cue_tick &&
                now - gc->audio.last_cue_tick >= interval) {
                (void)audio_emit_event(gc, (u32)AUDIO_CUE_ENEMY_HISS,
                                       1.0f - fire_t);
                gc->audio.last_cue_tick = now;
            }
        }
    }
    if (fuel <= cfg->fuel_min && !gc->audio.fire_out_emitted) {
        (void)audio_emit_event(gc, (u32)AUDIO_CUE_FIRE_OUT, 1.0f);
        gc->audio.fire_out_emitted = 1u;
    }
}
