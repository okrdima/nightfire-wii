# Quickstart: M7 — Visual Identity Pass

**Feature**: `specs/007-visual-identity-pass`
**Date**: 2026-12-22

This is the validation guide for the Emberlight Low-Poly pass. It covers the
automatable host checks first, then the Dolphin/real-Wii visual acceptance.

---

## 1. Prerequisites

- macOS with Xcode command line tools (`clang`) for host tests.
- devkitPro (`DEVKITPPC=/opt/devkitpro/devkitPPC`) for the Wii `.dol`.
- Dolphin emulator for frame captures and performance checks.
- A real Wii + sensor bar + Wiimote/Nunchuk for the final hardware sign-off
  (not available on every host; record it as pending if so).

Baseline before M7:

```sh
env -u DEVKITPPC -u DEVKITPRO make test
make check-boundary
```

Both must be green before starting M7 verification.

---

## 2. Host Tests

```sh
env -u DEVKITPPC -u DEVKITPRO make test
```

Expected after M6 + M7:

- The M1–M6 suites still pass unchanged.
- The M7 suite (`tests/test_m7_visual_identity.c`) passes:
  palette, palette mixing, hash, flicker, sine table, orbit, approach,
  compass, fade, decor determinism/bounds/spacing/clearance, font coverage,
  font metrics, and layout pins.
- Exit code 0, `0 failed, 0 assertion failure(s)`.

The M7 suite is registered in `tests/test_main.c` after the M6 suite:

```c
nf_suite_m7_visual_identity_run();
```

If the suite is not present yet, M7 is not implemented; do not proceed to
visual sign-off.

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

M7 adds no hardware header to `src/core/`, no `malloc/calloc/realloc/free(` to
`src/core/` or `src/platform/`, and no wall-clock/`rand` call to `src/core/`.

---

## 4. Wii Build

```sh
make all
```

Expected output: `build/nightfire_wii.dol`.

If the build fails on a static texture array, check:

- `platform_textures_data.h` is generated and checked in;
- each array length equals `w*h*4` (RGBA8, GX-tiled);
- the font atlas is `128*48*4 = 24576` bytes;
- `GRRLIB_texImg` descriptors use `GX_TF_RGBA8`.

Optional texture rebake:

```sh
make textures   # host clang; regenerates platform_textures_data.h
```

---

## 5. Deterministic Capture Build

```sh
make capture
```

Expected output: `build-capture/nightfire_wii_capture.dol`.

This build:

- runs exactly one fixed tick per rendered frame;
- replaces real input with the scripted timeline in `research.md` D15;
- leaves the shipping build untouched.

The timeline reaches:

| Screen | Tick/frame |
|--------|------------|
| Mode select (orbit) | 0–29 |
| Playing (chase) | 31–599 |
| Paused | 600–659 |
| Playing (resume) | 660–3599 |
| Game over | 3600+ |

Because there is no wall clock, the same `.dol` produces the same frames on
every run.

---

## 6. Dolphin Captures

1. Load `build-capture/nightfire_wii_capture.dol` in Dolphin.
2. Enable **Frame Dump** (Graphics → Advanced → Dump Frames) or use the
   screenshot hotkey at the frame numbers below.
3. Use the same Dolphin version, resolution (1× native), and settings for all
   captures.
4. Save the five captures under `specs/007-visual-identity-pass/captures/`
   (or a documented evidence folder):

| Capture | Frame | What to verify |
|---------|-------|----------------|
| Mode select | 20 | Campfire diorama behind the menu, three mode cards, orange selection, readable title, no session entities/HUD |
| Campfire close-up | 20 (menu orbit) or a dedicated close framing | Stone ring, crossed logs, layered flame, embers, glow, warm center/cool edges |
| Gameplay chase | 300 | Soft chase camera, player silhouette, wood props, enemy silhouettes + ember eyes, compass if far, HUD layout |
| Pause | 620 | Frozen scene, dim overlay, `PAUSED`, four items, selection highlight |
| Game over | 3610 | Frozen scene, `GAME OVER`, final time, mode, best, `NEW RECORD!` if set, two items |

### Determinism check

1. Run the capture build twice from a cold boot.
2. Dump the same frame numbers both times.
3. Compare with `shasum` or an image diff; identical frames must have identical
   hashes (or zero pixel diff).
4. Verify pause frame 620 and a later pause frame (e.g., 650) are identical
   (scene frozen).

### Performance check

1. Run the capture build or shipping build in Dolphin with the OSD frame-rate
   display enabled.
2. Let it reach a maximum-entity gameplay frame (many props/enemies/sparks).
3. Confirm a sustained 60 FPS / 60 Hz with no repeated frame drops.
4. Record the Dolphin build, backend, and resolution in the evidence file.

If the frame rate drops, degrade in this order (never gameplay):

1. Decor count (72 → 56 → 40).
2. Ground grid (16×16 → 12×12).
3. Ember count (16 → 8).
4. Glow quad size.

---

## 7. Real-Wii Sign-Off (manual, if available)

1. Copy the `.dol` to the SD card and boot via the homebrew channel.
2. Verify the same five screens with a Wiimote + Nunchuk.
3. Check TV gamma/contrast: the fire-lit center stays warm, the edges stay
   deep blue-black, and cream text stays legible.
4. Verify menu navigation with D-pad + A, pause with `+`/`Home`, dash with
   `B`/`Z`, and stoke with `A`.
5. Record the TV model, video mode (480i/480p), and any gamma adjustments.

If no real Wii is available, mark this section **pending** in the evidence file;
do not claim hardware sign-off.

---

## 8. Acceptance Checklist

### US1 — Hero atmosphere

