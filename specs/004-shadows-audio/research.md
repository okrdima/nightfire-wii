# Research: M4 — Shadows & Audio

**Feature**: `004-shadows-audio` | **Date**: 2026-12-20
**Spec**: [spec.md](./spec.md) | **Constitution**: v1.0.1

All open questions from the spec are resolved below. Decisions are binding for
the implementation and host tests.

---

## D1. EGM classification of M4 state

- **Decision**:
  - `Enemy enemies[MAX_ENEMIES]` and `u32 enemy_count` live in
    **`ElephantState`**. They are session-scoped world state (like
    `static_props`), derived deterministically from `world_seed`, reset by
    `elephant_state_init()`, and **never serialized** (M5's codec still writes
    only `best_time_sec`).
  - `session_over`, `visible_entity_ids` entries for enemies, the derived
    `AudioState` bed and the `AudioEvent` ring live in **`GoldfishContext`**.
    They are recomputed/emitted per tick and erased by `goldfish_ctx_init()`.
- **Rationale**: Enemies depend on `world_seed` (FR-022) and are driven by
  persistent `campfire_fuel`; keeping them in `ElephantState` preserves the M1
  invariant that `GoldfishContext` holds no seed-derived state
  (`test_goldfish_independent_of_world_seed`). The visible list carries only
  entity ids (`0` = player, `1..enemy_count` = enemies), never their seeded
  coordinates, so Goldfish remains seed-independent while alive counts match.
  Nothing in M4 persists across sessions, satisfying the spec edge case.
- **Alternatives considered**:
  - Enemies in `GoldfishContext`: rejected because it puts seed-derived
    positions in the transient bucket and breaks the M1 seed-isolation test.
  - Enemies in a new global/module state: rejected (Constitution I: no
    ad-hoc state outside the EGM structs).

## D2. Deterministic seeded spawn (FR-022)

- **Decision**: `enemy_spawn_generate(out, world_seed, cfg, light_radius)`
  zero-fills `out[MAX_ENEMIES]`, seeds a function-local `CoreRng` with
  `world_seed ^ 0x454E454Du` ("ENEM" domain separation from prop scatter), and
  emits `want = min(cfg->enemy_count, MAX_ENEMIES, MAX_VISIBLE - 1)` enemies.
  For each enemy it draws:
  1. `angle = next_f32() * 2π`
  2. `u = next_f32()`
  3. `r = enemy_spawn_min_radius + (enemy_spawn_max_radius - enemy_spawn_min_radius) * u`
  4. `r = max(r, light_radius)` and `r = min(r, world_half_size)`
  5. `x = cosf(angle) * r`, `z = sinf(angle) * r`, `approach_rate = 0`, `alive = 1`
- `elephant_state_init()` calls the generator directly after installing
  `balance` and `fuel_start`, so the tick loop always starts with the seeded
  enemies in place. `enemy_spawn_apply(ElephantState *)` is also exposed for
  tests and explicit re-seeding.
- Capacity: `MAX_ENEMIES = 16`, `MAX_VISIBLE = 32`, so `1 + MAX_ENEMIES <=
  MAX_VISIBLE`; spawning stops at `MAX_ENEMIES` and at `MAX_VISIBLE - 1`, so
  `visible_entity_ids` can never overflow (spec edge case).
- **Rationale**: Polar sampling guarantees the annulus band and "outside the
  light radius" by construction (`r >= light_radius`), unlike rejection
  sampling which can exhaust its attempt budget. `CoreRng` + fixed draw order
  gives bit-identical positions for identical seed (SC-014).
- **Alternatives considered**: Rejection-sampling in the annulus (like M3
  props) — rejected because an attempt budget could under-spawn for some
  seeds. Inline trig-free lattice — rejected because it would break the
  "seeded scatter" look and give poor angular distribution.

## D3. Fuel-scaled approach law (FR-023)

- **Decision**: `enemy_approach_rate(fuel, cfg)` is a pure linear map:
  ```
  f = clamp(fuel, fuel_min, fuel_max)
  t = (f - fuel_min) / (fuel_max - fuel_min)     // 0 at fuel_min, 1 at fuel_max
  rate = enemy_approach_rate_max
       + (enemy_approach_rate_min - enemy_approach_rate_max) * t
  ```
  Defaults: `enemy_approach_rate_min = 0.15f` (at fuel 100),
  `enemy_approach_rate_max = 2.0f` (at fuel 0) world units/sec.
