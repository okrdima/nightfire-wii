# Contract: Core C API — M4 modules

**Feature**: `004-shadows-audio` | **Date**: 2026-12-20
**Scope**: New/extended hardware-free core surface for shadows & audio. Hard
rules from M1 still apply: standard C11, no hardware headers, no heap, no
mutable globals, no wall-clock, deterministic outputs.

---

## `enemy.h` / `enemy.c`

```c
#ifndef NF_CORE_ENEMY_H
#define NF_CORE_ENEMY_H

#include "balance_config.h"
#include "core_types.h"
#include "flashlight.h"

#define MAX_ENEMIES 16

#define ENEMY_LIGHT_MODE_REPEL   0u
#define ENEMY_LIGHT_MODE_DESTROY 1u
#define ENEMY_DIR_NONE  0u
#define ENEMY_DIR_NORTH 1u
#define ENEMY_DIR_SOUTH 2u
#define ENEMY_DIR_EAST  3u
#define ENEMY_DIR_WEST  4u

typedef struct Enemy {
    f32 x, z;
    f32 approach_rate;
    u8  dir;           /* current grid direction */
    u8  alive;
    u8  pad[2];
} Enemy;

typedef struct EnemyTickResult {
    u8  contact;       /* 1 if any alive enemy is within reach at fuel<=fuel_min */
    u32 alive_count;
    u32 harass_count;  /* alive enemies within reach of the player after step */
} EnemyTickResult;

/* Pure linear fuel→rate map (FR-023): rate_min at fuel_max, rate_max at
 * fuel_min; clamped fuel; strictly non-increasing with fuel. */
f32 enemy_approach_rate(f32 fuel, const BalanceConfig *cfg);

/* Pure seeded spawn generator (FR-022). Fully initializes out[0..MAX_ENEMIES)
 * (memset 0 first). Places min(cfg->enemy_count, MAX_ENEMIES, MAX_VISIBLE-1)
 * enemies using CoreRng seeded from world_seed (domain-separated); each has
 * radius in [spawn_min, spawn_max] clamped to >= light_radius and
 * <= world_half_size. Returns count placed. */
u32 enemy_spawn_generate(Enemy out[MAX_ENEMIES], u32 world_seed,
                         const BalanceConfig *cfg, f32 light_radius);

/* Session start helper (called by elephant_state_init and available to
 * tests): regenerates es->enemies + es->enemy_count from es->world_seed and
 * current light radius. Writes only enemies/enemy_count. */
void enemy_spawn_apply(struct ElephantState *es);

/* Pure per-tick enemy step (FR-022/023/024 + composition D6). Mutates the
 * provided enemies[0..enemy_count) array only; no globals. Movement is
 * axis-aligned on a 2.0-unit grid with junction decisions toward the player;
 * `player_x`/`player_z` drive direction choice and harassment reach. */
EnemyTickResult enemy_update(Enemy enemies[MAX_ENEMIES], u32 enemy_count,
                             f32 fuel, f32 light_radius,
                             const FlashlightCone *flashlight,
                             const BalanceConfig *cfg,
                             f32 player_x, f32 player_z);

/* Per-tick fuel drain added by nearby shadows (PRD §2): each harassing
 * enemy adds 0.5 * cfg->base_drain_per_sec * SIM_DT_SEC. Pure. */
f32 enemy_harass_drain(u32 harass_count, const BalanceConfig *cfg);

#endif
```

Invariants (test-pinned):
- `out[i].alive ∈ {0,1}`; zero-filled tail beyond returned count.
- Spawned positions satisfy `x²+z² >= light_radius²` and
  `|x|,|z| <= world_half_size`; count never exceeds `MAX_ENEMIES` or
  `MAX_VISIBLE - 1`.
- `enemy_approach_rate(fuel_a) >= enemy_approach_rate(fuel_b)` whenever
  `fuel_a < fuel_b`; endpoints equal `*_max` / `*_min`.
- `harass_count` counts alive enemies with final distance to `(player_x,
  player_z)` `<= enemy_reach_radius` (inclusive); dead enemies never harass.
- `sim_tick()` subtracts `enemy_harass_drain(harass_count, cfg)` from
  `campfire_fuel` (clamped to `[fuel_min, fuel_max]`) when the session is not
  over, so shadows provide a real fuel-drain consequence before contact.
- No function writes `GoldfishContext` or `ElephantState` fields other than
  the documented enemy fields.

## `flashlight.h` / `flashlight.c`

```c
#ifndef NF_CORE_FLASHLIGHT_H
#define NF_CORE_FLASHLIGHT_H

#include <stdbool.h>
#include "balance_config.h"
#include "core_types.h"

#define FLASHLIGHT_AIM_EPSILON 1e-4f

typedef struct FlashlightCone {
    f32 origin_x, origin_z;
    f32 dir_x, dir_z;     /* unit vector when active; zero when inactive */
    f32 range;
    f32 cos_half_angle;
    u8  active;           /* + 3 bytes struct padding ⇒ 28 bytes */
} FlashlightCone;

/* Pure cone constructor from projected ground aim (PRD §3 IR aim).
 * Active iff aim_valid and |aim-origin| > FLASHLIGHT_AIM_EPSILON. */
FlashlightCone flashlight_cone_from_aim(f32 origin_x, f32 origin_z,
                                        f32 aim_x, f32 aim_z, bool aim_valid,
                                        const BalanceConfig *cfg);

/* Wrapper using PlayerTransform (goldfish_ctx.h); pure read-only. */
struct PlayerTransform; /* tag forward declaration (avoids include cycle) */
FlashlightCone flashlight_cone_from_player(const struct PlayerTransform *player,
                                           const BalanceConfig *cfg);

/* Pure cone geometry check (FR-024): true iff active, squared distance
 * <= range², and (at origin or dot>0 && dot² >= cos²·d²). Boundary inclusive. */
bool flashlight_contains(const FlashlightCone *cone, f32 x, f32 z);

#endif
```

