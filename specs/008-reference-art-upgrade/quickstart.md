# Quickstart: M8 — Reference Art Upgrade

**Feature**: `specs/008-reference-art-upgrade`
**Date**: 2026-12-26

This is the validation guide for the staged reference-art upgrade. Stage 1
(hero + enemy) is validated and accepted **before** Stage 2 (campfire +
lighting + environment) is accepted (FR-064 / SC-040). Host checks come first,
then Wii builds, deterministic Dolphin captures, performance, fallback, and
real-Wii sign-off.

The reference images in `assets/inspirations/` are aesthetic direction only.
They are never loaded by the game and no pixels/geometry are copied from them.

---

## 1. Prerequisites

- macOS with Xcode command line tools (`clang`) for host tests and the
  texture baker.
- devkitPro (`DEVKITPPC=/opt/devkitpro/devkitPPC`) for the Wii `.dol`.
- Dolphin emulator for deterministic frame captures and performance checks.
- A real Wii + sensor bar + Wiimote/Nunchuk for final hardware sign-off
  (record as **pending** if hardware is unavailable, as in M7).

Verify the baseline before starting M8 implementation:

```sh
env -u DEVKITPPC -u DEVKITPRO make test
make check-boundary
```

Expected baseline: all M1–M7 tests pass (177 tests, 0 failed) and boundary
guards report `PASS (3/3 guards)`.

---

## 2. Host Tests

```sh
env -u DEVKITPPC -u DEVKITPRO make test
```

Expected after M8:

- All M1–M6 suites pass unchanged, including the EGM layout pins
  (`sizeof(ElephantState) == 1268`, `sizeof(GoldfishContext) == 5992`,
  `sizeof(BalanceConfig) == 212`).
- The M7 suite (`tests/test_m7_visual_identity.c`) passes with its deliberate
  M8 pin updates (palette role count/values, `MAX_DECOR`,
  `DECOR_TARGET_COUNT`, `DECOR_KIND_COUNT`).
- The new M8 suite (`tests/test_m8_reference_art.c`, registered as
  `nf_suite_m8_reference_art_run()` in `tests/test_main.c`) passes:
  - palette extension values/order and unchanged M7 first 17 roles,
  - `visual_bundle_sticks()` boundaries, cap, monotonicity, zero-limit safety,
  - decor determinism, bounds, keep-out, prop clearance, spacing, capacity
    edges, inner-band kind restrictions, fallen-log presence, complete menu
    pine ring,
  - any new pure geometry/shade helper pins added within the plan's scope.
- Exit code 0, `0 failed, 0 assertion failure(s)`.

Stage 1 gate: the M8 tests required by Stage 1 (palette, bundle helper, updated
pins) pass. Stage 2 decor tests may remain unimplemented until Stage 2.

---

## 3. Boundary Guards

```sh
make check-boundary
```

Expected:

```text
guard 1/3: hardware headers in core
guard 2/3: heap allocation anywhere in core or platform frame code
guard 3/3: banned nondeterminism sources in core
check-boundary: PASS (3/3 guards)
```

M8 must keep `src/core/*` free of `ogc`/`gccore.h`/`wiiuse`/`grrlib.h`, keep
`malloc`/`calloc`/`realloc`/`free(` out of both `src/core/` and
`src/platform/` (including the new `platform_mesh.c` and
`platform_models.c`), and keep wall-clock/`rand` calls out of `src/core/`.

---

## 4. Textures

New tiles are baked offline, never at runtime:

```sh
make textures
git diff -- src/platform/platform_textures_data.h
```

Expected:

- Header regenerates identically on repeat runs (byte-identical; commit it
  when the tile set changes).
- Stage 1 tiles: `PLATFORM_TEX_PARKA`, `PLATFORM_TEX_TROUSER`,
  `PLATFORM_TEX_PACK`, `PLATFORM_TEX_GOLEM` (16×16 each) plus all existing 11
  textures unchanged.
- Stage 2 tiles: `PLATFORM_TEX_BARK`, `PLATFORM_TEX_PINE`, `PLATFORM_TEX_ASH`
  (16×16), `PLATFORM_TEX_FLAME`, `PLATFORM_TEX_SMOKE` (32×32).
- Final catalog: `PLATFORM_TEX_COUNT == 20`; total static texture bytes
  `67,648` (`52,288 existing + 7*1,024 + 2*4,096`).
- `PLATFORM_TEX_FLAME` has a jagged alpha silhouette and transparent border;
  `PLATFORM_TEX_SMOKE` has a non-square soft alpha falloff and transparent
  border.