- Each tick moves an alive enemy toward `(0,0)` by `rate * SIM_DT_SEC`; the
  step never overshoots the origin. The rate is stored in `enemy.approach_rate`
  for rendering/debug introspection.
- **Worst-case time**: `enemy_worst_case_sec = 60.0f` (SC-013 bound,
  matching the 60 s / 3,600-tick horizon used by SC-014). At fuel 0 with
  default spawn band 20–28 and reach radius 1.5, the furthest enemy needs
  `(28 - 1.5) / 2.0 = 13.25 s`, well inside 60 s.
- **Monotonicity**: rate is constant/weakly increasing as fuel decreases and
  strictly increasing when `rate_min < rate_max`; host test samples fuel
  100/75/50/25/0 and validates endpoints.
- **Alternatives considered**: Quadratic/exponential fuel curve — adds tuning
  surface with no gameplay benefit; linear gives easy, testable endpoints.

## D4. Light interaction, stoke defense, and session end (US1, SC-013)

- **Decision**:
  - The derived `CampfireLight.radius` from M2 is the light boundary each tick
    (fuel fraction × `campfire_light_radius_max`).
  - After the approach step, let `P0` be the base position and `R` the current
    light radius. If `R > 0` and `|P0| < R`, the enemy is **inside the light**:
    - `enemy_light_mode == ENEMY_LIGHT_MODE_REPEL (0)` (default): project the
      enemy radially outward to the light boundary (`|P| = R`).
    - `enemy_light_mode == ENEMY_LIGHT_MODE_DESTROY (1)`: set `alive = 0`,
      position zeroed; the slot is dead for the rest of the session.
  - Stoke defense is the same rule: `sim_tick` refreshes the derived light
    after `wood_stoke` (step 3e), then runs the enemy step, so enemies inside
    the newly enlarged radius are repelled/destroyed in the same tick,
    deterministically.
  - **Session-end rule (pinned tick rule)**: on the enemy step, if
    `campfire_fuel <= fuel_min` AND any alive enemy has squared distance to
    the origin `<= enemy_reach_radius²` (default 1.5), the step reports
    `contact = 1` and `sim_tick` sets `goldfish->session_over = 1`. Once
    `session_over` is set, subsequent ticks skip the enemy step entirely
    (positions, alive flags, approach rates stay bit-frozen). Other simulation
    steps (input, player, audio bed) continue; the platform can display the
    ended state and the existing M2/M5 save-on-fuel-zero rule remains.
  - At fuel > 0, contact does not end the session (stoking restores defense);
    this makes "a well-stoked session delays this indefinitely" true while the
    no-input fuel-0 session ends within the 60 s worst-case bound.
- **Rationale**: Instant radial projection to `R` makes stoke repulsion
  immediate and bit-exact without an extra velocity state. Latching
  `session_over` in Goldfish satisfies the edge case "session-end condition
  fires; enemies stop updating afterward, deterministically" without adding
  persistent state.
- **Alternatives considered**: Enemy contact at any fuel — rejected because
  fuel > 0 should be defensible by stoking. Immediate session end at fuel 0 —
  rejected because SC-013 requires enemies to reach the campfire at fuel 0.

## D5. Flashlight cone geometry and aim mapping (FR-024, US2)

- **Decision**:
  - Aim mapping uses the existing PRD §3 path: Wiimote IR cursor projected onto
    the ground plane (`PlayerTransform.aim_x/aim_z`, `aim_valid`). A pure
    `flashlight_cone_from_aim(origin, aim, aim_valid, cfg)` builds a
    `FlashlightCone`:
    - active iff `aim_valid` and `|aim - origin| > 1e-4f`;
    - direction = normalized `(aim - origin)`;
    - `range = cfg->flashlight_range` (default 14.0f);
    - `cos_half_angle = cfg->flashlight_cos_half_angle` (default
      `0.9063078f`, 25° half-angle).
    - `flashlight_cone_from_player(const PlayerTransform *, cfg)` wraps it for
      `sim_tick`.
  - `flashlight_contains(cone, x, z)` is a pure geometry check with no state:
    ```
    d = (x - origin_x, z - origin_z)
    d2 = dx² + dz²
    if !cone->active || d2 > range²: false
    if d2 == 0: true
    dot = dx*dir_x + dz*dir_z
    return dot > 0 && dot² >= cos² * d2     // boundary-inclusive cone edge
    ```
  - Repulsion rule: if `flashlight_contains` is true for the enemy's
    start-of-tick position, the flashlight pushes it directly away from the
    flashlight origin by `flashlight_repel_speed * SIM_DT_SEC` (default
    4.0 units/sec), normalized `(enemy - origin)`, falling back to `cone.dir`
    if the enemy is exactly at the origin. Enemies outside the cone are
    untouched by the flashlight.
