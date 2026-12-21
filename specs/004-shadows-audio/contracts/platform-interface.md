# Contract: Platform Interface — M4 shadows & audio

**Feature**: `004-shadows-audio` | **Date**: 2026-12-20
**Scope**: Thin Wii platform layer (Constitution IV). All hardware audio and
rendering I/O stays under `src/platform/`; gameplay math stays in `src/core/`.

---

## `platform_render.h` / `platform_render.c` — shadow silhouettes (FR-026)

- `platform_render_frame(const ElephantState *es, const GoldfishContext *gc)`
  keeps its signature and remains read-only.
- After props/sparks, iterate `es->enemies[0..es->enemy_count)` and draw every
  `alive` enemy as a dark low-poly silhouette (two stacked dark cubes: body +
  head) at `(enemy.x, y, enemy.z)` using GRRLIB primitives.
- Enemies are **never culled** based on light radius; beyond-light enemies are
  drawn as silhouettes so the player sees approaching threat.
- No enemy state is written, no fuel/time/approach arithmetic happens in the
  renderer. Enemy ids are already in `gc->visible_entity_ids` from core.
- New named constants in `platform_render.h`:
  `PLATFORM_ENEMY_BODY_SIZE`, `PLATFORM_ENEMY_HEAD_SIZE`,
  `PLATFORM_ENEMY_BODY_Y`, `PLATFORM_ENEMY_HEAD_Y`, `PLATFORM_ENEMY_COLOR`.

## `platform_audio.h` / `platform_audio.c` — aesndlib adapter (FR-025, US4)

```c
#ifndef NF_PLATFORM_AUDIO_H
#define NF_PLATFORM_AUDIO_H

#include <stdbool.h>
#include "goldfish_ctx.h"

/* Initialize aesndlib, generate PCM buffers and allocate voices.
 * Returns true when audio is usable; on any failure returns false and every
 * other function becomes a silent no-op (graceful degradation). */
bool platform_audio_init(void);

/* Read-only consume of core state: update loop volumes from gc->audio and
 * play queued events from gc->audio_events via audio_events_after(). */
void platform_audio_update(const GoldfishContext *gc);

/* Stop/reset voices and release platform audio state (idempotent). */
void platform_audio_shutdown(void);

#endif
```

Rules:
1. **Only** `src/platform/platform_audio.c` includes/uses `aesndlib.h` and
   calls `AESND_*`.
2. PCM buffers are static, `ATTRIBUTE_ALIGN(32)`, generated once in init
   (mono 16-bit, 32 kHz), `DCFlushRange`d before playback; no heap allocation
   in platform code.
3. `platform_audio_update` never mutates `GoldfishContext` or
   `ElephantState`; it reads `gc->audio.fire_intensity`,
   `gc->audio.ambience_intensity`, and events collected read-only by
   `audio_events_after()`.
4. Init failure (e.g., `AESND_AllocateVoice` returns NULL) leaves
   `g_audio_ok = false`; update/shutdown remain safe no-ops. No crash, silent
   play.
5. Event playback: `AUDIO_CUE_PICKUP` → pickup voice, `AUDIO_CUE_STOKE` →
   stoke voice, `AUDIO_CUE_ENEMY_HISS` → hiss voice,
   `AUDIO_CUE_FIRE_OUT` → fire-out voice; event intensity scales voice volume
   where applicable. Fire crackle loop volume tracks `fire_intensity` (fades
   to 0 at fuel 0); night ambience loop tracks `ambience_intensity`.
6. Platform tracks its own `g_last_seq`; if `gc->audio_event_seq < g_last_seq`
   (new session) it resets to 0 before collecting.

## `main.c` wiring

- Include `platform_audio.h`.
- After boot (VIDEO/GRRLIB/WPAD/state init), call
  `(void)platform_audio_init();` once before the frame loop. Failure is
  ignored (graceful degradation).
- `elephant_state_init()` now seeds enemies automatically; no separate enemy
  spawn call is required in `main.c` (the existing `prop_scatter_apply` stays).
- Once per frame after the fixed-tick loop and `goldfish_record_frame`, call
  `platform_audio_update(&g_goldfish);` before `platform_render_frame(...)`.
- On exit (HOME) call `platform_audio_shutdown();` before `GRRLIB_Exit()`.
- `platform_render_frame` already receives `&g_elephant`; enemy silhouettes
  appear without new platform state.

## Verification

- Host: `make test` (M4 suite + all existing suites) and `make check-boundary`
  (core purity/no heap/no nondeterminism); grep that `aesndlib` only appears
  under `src/platform/`.
- Wii: `make clean && make all` with 0 warnings; Dolphin boot shows dark enemy
  silhouettes among props/player and runs without crash, audio cues play
  (stoke/pickup/ambience/fire crackle); audio init failure leaves game
  playable and silent.
