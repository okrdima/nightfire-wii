/* audio.h — core audio event emission and derived mix (M4, FR-025,
 * research D7).
 *
 * Pure core functions: no hardware headers, no heap, no globals, no wall
 * clock. The platform audio adapter consumes the GoldfishContext event ring
 * read-only through audio_events_after().
 */
#ifndef NF_CORE_AUDIO_H
#define NF_CORE_AUDIO_H

#include "audio_events.h"
#include "balance_config.h"
#include "core_types.h"

struct ElephantState;
struct GoldfishContext;

/* Emit one event into gc->audio_events ring (FR-025). Assigns the next
 * monotonic sequence number (starting at 1) and current telemetry tick.
 * Intensity is clamped to [0,1]. Returns the written slot, or NULL on bad
 * arguments. Overwrites the oldest slot when the ring wraps. */
AudioEvent *audio_emit_event(struct GoldfishContext *gc, u32 cue,
                             f32 intensity);

/* Per-tick derived mix + event emission: updates gc->audio bed intensities,
 * emits enemy proximity hisses on tier increases and at tier-scaled intervals,
 * and emits AUDIO_CUE_FIRE_OUT once per session when fuel <= fuel_min. Reads
 * es->campfire_fuel / es->balance only; writes gc->audio and the event ring. */
void audio_update(const struct ElephantState *es,
                  struct GoldfishContext *gc);

/* Pure read-only collector: copies events with seq > after_seq into
 * out[0..cap) sorted ascending by seq. Returns the number copied. Never
 * mutates gc. */
u32 audio_events_after(const struct GoldfishContext *gc, u32 after_seq,
                       AudioEvent *out, u32 cap);

/* Pure proximity tier classifier: 0 above high, 1 <= high, 2 <= mid,
 * 3 <= low (fuel thresholds from BalanceConfig). */
u32 audio_proximity_tier(f32 fuel, const BalanceConfig *cfg);

#endif /* NF_CORE_AUDIO_H */