- **Rationale**: Squared-dot compare avoids per-enemy `acosf`/`atan2f`,
  matches the inclusive-boundary convention of M3 pickup/stoke ranges, and
  makes the cone check trivially testable with points on/off the boundary.
  "Aim from Nunchuk stick" was listed as an open question; PRD §3 is
  authoritative (IR cursor) and M1 already projects IR onto the ground plane,
  so no analog aim path is added.
- **Alternatives considered**: Aiming with the Nunchuk stick — rejected
  because it conflicts with PRD §3 and existing M1 aim behavior. Tapering
  repulsion toward the cone edge — rejected; constant force inside the cone is
  simpler and test-pinned.

## D6. Repulsion composition rule (spec edge case, host-pinned)

- **Decision**: **Max effect wins; ties favor the campfire light.** In one
  enemy step:
  1. Compute the approach-only base `P0`.
  2. Compute the light-repelled candidate `PL` (radial projection to `R`) when
     `P0` is inside the light radius; in destroy mode the enemy is destroyed
     and this takes precedence over any flashlight effect.
  3. Compute the flashlight-repelled candidate `PF` (from `P0`, pushed away
     from the flashlight origin) when the flashlight cone contains the
     enemy's start-of-tick position.
  4. If both `PL` and `PF` exist, choose the candidate with the larger
     distance from the origin; on a tie choose `PL`. If only one exists, use
     it; otherwise use `P0`.
  5. Clamp the chosen position to `±world_half_size`.
- **Rationale**: Explicit "max effect wins" satisfies the spec's suggested
  rule without summing forces (which could launch enemies unpredictably and
  complicate stoke defense). Comparing distances is deterministic and easy to
  assert in the host test (`result == max(light-only, flashlight-only)` and
  `result != sum`).
- **Alternatives considered**: Adding both displacements — rejected because
  overlapping sources would stack into teleport-like motion. Flashlight
  always wins — contradicts "max effect wins" tie expectations.

## D7. Core audio events and derived mix (FR-025, US4)

- **Decision**:
  - Types in `src/core/audio_events.h`, logic in `src/core/audio.h/.c`.
  - `AudioEvent` = `{ cue, intensity, tick, seq }` where `cue` is an
    `AudioCue` enum (`ENEMY_HISS`, `PICKUP`, `STOKE`, `FIRE_OUT`; the two
    looping beds are represented by `AudioState`, not events). `tick` is
    `goldfish->telemetry.tick_index` at emission, `seq` is a per-session
    monotonic counter starting at 1.
  - `AudioEvent audio_events[MAX_AUDIO_EVENTS]` (16-slot ring),
    `audio_event_head`, `audio_event_seq` live in `GoldfishContext`.
    `audio_emit_event(gc, cue, intensity)` overwrites the oldest slot on wrap.
  - `audio_events_after(gc, after_seq, out, cap)` is a pure read-only collector
    returning events with `seq > after_seq` sorted ascending by `seq` (platform
    consumes this without mutating core state).
  - Emission sources:
    - `wood_pickup` success -> `AUDIO_CUE_PICKUP` (intensity 1.0).
    - `wood_stoke` success -> `AUDIO_CUE_STOKE` (intensity 1.0), same tick
      index, after any earlier event that tick.
    - `audio_update(es, gc)` each tick:
      - `AudioState.fire_intensity = clamp((fuel - fuel_min) /
        (fuel_max - fuel_min), 0, 1)` (crackle bed; 0 at fuel 0);
      - `AudioState.ambience_intensity = cfg->audio_ambience_intensity`;
      - `AudioState.enemy_pressure = tier / 3` where tier 0..3 is derived from
        fuel thresholds (`audio_threshold_high/mid/low`, defaults 70/40/15):
        tier 0 above high, 1 at/below high, 2 at/below mid, 3 at/below low;
      - one `AUDIO_CUE_ENEMY_HISS` immediately whenever tier increases
        (threshold crossing), intensity `1 - fire_intensity`;
      - periodic `AUDIO_CUE_ENEMY_HISS` while tier > 0 every
        `audio_cue_interval_ticks(tier)`: tier 1 = `audio_cue_interval_ticks`
        (180), tier 2 = `max(min, base/2)` (90), tier 3 =
        `audio_cue_min_interval_ticks` (60); frequency rises as fuel drops;
      - one `AUDIO_CUE_FIRE_OUT` (latched once per session) when
        `fuel <= fuel_min`.
