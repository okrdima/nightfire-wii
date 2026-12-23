# M7 Evidence — Emberlight Low-Poly Visual Identity Pass

- **Date:** 2026-12-23
- **Host:** macOS 27.3 (26C62), arm64; Apple clang 21.0.0 (clang-2100.5.3.3)
- **devkitPPC:** 16.2.0 (`powerpc-eabi-gcc`), `/opt/devkitpro`
- **Dolphin:** Dolphin 2609b, Qt, Metal backend, JITARM64 SC, HLE audio;
  frame-dump PNGs produced at 824×480 by the CLI with a fresh temporary user
  directory (`-u`, `-b -e`, `-C Dolphin.Movie.DumpFrames=True`,
  `-C Dolphin.Movie.DumpFramesSilent=True`, `-C Dolphin.Core.EmulationSpeed=0.0`)
- **Host tests:** 171 tests, 0 failed, 0 assertion failures
  (`env -u DEVKITPPC -u DEVKITPRO make test`)
- **Boundary:** PASS (3/3 guards) (`make check-boundary`)
- **Wii build:** `build/nightfire_wii.dol`
  sha256 `aad005027f4ec6070bc2e9e4968b313976e75e0161807e0471954a69a33e01a5`
- **Capture build:** `build-capture/nightfire_wii_capture.dol`
  sha256 `a261a6a615a9f6530c439c00e28911fd8f38db87dbd17dcebc6610d6368edd29`
- **Debug build:** `build-debug/nightfire_wii_debug.dol`
  sha256 `ecdc9519024ea60f13304d5f2577bc5e89956fc5f06892061a32716efaa9e273`

## Captures

All paths are under `specs/007-visual-identity-pass/captures/`.

| # | Capture | Dolphin frame | What it shows | sha256 |
|---|---------|---------------|---------------|--------|
| 1 | `01_mode_select_frame020.png` | 20 | Mode select over campfire diorama: pixel title, `SELECT MODE`, three mode cards with descriptions and best times, orange Survival highlight, hint; no session entities/HUD | `9ac70fdb89e754f265a16f7501fc591c5c863362913b517fc308856a43b04ef9` |
| 2 | `02_campfire_closeup_frame060.png` | 60 | Hero campfire at gameplay start: stone ring, crossed logs, layered additive flame, embers, radial glow (no square boundary), warm fire-lit center, cool unlit edges | `e6fb3fbcf6a22360d5fbd10b9c174a1556e69deb641523a4f00506efd2cdcac0` |
| 3 | `03_gameplay_chase_frame300.png` | 300 | Chase camera, pixel-textured ground/decor/props, player silhouette, enemy ember eyes, HUD (fuel bar/text, timer, best, carried) | `0c4fb73de4db92d3af50c2661c4a9683bb2b7f3efd1c1cde963c97467dc3c7ca` |
| 4 | `04_pause_frame530.png` | 530 | Frozen scene + dim overlay, `PAUSED`, four items (Resume, Restart, Change Mode, Exit), orange Resume highlight | `3247daef10feb1132f8e7997f03424588ec0167ae58d0edb973dc375135931ad` |
| 5 | `05_game_over_frame2484.png` | 2484 | Frozen scene + dim overlay, `GAME OVER`, TIME `00:46`, MODE `SURVIVAL`, `Best: 00:46`, `NEW RECORD!`, two items (Retry, Change Mode) | `65af29b84741c12ddac4ca30cfaa3964921b2ff5cd7dd9a87e721f0afdfec9b7` |
| supp. | `06_fallback_gameplay_frame100.png` | 100 | Forced fallback diagnostic build: flat palette 3D scene, primitive fuel bar, no crash/garbage | `9b2f2b3cb7b88e67edc19e3a486ddafc8cd0fedd13ae1eda9a6a20530f14ef65` |
| supp. | `07_compass_diagnostic_frame150.png` | 150 | Compass diagnostic build: orange compass triangle bottom-center pointing toward the campfire | `ccaebd993fdaf9644522a44c5dde07b391a14287efab0bacb167210d206172fb` |
| perf | `08_perf_osd_gameplay_realtime.png` | n/a | Real-time OSD screenshot, gameplay (session 00:13, fuel 82/100): Speed 100% (Max 740%), FPS 32.53, VPS 59.94 | `17a19d2ee2b44b44d8fb6010ed721df71c28fa2aa4843b6672b1c9ace4b71856` |
| perf | `09_perf_osd_gameover_realtime.png` | n/a | Real-time OSD screenshot, game over: Speed 100% (Max 593%), FPS 44.96, VPS 59.94 | `559b2beec73be2de3f92e3543e310f9d061bf8fb5bed6661a1758ac73fc492f5` |

Notes on frame numbering and capture timeline:

- Dolphin's frame-dump index is **not** the sim-tick index under uncapped
  emulation (it is deterministic run-to-run, but not 1:1 with ticks). Observed
  on this build/config: mode select ~frames 2–22; gameplay starts frame 23;
  pause is the frozen window **frames 506–547** (all identical); resume frame
  548; game over starts at **frame 2484** (session time `00:46`; fuel drains
  without stoking in Survival) and is frozen through the end of the run
  (frames 2484–5795 identical). Frame **3610** is byte-identical to frame 2484
  (`cmp` clean), so the quickstart's nominal game-over frame 3610 is also
  covered.