`flashlight_cone_from_player` is declared with `const PlayerTransform *` in
practice (header forward-declares `typedef struct PlayerTransform
PlayerTransform;` so `goldfish_ctx.h` and `flashlight.h` do not form an
include cycle).

## `audio_events.h` (types only)

```c
#define MAX_AUDIO_EVENTS 16
#define AUDIO_PROXIMITY_TIERS 3

typedef enum AudioCue {
    AUDIO_CUE_ENEMY_HISS = 0,
    AUDIO_CUE_PICKUP,
    AUDIO_CUE_STOKE,
    AUDIO_CUE_FIRE_OUT,
    AUDIO_CUE_COUNT
} AudioCue;

typedef struct AudioEvent {
    u32 cue;        /* AudioCue */
    f32 intensity;  /* clamped 0..1 */
    u64 tick;       /* trigger tick */
    u32 seq;        /* monotonic per-session sequence (from 1) */
} AudioEvent;

typedef struct AudioState {
    f32 fire_intensity;      /* fuel fraction 0..1 */
    f32 ambience_intensity;  /* cfg->audio_ambience_intensity */
    f32 enemy_pressure;      /* proximity_tier / 3 */
    u32 proximity_tier;      /* latched 0..3 */
    u64 last_cue_tick;
    u8  fire_out_emitted;
    u8  pad[3];
} AudioState;
```

## `audio.h` / `audio.c`

```c
/* Emit one event into gc->audio_events ring (FR-025). Assigns next seq and
 * current tick. Returns pointer to the written slot (or NULL on bad args). */
AudioEvent *audio_emit_event(GoldfishContext *gc, u32 cue, f32 intensity);

/* Per-tick derived mix + event emission (threshold/periodic hiss, fire-out).
 * Reads es->campfire_fuel, es->balance; writes gc->audio and events only. */
void audio_update(const ElephantState *es, GoldfishContext *gc);

/* Pure read-only collector: copies events with seq > after_seq into out[0..cap)
 * sorted ascending by seq. Returns number copied. Never mutates gc. */
u32 audio_events_after(const GoldfishContext *gc, u32 after_seq,
                       AudioEvent *out, u32 cap);

/* Pure tier classifier (0 above high, 1 <=high, 2 <=mid, 3 <=low). */
u32 audio_proximity_tier(f32 fuel, const BalanceConfig *cfg);
```

Invariants (test-pinned):
- Events in the ring have unique monotonic `seq`; `audio_events_after` returns
  them in ascending `seq` order and never overflows `cap`.
- `audio_events_after` leaves `gc` bit-unchanged.
- `audio_update` emits `AUDIO_CUE_FIRE_OUT` at most once per session and only
  when `fuel <= fuel_min`; `fire_intensity == 0` at fuel 0; enemy cue
  intensity/frequency increases as fuel drops through the configured
  thresholds.
- `wood_pickup` / `wood_stoke` emit PICKUP/STOKE only on success.

## `sim.h` / `sim.c` tick delta

Order after M4:

```
1.  elephant_state_tick()
1a. wood_respawn_tick(es) (inactive prop timers count down; deterministic)
1b. campfire_light = campfire_light_from_fuel(post-tick fuel)
2.  input_history push
3.  player movement (carry penalty) + aim
3c. spark_update()
3d. A/interact → wood_handle_interact()
3e. campfire_light refresh after possible stoke
3f. FlashlightCone cone = flashlight_cone_from_player(player, cfg);
    if (!gc->session_over) {
        EnemyTickResult r = enemy_update(es->enemies, es->enemy_count,
                                         fuel, campfire_light.radius,
                                         &cone, cfg, px, pz);
        if (r.contact) gc->session_over = 1u;
        else if (r.harass_count > 0) fuel = clamp(fuel -
             enemy_harass_drain(r.harass_count, cfg), fuel_min, fuel_max);
        if (fuel changed) campfire_light = campfire_light_from_fuel(fuel, cfg);
    }
3g. audio_update(es, gc)
4.  visible set: player id 0 + alive enemies ids 1..enemy_count (cap MAX_VISIBLE)
5.  telemetry.tick_index++
```

## Updated structs / writer map

- `ElephantState` sanctioned writers gain `enemy_spawn_generate` via init and
  `enemy_update` (via `sim_tick`) for `enemies[]` / `enemy_count` only.
- `GoldfishContext` gains `session_over`, `audio`, `audio_events[]`,
  `audio_event_head`, `audio_event_seq`; `goldfish_ctx_init` zeroes all.
- `BalanceConfig` gains the M4 tunables in research.md §D10.
