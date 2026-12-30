/* platform_audio.c — aesndlib adapter for M4 core audio events (FR-025,
 * research D8, contracts/platform-interface.md).
 *
 * Only this file includes aesndlib.h and calls AESND_*. The cue waveforms are
 * precomputed read-only constants (platform_audio_pcm.h, baked offline by
 * tools/wav2c.c from the trimmed CC0 recordings in assets/audio/ via
 * `make pcm`): mono 16-bit 32 kHz, no assets, no heap, no runtime synthesis.
 * Core state is read-only: loop volumes come from gc->audio and events from
 * audio_events_after().
 *
 * Why precomputed instead of synthesized at init: writing the ~50 KB of PCM
 * into .bss during audio init deterministically broke GX 3D rendering in
 * Dolphin (flat screen + HUD only). Bisection showed the runtime stores into
 * the PCM region were causal — playback, libm, memory layout and timing were
 * exonerated (evidence in PROGRESS.md, "M4 rendering regression"). The
 * read-only .rodata arrays eliminate those stores entirely; the root cause
 * remains open as a follow-up.
 */
#include "platform_audio.h"

/* libogc's aesndlib.h inline wrappers cast function pointers between
 * compatible callback types, which trips -Wextra on the system header. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-function-type"
#include <aesndlib.h>
#include <gccore.h>
#pragma GCC diagnostic pop

#include "audio.h"
#include "platform_audio_pcm.h"

#define NF_AUDIO_SAMPLE_RATE 32000.0f
#define NF_AUDIO_VOLUME_MAX  255u

static AESNDPB *g_fire_voice = NULL;
static AESNDPB *g_amb_voice = NULL;
static AESNDPB *g_pickup_voice = NULL;
static AESNDPB *g_stoke_voice = NULL;
static AESNDPB *g_hiss_voice = NULL;
static AESNDPB *g_fire_out_voice = NULL;
static AESNDPB *g_theft_voice = NULL;

static bool g_audio_ok = false;
static u32 g_last_seq = 0u;

static u16 nf_volume_from_intensity(f32 intensity) {
    if (intensity <= 0.0f)
        return 0u;
    if (intensity >= 1.0f)
        return (u16)NF_AUDIO_VOLUME_MAX;
    return (u16)(intensity * (f32)NF_AUDIO_VOLUME_MAX);
}

static void nf_free_voices(void) {
    if (g_fire_voice != NULL) {
        AESND_SetVoiceStop(g_fire_voice, true);
        AESND_FreeVoice(g_fire_voice);
        g_fire_voice = NULL;
    }
    if (g_amb_voice != NULL) {
        AESND_SetVoiceStop(g_amb_voice, true);
        AESND_FreeVoice(g_amb_voice);
        g_amb_voice = NULL;
    }
    if (g_pickup_voice != NULL) {
        AESND_FreeVoice(g_pickup_voice);
        g_pickup_voice = NULL;
    }
    if (g_stoke_voice != NULL) {
        AESND_FreeVoice(g_stoke_voice);
        g_stoke_voice = NULL;
    }
    if (g_hiss_voice != NULL) {
        AESND_FreeVoice(g_hiss_voice);
        g_hiss_voice = NULL;
    }
    if (g_fire_out_voice != NULL) {
        AESND_FreeVoice(g_fire_out_voice);
        g_fire_out_voice = NULL;
    }
    if (g_theft_voice != NULL) {
        AESND_FreeVoice(g_theft_voice);
        g_theft_voice = NULL;
    }
}

bool platform_audio_init(void) {
    if (g_audio_ok)
        return true;

    g_last_seq = 0u;

    AESND_Init();

    g_fire_voice = AESND_AllocateVoice(NULL);
    g_amb_voice = AESND_AllocateVoice(NULL);
    g_pickup_voice = AESND_AllocateVoice(NULL);
    g_stoke_voice = AESND_AllocateVoice(NULL);
    g_hiss_voice = AESND_AllocateVoice(NULL);
    g_fire_out_voice = AESND_AllocateVoice(NULL);
    g_theft_voice = AESND_AllocateVoice(NULL);

    if (g_fire_voice == NULL || g_amb_voice == NULL ||
        g_pickup_voice == NULL || g_stoke_voice == NULL ||
        g_hiss_voice == NULL || g_fire_out_voice == NULL ||
        g_theft_voice == NULL) {
        /* Graceful degradation: release any partial allocation, stay silent. */
        nf_free_voices();
        g_audio_ok = false;
        return false;
    }

    /* Looping beds start silent; volumes follow core intensities each frame.
     * The PCM arrays are const .rodata — never written at runtime, so no
     * cache flush is needed before the audio DMA reads them. */
    AESND_PlayVoice(g_fire_voice, VOICE_MONO16, g_pcm_fire,
                    (u32)sizeof g_pcm_fire, NF_AUDIO_SAMPLE_RATE, 0u, true);
    AESND_SetVoiceVolume(g_fire_voice, 0u, 0u);
    AESND_PlayVoice(g_amb_voice, VOICE_MONO16, g_pcm_amb,
                    (u32)sizeof g_pcm_amb, NF_AUDIO_SAMPLE_RATE, 0u, true);
    AESND_SetVoiceVolume(g_amb_voice, 0u, 0u);

    g_audio_ok = true;
    return true;
}