- `platform_textures_init()` validates every array length and falls back to
  flat rendering on any mismatch.

---

## 5. Wii Builds

```sh
make all                 # shipping build -> build/nightfire_wii.dol
make capture             # standard deterministic capture build
make capture-showcase    # Stage 1/2 diagnostic camera build
```

Expected outputs:

- `build/nightfire_wii.dol` — shipping; **no** capture/showcase code.
- `build-capture/nightfire_wii_capture.dol` — `-DNF_CAPTURE`, existing
  scripted timeline and one fixed tick per rendered frame unchanged.
- `build-showcase/nightfire_wii_showcase.dol` — `-DNF_CAPTURE` plus
  `-DNF_CAPTURE_SHOWCASE`; same timeline/input, presentation-only camera
  windows for close-up hero/enemy/campfire turnarounds. Not shipped.

Stage 1 only requires `make all` and a showcase build that can frame the hero
and an alive enemy; `make capture` must stay green at every stage.

---

## 6. Stage 1 Validation — Hero and Enemy

Perform these checks and record results in `evidence.md` before beginning
Stage 2 acceptance. Stage 1 is accepted independently even if Stage 2 work
has not started.

### 6.1 Hero checklist (SC-038 / US1)

Capture close-up turnarounds (front, 3/4, side, back) around the player via
`capture-showcase` plus a normal `capture` gameplay chase frame. Verify:

- [ ] Stocky low-poly woodsman silhouette reads at gameplay distance.
- [ ] Cap crown + forward brim visible from front/side.
- [ ] Layered orange parka with collar; sleeves/gloves distinct.
- [ ] Olive trousers with knee/boot separation; dark boots.
- [ ] Backpack + horizontal bedroll visible from side/back.
- [ ] Face/nose cue gives clear facing without HUD.
- [ ] Right-hand lantern body + warm core glow visible; world anchor matches
      `GX_LIGHT1` and additive glow (no drift while moving/turning).
- [ ] Lantern light is strictly dimmer than the lit campfire in every frame,
      and absent on mode-select (no player).
- [ ] Wood bundle hidden at 0 carried; 1–4 visible sticks grow monotonically
      with carried wood up to the carry limit; updates after pickup/stoke;
      resets on restart/new session.
- [ ] No changes to movement, collision, carry rules, controls, or HUD.

### 6.2 Enemy checklist (SC-039 / US2)

Capture close-up turnarounds of one alive enemy (front, 3/4, side, back) plus
gameplay frames with multiple enemies inside and outside the firelight.

- [ ] Faceted rock-golem: distinct head/brow, torso, shoulders, arms, legs,
      and back plates; not a two-box silhouette.
- [ ] Deterministic per-slot variation (scale/asymmetry/plates) does not
      change species readability.
- [ ] Body and two ember eyes face the player consistently.
- [ ] Every alive enemy draws a discernible dark silhouette and ember eyes
      regardless of light radius.
- [ ] Destroyed enemy leaves zero body/eye/glow remnants on the next frame.
- [ ] Spawns/counts/movement/harassment/contact/enemy determinism unchanged.

### 6.3 Stage 1 regression gate

- [ ] `env -u DEVKITPPC -u DEVKITPRO make test` green.
- [ ] `make check-boundary` reports PASS (3/3).
- [ ] `make all`, `make capture`, `make capture-showcase` build cleanly.
- [ ] Determinism check on Stage 1 captures (see §8).
- [ ] `assets/visual/CREDITS.md` updated for Stage 1 textures/geometry.
- [ ] Stage 1 captures and results recorded in `evidence.md`; only then mark
      Stage 1 accepted and begin Stage 2 acceptance.

Stage 1 is **not** blocked by campfire/environment/smoke changes.

---

## 7. Stage 2 Validation — Campfire, Environment, Lighting

### 7.1 Required captures (FR-078 / SC-041..043)

Use `make capture` for the standard frames and `make capture-showcase` for
close-ups. Save under `specs/008-reference-art-upgrade/captures/` with a
stage prefix (e.g. `s1_*`, `s2_*`). Record actual observed frame numbers in
`evidence.md` if Dolphin frame-dump numbering differs from nominal ticks, as
happened in M7.