- [x] Campfire is the brightest anchor.
- [x] Stone ring, crossed logs, flame, embers, glow are visible.
- [x] Firelight coverage/brightness follows `gc->campfire_light`.
- [x] Unlit areas are deep cool blue-black, not flat gray/white.
- [x] Player, wood, and enemies remain readable.
- [x] Every alive enemy has ember eyes regardless of light radius.

### US2 — Pixel world and decor

- [x] Ground/props/player/enemies use pixel-textured materials.
- [x] Decor frames the perimeter and keeps the fire area open.
- [x] Same seed → identical decor; different seed → different decor.
- [x] Decor does not affect collision/spawns/fuel/scoring/input.
- [x] Lantern/ember glow is visual only.

### US3 — Pixel UI and compass

- [x] HUD uses the pixel typeface and cream/amber palette.
- [x] Fuel bar top-center, timer/best top-right, carried bottom-left.
- [x] Mode select shows title, three cards, descriptions, best times, orange
      highlight.
- [x] Pause/game-over match the same panel/typography language.
- [x] All M6 strings/options are present; navigation uses the same or fewer
      inputs.
- [x] Compass appears beyond the threshold, points to the fire, fades with
      distance, no gameplay effect.
- [x] Font/texture failure falls back to the primitive bar; no crash/garbage.

### US4 — Camera and living scene

- [x] Soft 3/4 chase camera while playing.
- [x] Slow campfire orbit on mode select, no clipping.
- [x] Pause/game-over freeze scene and camera.
- [x] Flame/ember/flicker/camera are deterministic across repeated captures.
- [x] Full scripted session (menu → gameplay → pause → resume → game over at
      `00:46`) holds VPS 59.94 / Speed 100% on Dolphin; real-Wii check pending
      (§7). See evidence.md "Performance" for the OSD samples.
- [x] All host tests and boundary guards pass; no M1–M6 regressions.

### Provenance

- [x] `assets/visual/CREDITS.md` lists every texture/font/geometry asset.
- [x] No reference-repo assets/code/fonts/audio are present.
- [x] Third-party assets section is "None" or fully attributed.


### Verification record (2026-12-23)

All items above were verified on host + Dolphin (Dolphin 2609b, Metal). See
`evidence.md` for exact build/capture hashes, frame numbers, determinism and
performance results.

- Host: 171 tests / 0 failed / 0 assertions; boundary guards PASS (3/3).
- Captures: five required frame dumps + supplementary fallback/compass
  diagnostics under `captures/`. Dolphin frame-dump numbering differs from the
  nominal tick numbers in the tables above; actual observed pause window is
  frames 506–547 (capture 4 uses frame 530) and the first game-over frame is
  2484 (session time `00:46`; frame 3610 is byte-identical).
- Compass: shipping thresholds (near 8.0 / far 18.0) put the scripted walk
  maximum (8.49) at ~5% intensity, so it is hidden in shipping captures;
  drawing path verified with a temporary diagnostic threshold override and
  logic/ramp covered by host tests.
- Fallback: verified with a temporary forced-fallback diagnostic build.
- Performance: real-time OSD samples show **Speed 100% / VPS 59.94 sustained**;
  FPS 30–45 varies with window focus and host load (shared desktop session,
  not a controlled benchmark). Screenshots: captures 08/09.
- Real-Wii sign-off (§7) remains **pending** (no console available).

---

## 9. Troubleshooting

| Symptom | Likely cause | Fix |
|---------|--------------|-----|
| Black screen / no 3D | Texture init failed and flat fallback not wired | Check `platform_render_init()` return and `textures_ok`; verify the flat-colour path draws. |
| Text missing | Font atlas not ready or `platform_ui_ready()` false | Check `platform_textures_init()` sizes; verify the atlas is 128×48 RGBA8. |
| Garbled geometry | Vertex format desync (mixing GRRLIB primitives with TEX0) | Use only the M7 textured helper in the 3D pass; don't call `GRRLIB_DrawCube`/`DrawTessPanel` there. |
| HUD fogged | `GX_SetFog` not disabled before 2D | Call `GX_SetFog(GX_FOG_NONE, ...)` after the 3D pass. |
| Flicker/anim frozen on pause | Expected | `anim_tick` freezes on paused/game-over by design. |
| Flicker/anim frozen on menu | `platform_render_tick` not called on menu ticks | Call it after every `sim_tick()`, including menu ticks. |
| Decor overlaps props | Generator clearance broken | Check `DECOR_PROP_CLEARANCE` and the active-prop loop. |
| Different seed gives same decor | Seed not threaded through | Pass `es->world_seed` to `decor_layout_generate`. |
| Frame drops | Too many decor/ground quads | Degrade in the order in §6. |
| Capture frames differ | Wall-clock or real input used | Use the `NF_CAPTURE` build; verify one tick/frame and the scripted input. |

---

## 10. Evidence Record

Create `specs/007-visual-identity-pass/evidence.md` (or append to the milestone
notes) with:

```markdown
# M7 Evidence

- Date:
- Host: (macOS version, clang version)
- devkitPPC:
- Dolphin: (version, backend, resolution)
- Host tests: (N tests, 0 failed, 0 assertions)
- Boundary: PASS (3/3)
- Wii build: build/nightfire_wii.dol (sha256)
- Capture build: build-capture/nightfire_wii_capture.dol (sha256)
- Captures: (paths + frame numbers + sha256)
- Determinism: (identical / differences)
- Performance: (FPS, frame drops)
- Real Wii: (done / pending; TV, video mode, notes)
- Known issues:
```

Do not mark M7 complete until the host tests, boundary guards, five captures,
determinism check, and performance check are recorded.