- **Rationale**: Events are plain data crossing core→platform; the bridge
  never calls aesndlib from core. Fuel-threshold cues are deterministic and
  host-testable (`SC-016`), and the sequence number makes ordering
  unambiguous even when multiple cues share a tick.
- **Alternatives considered**: Emitting events directly from platform by
  polling fuel — rejected (FR-025 requires core-emitted events). Separate
  queue per cue — rejected; one bounded ring preserves ordering.

## D8. Platform audio with aesndlib (US4)

- **Decision**: New `src/platform/platform_audio.h/.c`:
  - `platform_audio_init()` calls `AESND_Init()`, allocates two loop voices
    (fire crackle, night ambience) and four one-shot voices (pickup, stoke,
    enemy hiss, fire out) via `AESND_AllocateVoice(NULL)`. Any NULL voice
    allocation frees what was obtained and returns `false`; a `g_audio_ok`
    flag gates every later call, so the game stays silent and never crashes
    (graceful degradation; aesndlib's `AESND_Init` itself returns `void`).
  - No external asset files: mono 16-bit 32 kHz PCM buffers are generated once
    at init into static `ATTRIBUTE_ALIGN(32)` arrays (deterministic LCG, no
    heap), flushed with `DCFlushRange`, and played with `AESND_PlayVoice`
    (`VOICE_MONO16`, `VOICE_FREQ32KHZ`). Loops are started silent and volume
    is updated from core state.
  - `platform_audio_update(const GoldfishContext *gc)` reads only core state:
    sets loop volumes from `gc->audio.fire_intensity` and
    `gc->audio.ambience_intensity`; calls `audio_events_after(gc,
    g_last_seq, buf, MAX_AUDIO_EVENTS)` into a stack array and plays each cue
    on its voice, updating `g_last_seq`. If `gc->audio_event_seq < g_last_seq`
    (new session reset) it resets `g_last_seq = 0`. No core writes.
  - `platform_audio_shutdown()` resets voices (`AESND_Reset`) when ready.
  - `main.c` calls init after boot, update once per frame after simulation,
    shutdown on exit.
- **Rationale**: Generated waveforms keep the repo asset-free and the `.dol`
  self-contained; static aligned buffers satisfy the hardware audio alignment
  rule. All `aesndlib` symbols stay under `src/platform/` (Constitution IV).
- **Alternatives considered**: Embedding WAV files under `assets/` — adds
  file I/O and asset pipeline for simple cues; rejected for M4. Streaming
  callback audio — unnecessary for short loops/cues.

## D9. Shadow silhouette rendering (FR-026, US3)

- **Decision**: `platform_render_frame()` reads `const ElephantState *es` and
  iterates `es->enemies[0..enemy_count)` for `alive` slots, drawing each as a
  low-poly dark silhouette (two stacked dark cubes: body + head, color
  `0x0A0A12FF`) at `(enemy.x, *, enemy.z)` in 3D mode. All alive enemies are
  drawn regardless of light radius (silhouetted, never culled); no enemy
  position/state writes and no gameplay math in the renderer. Enemy ids
  `1..enemy_count` are appended to `visible_entity_ids` by core each tick
  (capped at `MAX_VISIBLE`).
- **Rationale**: Satisfies US3 scenarios (dark low-poly shapes, beyond-light
  enemies rendered rather than culled, render reads only computed core state)
  while staying inside the existing GRRLIB cube vocabulary.
- **Alternatives considered**: Real-time shadow mapping / alpha blending —
  out of scope per spec assumptions and GX budget. Culling enemies outside
  light radius — explicitly forbidden by US3 scenario 2.

## D10. `BalanceConfig` tunables (defaults frozen)

| Field | Type | Default | Meaning |
|---|---|---|---|
| `enemy_count` | `u32` | `3` | Desired enemies; clamped to `MAX_ENEMIES`/`MAX_VISIBLE-1` |
| `enemy_spawn_min_radius` | `f32` | `20.0f` | Inner spawn annulus radius (> light radius max) |
| `enemy_spawn_max_radius` | `f32` | `28.0f` | Outer spawn annulus radius (<= world half-size) |
| `enemy_approach_rate_min` | `f32` | `0.15f` | Units/sec at `fuel_max` |
| `enemy_approach_rate_max` | `f32` | `2.0f` | Units/sec at `fuel_min` |
| `enemy_reach_radius` | `f32` | `1.5f` | Campfire contact radius for session end at fuel 0; also inclusive player-harass radius (each nearby shadow adds half base drain) |
| `enemy_light_mode` | `u32` | `0` | 0 = repel to light boundary, 1 = destroy |
| `enemy_worst_case_sec` | `f32` | `60.0f` | SC-013 bound (documented, test horizon) |
| `flashlight_range` | `f32` | `14.0f` | Cone length (world units) |
| `flashlight_cos_half_angle` | `f32` | `0.9063078f` | cos(25°), cone half-angle |
| `flashlight_repel_speed` | `f32` | `4.0f` | Push-away speed inside cone (units/sec) |
| `audio_threshold_high` | `f32` | `70.0f` | Fuel threshold for tier 1 proximity cues |
| `audio_threshold_mid` | `f32` | `40.0f` | Fuel threshold for tier 2 |
| `audio_threshold_low` | `f32` | `15.0f` | Fuel threshold for tier 3 |
| `audio_cue_interval_ticks` | `u32` | `180u` | Tier-1 cue interval (3 s at 60 Hz) |
| `audio_cue_min_interval_ticks` | `u32` | `60u` | Tier-3 cue interval (1 s at 60 Hz) |
| `audio_ambience_intensity` | `f32` | `0.35f` | Night ambience bed intensity (0..1) |

Validation invariants (host-tested): `enemy_count > 0`, spawn min <= max,
`enemy_spawn_min_radius >= campfire_light_radius_max` (default config),
`enemy_spawn_max_radius <= world_half_size`, `0 < approach_rate_min <=
approach_rate_max`, `enemy_reach_radius > 0`, `enemy_light_mode` is 0 or 1,
`enemy_worst_case_sec > 0`, `flashlight_range > 0`, `0 <
flashlight_cos_half_angle < 1`, `flashlight_repel_speed > 0`,
`audio_threshold_low < audio_threshold_mid < audio_threshold_high` within
`[fuel_min, fuel_max]`, `0 < audio_cue_min_interval_ticks <=
audio_cue_interval_ticks`, `0 <= audio_ambience_intensity <= 1`.

## D11. Tick order and test plan

`sim_tick` fixed order becomes:

```
1.  elephant_state_tick()
1b. campfire_light = f(post-tick fuel)
2.  input_history push
3.  player movement (carry penalty) + aim
3c. spark_update()
3d. A-press -> wood_handle_interact() (may emit PICKUP/STOKE event)
3e. campfire_light = f(fuel after possible stoke)
3f. flashlight cone from player; enemy_update() unless session_over
    (sets session_over on contact at fuel <= fuel_min)
3g. audio_update() (bed intensities, threshold/periodic cues, fire-out latch)
4.  visible set = player id 0 + alive enemies ids 1..N (cap MAX_VISIBLE)
5.  telemetry.tick_index++
```

Host suite `tests/test_m4_shadows_audio.c` registered in `tests/test_main.c`
covers FR-022..FR-028 and SC-013/014/016 (spawn determinism, capacity, fuel
monotonicity, approach/light/stoke rules, session end and well-stoked delay,
60 s bit-identity, cone boundaries/aim mapping, repulsion-only-in-cone,
composition max-wins, event ordering/thresholds/fire-out/ring read-only).
Existing layout pins in `tests/test_egm_state.c` are updated for the grown
`BalanceConfig`/`ElephantState`/`GoldfishContext`, and the M1 visible-set test
is updated to expect player id 0 plus alive enemy ids (M4 behavior change).