| Capture | Build | What to verify |
|---------|-------|----------------|
| Hero turnaround (front/3/4/side/back) | showcase | Cap, parka/collar, trousers/boots, pack/bedroll, wood bundle, lantern body/glow |
| Enemy turnaround (front/3/4/side/back) | showcase | Rock-golem masses, variation, ember eyes, player-facing |
| Gameplay chase (with wood/enemies) | capture | Hero, pickups, enemies inside/outside light, HUD readable, warm center/cool edges |
| Campfire close-up (menu orbit or showcase) | showcase/capture | Faceted stone ring, crossed chunky logs, ash/coal, multi-layer angular flame, embers, smoke, warm halo |
| Mode select diorama | capture | Complete forest perimeter + campfire backdrop behind three mode cards; no player/enemy/lantern light |
| Pause | capture | Frozen scene/camera/smoke/embers with dim overlay, `PAUSED`, four items |
| Game over | capture | Frozen near-zero fire coherent with `GAME OVER`, time/mode/best, two items |
| Low-fuel gameplay | capture | Flames/glow/embers/smoke shrink/dim with fuel; fire remains brightest when lit |
| Fallback diagnostic | forced-fallback build | Flat-colour scene + primitive HUD remains playable, no crash/garbage |

### 7.2 Campfire and environment checklist

- [ ] Irregular faceted boulder ring (10–12) around radius ~1.1, varied
      heights/yaws/tones.
- [ ] 4–5 chunky tapered crossed logs with bark, charred ends, and coal faces.
- [ ] Low faceted ash bed.
- [ ] Layered angular flame cutouts (orange/amber/core) + ember billboards +
      additive halo; flicker derived from `anim_tick`.
- [ ] Separate alpha smoke pass visible above the flame, occluded by world
      geometry, not washing out HUD.
- [ ] Flames/glow/embers/smoke respond to read-only fuel-driven
      `gc->campfire_light`; game-over fire stays coherent.
- [ ] Dense pine perimeter on all sides; faceted boulders, fallen logs, grass
      tufts, bushes, mushrooms, lantern posts (cap 4).
- [ ] Playable center/lanes open; decor keeps out of fire keep-out radius 6.0,
      active props (2.5 clearance), and respects min spacing 1.6.
- [ ] Same seed → identical layout; different seed → deterministic variation.
- [ ] Decor/campfire never affect collision, spawns, fuel, scoring, controls,
      or `CoreRng`.

### 7.3 Lighting and atmosphere checklist

- [ ] Warm orange/amber firelit pool; surrounding objects/forest fall into
      deep cool blue-black.
- [ ] Faceted planes show distinct highlight/shadow values.
- [ ] Two hardware lights only (`GX_LIGHT0` campfire, `GX_LIGHT1` lantern);
      no shadows/AO/bloom/volumetric effects required.
- [ ] Lantern local pool visible while away from fire and strictly subordinate
      to the lit campfire; menu lantern light off.
- [ ] Fog, vignette, smoke, embers, glow deepen the mood without obscuring HUD,
      pickups, hero, or active enemies.
- [ ] Pause/game-over frozen; menu orbit readable and clip-free.
- [ ] Hero, pickups, enemies, and HUD remain readable across menu, playing,
      paused, game-over, and low-fuel states.
- [ ] 4:3 layout and pixel UI unchanged.

---

## 8. Determinism Check

1. Run the same build (`capture` or `capture-showcase`) twice from a cold boot
   with the same Dolphin version/backend/resolution.
2. Dump the same frames both times.
3. Compare with `shasum` or an image diff; overlapping frames must be
   byte-identical (zero pixel diff).
4. Verify pause frames at two different times within the pause window are
   identical (scene/camera/smoke/embers frozen).
5. Verify game-over frames remain frozen.
6. Repeat capture with a different `world_seed` only via a diagnostic seed
   override if needed to confirm decor changes deterministically while EGM
   gameplay state is unaffected.

If frames differ: check for wall-clock reads, uninitialized locals, `CoreRng`
use in presentation, non-`anim_tick` animation, or real input leaking into the
capture build.

---

## 9. Performance Check (60 Hz target)

1. Run the maximum-entity 60-second gameplay session in Dolphin with OSD
   enabled (14–16 enemies, max active props, max sparks, 144 decor, smoke +
   add-on passes, max fuel then declining).
2. Record Dolphin version, backend, resolution, and frame-rate samples.
3. Confirm sustained 60 Hz / 100% speed with no repeated frame drops.
4. Record results in `evidence.md`.

If frame pressure appears, degrade **presentation only** in this order (never
gameplay entities or alive-enemy drawing):

1. Decor count `144 → 112 → 88` (keep the pine ring where possible).
2. Ground grid `16×16 → 12×12`.
3. Ember count `24 → 12`.
4. Smoke count `10 → 6`.
5. Secondary glow layer.

Re-run determinism and readability captures after any degradation.

---

## 10. Fallback Check