static void nf_play_cue(const AudioEvent *ev) {
    AESNDPB *voice = NULL;
    const void *buf = NULL;
    u32 len = 0u;

    switch ((AudioCue)ev->cue) {
    case AUDIO_CUE_PICKUP:
        voice = g_pickup_voice;
        buf = g_pcm_pickup;
        len = (u32)sizeof g_pcm_pickup;
        break;
    case AUDIO_CUE_STOKE:
        voice = g_stoke_voice;
        buf = g_pcm_stoke;
        len = (u32)sizeof g_pcm_stoke;
        break;
    case AUDIO_CUE_ENEMY_HISS:
        voice = g_hiss_voice;
        buf = g_pcm_hiss;
        len = (u32)sizeof g_pcm_hiss;
        break;
    case AUDIO_CUE_FIRE_OUT:
        voice = g_fire_out_voice;
        buf = g_pcm_fire_out;
        len = (u32)sizeof g_pcm_fire_out;
        break;
    case AUDIO_CUE_THEFT:
        voice = g_theft_voice;
        buf = g_pcm_theft;
        len = (u32)sizeof g_pcm_theft;
        break;
    default:
        return;
    }

    if (voice == NULL || buf == NULL)
        return;
    AESND_PlayVoice(voice, VOICE_MONO16, buf, len, NF_AUDIO_SAMPLE_RATE, 0u,
                    false);
    const u16 vol = nf_volume_from_intensity(ev->intensity);
    AESND_SetVoiceVolume(voice, vol, vol);
}

void platform_audio_update(const GoldfishContext *gc) {
    if (!g_audio_ok || gc == NULL)
        return;

    /* M6: mute looping beds outside PLAYING (mode select/pause/game over).
     * Core emits no new cues while frozen, but the game-over FIRE_OUT event
     * emitted on the transition tick is still drained below and played. */
    if (gc->flow.screen != (u32)GAME_SCREEN_PLAYING) {
        AESND_SetVoiceVolume(g_fire_voice, 0u, 0u);
        AESND_SetVoiceVolume(g_amb_voice, 0u, 0u);
    } else {
        const u16 fire_vol = nf_volume_from_intensity(gc->audio.fire_intensity);
        AESND_SetVoiceVolume(g_fire_voice, fire_vol, fire_vol);
        const u16 amb_vol =
            nf_volume_from_intensity(gc->audio.ambience_intensity);
        AESND_SetVoiceVolume(g_amb_voice, amb_vol, amb_vol);
    }

    /* New session reset: core sequence counter restarted below our cursor. */
    if (gc->audio_event_seq < g_last_seq)
        g_last_seq = 0u;

    AudioEvent events[MAX_AUDIO_EVENTS];
    const u32 n = audio_events_after(gc, g_last_seq, events,
                                     (u32)MAX_AUDIO_EVENTS);
    for (u32 i = 0u; i < n; i++) {
        g_last_seq = events[i].seq;
        nf_play_cue(&events[i]);
    }
}

void platform_audio_shutdown(void) {
    if (!g_audio_ok)
        return;
    nf_free_voices();
    g_audio_ok = false;
    g_last_seq = 0u;
}