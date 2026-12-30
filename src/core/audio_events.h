/* audio_events.h — core→platform audio event and derived bed state (M4,
 * FR-025, research D7).
 *
 * Plain data only: AudioEvent records cross the core→platform boundary; the
 * platform layer (aesndlib) consumes them read-only. AudioState is derived
 * Goldfish state recomputed every tick and never persisted.
 */
#ifndef NF_CORE_AUDIO_EVENTS_H
#define NF_CORE_AUDIO_EVENTS_H

#include "core_types.h"

#define MAX_AUDIO_EVENTS 16
#define AUDIO_PROXIMITY_TIERS 3

typedef enum AudioCue {
    AUDIO_CUE_ENEMY_HISS = 0,
    AUDIO_CUE_PICKUP,
    AUDIO_CUE_STOKE,
    AUDIO_CUE_FIRE_OUT,
    AUDIO_CUE_THEFT, /* 4 (M9 appended) */
    AUDIO_CUE_COUNT  /* 5 */
} AudioCue;

typedef struct AudioEvent {
    u32 cue;        /* AudioCue enum value          */
    f32 intensity;  /* clamped [0,1]                */
    u64 tick;       /* trigger tick (tick_index)    */
    u32 seq;        /* monotonic per-session, >= 1  */
} AudioEvent;

typedef struct AudioState {
    f32 fire_intensity;      /* fuel fraction [0,1]                 */
    f32 ambience_intensity;  /* cfg->audio_ambience_intensity      */
    f32 enemy_pressure;      /* proximity_tier / AUDIO_PROXIMITY_TIERS */
    u32 proximity_tier;      /* latched 0..3                        */
    u64 last_cue_tick;       /* tick of last proximity hiss         */
    u8  fire_out_emitted;    /* one-shot latch for FIRE_OUT         */
    u8  pad[3];              /* explicit padding; zero from init    */
} AudioState;

#endif /* NF_CORE_AUDIO_EVENTS_H */