Verify the existing flat fallback path is intact when textured resources are
unavailable (for example a temporary diagnostic build with texture init forced
to fail, as used in M7):

- [ ] Flat-colour ground/player/enemies/props/campfire/HUD render without
      crash, garbage, or uninitialized reads.
- [ ] Game remains playable through menu → gameplay → pause → game-over.
- [ ] No M8 textured call is invoked when `textures_ok == false`.

---

## 11. Real-Wii Sign-Off (manual, if available)

1. Copy `build/nightfire_wii.dol` to the SD card and boot via the Homebrew
   Channel.
2. Verify Stage 1 and Stage 2 checklists with Wiimote + Nunchuk.
3. Confirm D-pad/Nunchuk menu navigation, pause with `+`/`Home`, dash with
   `B`/`Z`, and stoke with `A` behave as before.
4. Check TV gamma/contrast: warm center, cool deep edges, legible cream text.
5. Record TV model, video mode (480i/480p), and any gamma adjustments.

If no real Wii is available, mark this sign-off **pending** in `evidence.md`;
do not claim hardware acceptance.

---

## 12. Evidence Record

Create `specs/008-reference-art-upgrade/evidence.md` after implementation,
covering:

- Branch/commit(s) for Stage 1 and Stage 2 (separately committable).
- Host test commands/results and boundary guard output.
- `make textures` determinism check and new texture byte counts.
- Wii build outputs and hashes (`all`, `capture`, `capture-showcase`).
- Capture table: file name, build, frame/tick number, what it verifies.
- Determinism comparison results (hashes / pixel diff).
- Performance session details and OSD samples.
- Fallback verification method/results.
- Provenance/credits update confirmation.
- Real-Wii sign-off status (pass or **pending**).
- Explicit statement that Stage 1 was accepted before Stage 2 acceptance.

---

## 13. Troubleshooting

| Symptom | Likely cause | Fix |
|---------|--------------|-----|
| Black screen / missing new geometry | Texture init failed or new array size mismatch | Check `platform_textures_init()` validation and `platform_textures_data.h` sizes; verify flat fallback runs. |
| Garbled / flickering 3D | Vertex format desync (`POS/NRM/CLR0/TEX0`) in new mesh emitter | Emit in the exact M7 vertex order; use `GX_Begin`/`GX_End` consistently per primitive/pass. |
| Mesh faces invisible from some angles | Culling or winding mismatch | Keep culling disabled; use flat normals consistent with winding. |
| Lighting looks flat | Missing per-face normals/shade or normals not normalized | Recompute flat face normals and apply deterministic per-face shade; check two-light setup intact. |
| Hero lamp/glow/light misaligned | Duplicated lamp anchor math | Use `platform_models_player_lamp_world()` for mesh, glow, and `GX_LIGHT1`. |
| Lantern brighter than campfire | Lantern clamp bypassed or menu case not zeroed | Re-apply M7 subordination clamp; zero lantern on menu. |
| Enemy eyes missing in darkness | Eyes positioned via body transform drift or culled | Use shared player-facing vector; draw additive eyes for every alive enemy regardless of light. |
| Destroyed enemy remnant | Opaque/eye draw not gated on `alive` | Skip opaque and additive geometry for `!alive` slots. |
| Wood bundle doesn't update | Bundle count cached instead of read each frame | Derive from `gc->carried_count` via `visual_bundle_sticks()` every frame. |
| Smoke covers HUD | Smoke pass after 2D or additive sorted incorrectly | Draw passes in order: opaque → smoke → additive → 2D UI. |
| Smoke glows orange | Drawn in additive pass | Draw smoke in alpha-blended pass (`SRCALPHA`/`INVSRCALPHA`), depth write off. |
| Decor overlaps props/campfire | Layout extension skipped clearance rules | Re-check `DECOR_PROP_CLEARANCE`, keep-out radius, spacing, bounds. |
| Trees block gameplay center | Inner band rules broken | Restrict inner band to grass/mushroom/low rock only; keep pines in outer ring. |
| HUD fogged | Fog not disabled before 2D | `GX_SetFog(GX_FOG_NONE, ...)` after 3D passes. |
| Pause animates | `anim_tick` advancing on paused/game-over | Only advance `anim_tick` on menu/playing, as M7. |
| Frame drops | Too many faceted primitives or overdraw | Apply presentation degradation order in §9. |
| Captures differ | Wall-clock/`CoreRng`/uninitialized data/real input | Use capture build; audit hash salts, locals, and animation source. |
| `make check-boundary` fails | Heap call or hardware header added | Remove heap/dynamic mesh paths; keep geometry static/fixed-count. |
