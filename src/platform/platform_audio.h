/* platform_audio.h — aesndlib audio adapter consuming read-only core state
 * (M4, FR-025, research D8, contracts/platform-interface.md).
 *
 * All aesndlib calls are confined to src/platform/platform_audio.c. Core audio
 * events and derived bed intensities are consumed read-only; no gameplay math
 * or core state writes live here. If audio init fails every function becomes a
 * safe silent no-op (graceful degradation).
 */
#ifndef NF_PLATFORM_AUDIO_H
#define NF_PLATFORM_AUDIO_H

#include <stdbool.h>

#include "goldfish_ctx.h"

/* Initialize aesndlib, bind the precomputed PCM waveforms and allocate voices.
 * Returns true when audio is usable; on any failure returns false and every
 * other function becomes a silent no-op. */
bool platform_audio_init(void);

/* Read-only consume of core state: update loop volumes from gc->audio and play
 * queued events from gc->audio_events via core audio_events_after(). */
void platform_audio_update(const GoldfishContext *gc);

/* Stop voices and release platform audio state (idempotent). */
void platform_audio_shutdown(void);

#endif /* NF_PLATFORM_AUDIO_H */