- The quickstart's nominal pause frame 620 falls after the actual pause window
  in this dump numbering; capture 4 uses the actual pause frame 530.
- Capture 5 (`2484`) is the first game-over frame; session time `00:46`
  explains why game over arrives before the nominal tick 3600 in the input
  script comment. The script's post-3600 no-input interval is still stable.
- The scripted circular walk has radius `player_speed / (phase_step * 60) =
  8.49` world units, only 0.49 beyond the shipping compass near radius 8.0
  (intensity ≈ 5%), so the shipping compass is effectively hidden in the
  scripted captures. The ship constants stay at 8.0/18.0; the compass drawing
  path was verified with a temporary diagnostic build overriding only the
  thresholds to 2.0/6.0 (capture 07), then reverted byte-identically. Compass
  logic/ramp is covered by `tests/test_m7_visual_identity.c`.
- Capture 6 uses a temporary diagnostic build that forces
  `textures_ok/ui_ok = false` in `platform_render_init()` to exercise the
  contract §8 fallback; the renderer source was restored byte-identically
  afterwards.
- Capture 2 uses the gameplay-start chase framing near the campfire as the
  dedicated campfire close-up (the mode-select menu panel covers the fire
  behind its translucent panel at frame 20).
- Captures 08/09 are real-time screen captures of the running emulator window
  (full-screen `screencapture` + crop, 1280×1016 at 2× Retina), not frame
  dumps, so they have no Dolphin frame number. They exist to document the
  performance-check OSD readings below.

## Determinism

Two cold-boot runs of `nightfire_wii_capture.dol` (same Dolphin version,
config, and fresh user dirs) were compared at overlapping frame numbers:

- Frames 2, 20, 29, 30, 60, 100, 300, 400, 506, 530, 547, 548, 600, 700,
  1000, 1500, 2000, 2073: **all byte-identical** (md5 match between runs).
  Examples: frame 20 `0407c791d8b4056d3507af2e3e5bd80c`; frame 60
  `a48a4b67605f3b0d4a21b70d3949a16d`; frame 300
  `ab0fe87b4fdaeb20afe4b93cd9737f67`.
- Pause window frames 506–547 are all identical in both runs:
  md5 `c4bd62a8fb737f3aaeb6735d14a9c1af` (scene + camera frozen).
- Game-over frames 2484–5795 are all identical:
  md5 `23357db9f432b083bf8ff1afaca3dec2`; frame 3610 equals frame 2484.

Result: **identical** (flame/ember/flicker/orbit/camera deterministic).

## Performance

Real-time Dolphin OSD readings (Speed / FPS / VPS) from the capture build
running its scripted gameplay timeline at real emulation speed. **These are
not a controlled benchmark:** the host display session is shared with normal
desktop activity, the emulator window repeatedly lost focus during the
agent's screen-automation setup, and the FPS counter averages over the whole
run (background periods pollute it). The readings document that the emulator
holds full emulation speed with the M7 renderer loaded; they are not a claim
of a locked 60 FPS on this host.

| Sample | State | Speed | FPS | VPS | Screenshot |
|--------|-------|-------|-----|-----|------------|
| A | gameplay, window mostly in background | 100% (Max 851%) | 29.97 | 59.94 | — |
| B | gameplay (session 00:13), window foregrounded | 100% (Max 740%) | 32.53 | 59.94 | `08_perf_osd_gameplay_realtime.png` |
| C | game over, window foregrounded | 100% (Max 593%) | 44.96 | 59.94 | `09_perf_osd_gameover_realtime.png` |
| D | game over, separate run | 100% | 44.88 | 59.94 | — |

- Key result: **Speed 100% and VPS 59.94 sustained in every sample** — the
  emulated Wii timing never stalls and the renderer never throttles
  emulation; Speed peaks above 100% only while the window is backgrounded
  (Dolphin uncaps when not vsync-bound to the foreground display).
- FPS varies 30–45 with window focus and host load; the capture build renders
  one fixed simulation tick per displayed frame, so its FPS tracks the host
  compositor rather than game logic. No repeated frame drops or stalls were
  observed in any sample.
- Backend: Metal, JITARM64 SC, HLE audio; Dolphin 2609b, Apple silicon,
  macOS 27.3. OSD enabled via user-directory config (`GFX.ini [Settings]
  ShowFPS/ShowVPS/ShowSpeed/ShowSpeedColors = True`).
- The shipping `nightfire_wii.dol` runs the same renderer path plus the real
  WPAD input loop; its performance on real hardware is pending the Wii
  sign-off (see Real Wii below).

## Real Wii

- **Pending** — no physical Wii/Nunchuk available on this host. Manual
  sign-off per quickstart §7 remains open; do not claim hardware sign-off.

## Known issues / notes

- The shipping compass is only ~5% intensity at the capture script's maximum
  distance (8.49 vs near 8.0), so it is not visible in the five shipping
  captures; verified via host tests + diagnostic capture 07.
- Real-Wii hardware check pending (also still pending from M4/M6).
- `make textures` now links `src/core/pixel_font.c` into the host baker (the
  baker resolves `pixel_font_glyph` for the font atlas); `build-capture/` is
  ignored and untracked.
