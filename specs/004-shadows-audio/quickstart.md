# Quickstart Validation: M4 — Shadows & Audio

**Feature**: `004-shadows-audio` | **Date**: 2026-12-20

## Prerequisites

- macOS with Xcode command line tools (`clang`) for host tests.
- devkitPro at `/opt/devkitpro` (`DEVKITPPC`, `DEVKITPRO`) only for the Wii
  `.dol` build.
- Dolphin emulator (optional, for visual/audio hardware verification).

## 1. Host tests (all suites, including M4)

```sh
env -u DEVKITPPC -u DEVKITPRO make test
```

Expected: all suites pass, including `[suite] M4 shadows & audio`; summary
shows `0 failed, 0 assertion failure(s)` and completes well under 10 s
(SC-016).

Targeted M4 checks:

```sh
./build/host/nightfire_host_tests | grep -E 'PASS test_(enemy|flashlight|sc013|sc014|audio|sim_stoke|sim_tick_audio)'
```

Key host guarantees (22 tests in `tests/test_m4_shadows_audio.c`):
- `test_enemy_spawn_deterministic_and_outside_light`,
  `test_enemy_spawn_tunables_capacity_and_clamps`,
  `test_elephant_state_init_spawns_seeded_enemies`,
  `test_enemy_spawn_apply_writes_only_enemy_fields` — FR-022.
- `test_enemy_approach_rate_endpoints_and_monotonicity` — FR-023.
- `test_flashlight_cone_geometry_and_boundaries`,
  `test_flashlight_repels_only_inside_cone_with_configured_force` — FR-024.
- `test_audio_pickup_stoke_emit_only_on_success`,
  `test_audio_stoke_event_precedes_same_tick_audio_update_cue`,
  `test_audio_update_tier_escalation_intervals_and_fire_out`,
  `test_audio_fire_out_latch_fresh_session_once`,
  `test_audio_emit_event_fields_and_clamp`,
  `test_audio_ring_wrap_and_readonly_sorted_collector`,
  `test_audio_proximity_tier_boundaries` — FR-025.
- `test_flashlight_light_composition_rules` — composition pin.
- `test_sim_stoke_repels_enemy_same_tick`,
  `test_enemy_light_repel_and_destroy_modes`,
  `test_contact_only_at_fuel_min_and_reach_boundary_inclusive` — US1 light/contact.
- `test_sc013_session_ends_within_worst_case_and_freezes`,
  `test_sc013_well_stoked_session_delays_threat_past_worst_case` — SC-013.
- `test_sc014_enemy_positions_bit_identical_over_60_seconds` — SC-014.
- `test_sim_tick_audio_updates_and_destroyed_enemy_hidden` — sim integration.
- Layout pins in `test_egm_state.c` match the M4 struct sizes
  (`BalanceConfig` 188, `Enemy` 16, `ElephantState` 1232, `AudioState` 32,
  `AudioEvent` 24, `FlashlightCone` 28, `GoldfishContext` 5576).

## 2. Boundary guards

```sh
make check-boundary
```

Expected: `check-boundary: PASS (3/3 guards)` — no hardware headers, no heap,
no `rand`/`time`/`clock` in `src/core/`.

Confirm audio isolation:

```sh
grep -rn 'aesndlib\|AESND_' src/core/ src/platform/
```

Expected: matches only under `src/platform/` (audio adapter).

Confirm renderer is read-only:

```sh
grep -n 'enemies\|enemy_count' src/platform/platform_render.c
```

Expected: reads `es->enemies` / `es->enemy_count` only; no assignments or
gameplay math.

## 3. Wii/Dolphin build

```sh
make clean && make all
```

Expected: 0 warnings; `build/nightfire_wii.dol` produced. The M4 cue
waveforms are precomputed read-only constants in
`src/platform/platform_audio_pcm.h` (baked offline by `tools/wav2c.c` from
the trimmed CC0 recordings in `assets/audio/`, sources in
`assets/audio/CREDITS.md`); `make pcm` regenerates them byte-identically and
is only needed when the WAVs or the baker change — `make all` never runs it.
Record size and sha256:

```sh
ls -l build/nightfire_wii.dol
shasum -a 256 build/nightfire_wii.dol
```

## 4. Dolphin verification (SC-015 / SC-013 hardware side)

1. Launch `build/nightfire_wii.dol` in Dolphin (or via `wiiload` on Wii).
2. Boot: 60x60 ground, player cube, props, HUD `100 / 100`, and dark
   low-poly enemy silhouettes distributed around the clearing outside the
   light radius (default 5 enemies).
3. Let the fire drain (or wait) — fire crackle volume fades, enemy hiss cues
   become more frequent/intense below 70/40/15 fuel, and at fuel 0 the fire-out
   sound plays once and enemy cues dominate.
4. Stoke a log/branch near the fire with A: stoke sound plays; enemies inside
   the enlarged light radius are pushed out (default repel mode) and visible
   as dark silhouettes; pickup plays the pickup cue.
5. Enable an audio-init failure path (e.g., temporarily return false from
   `platform_audio_init` or run with audio disabled): game still boots and
   runs silently without crash.
6. Verify shadow silhouettes remain visible beyond the light radius (not
   culled) and that rendering never changes enemy positions (code review +
   host determinism).
