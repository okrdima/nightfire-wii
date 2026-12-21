# Progress

- **Goal:** M4 audio upgrade on `master`: replace procedural cue waveforms with real CC0 recordings (fire crackle, night ambience beds + pickup/stoke/hiss/fire-out cues) baked offline from WAV into const `.rodata` arrays; docs, CREDITS, commit.
- **Updated:** 2026-12-21
- **Status:** complete (pipeline verified; CREDITS.md finalized on owner's CC0 confirmation; committed on `master`)
- **Branch / Commit:** master; M4 shipped @ `2852bf8`; audio upgrade = follow-up commit (see git log)

## Plan & State
- [x] Plan artifacts: `specs/004-shadows-audio/{plan,research,data-model,quickstart,tasks}.md` + `contracts/{core-api,platform-interface}.md`; `.specify/feature.json` -> 004
- [x] Core: `audio_events.h`, `flashlight.h/.c`, `enemy.h/.c`, `audio.h/.c`; M4 fields/defaults in `balance_config.h`, `elephant_state.h/.c`, `goldfish_ctx.h`; `sim.c/h` wiring; pickup/stoke events in `wood_gathering.c`
- [x] Platform: `platform_audio.h/.c` (6 aesnd voices, `g_audio_ok` gating, seq-reset), enemy silhouettes in `platform_render.h/.c`, audio lifecycle in `main.c` (init after save-load, update per tick, shutdown on exit)
- [x] Host tests: `tests/test_m4_shadows_audio.c` (22) + pins in `test_main.c`/`test_egm_state.c` -> 124 passed / 0 failed
- [x] Dolphin regression unblocked via agreed workaround: waveforms precomputed offline into const `.rodata` arrays (`src/platform/platform_audio_pcm.h`); runtime PCM stores eliminated
- [x] `src/platform/main.c` wiring verified (init/update/shutdown lifecycle clean vs baseline)
- [x] Docs updated: quickstart test count 17 -> 22 + `make pcm` note; this file
- [x] Final gate: `env -u DEVKITPPC -u DEVKITPRO make test` -> 124/0/0; `make check-boundary` -> PASS 3/3; `make clean && make all` -> 0 warnings
- [x] Temp worktree `/private/tmp/nf_m3_baseline` removed; M4 committed on `master`

## Audio upgrade (post-M4, in progress)
- [x] 6 CC0 recordings downloaded from freesound by user into `assets/audio/incoming/` (35 MB originals, gitignored)
- [x] Analysis: no clipping; trim windows measured (fire 8 s @ 37.0 s, amb 16 s @ 5.5 s, stoke 3.2 s, hiss 2.0 s, fire_out 0.99 s, pickup 0.036 s)
- [x] DSP: Python trim + stereo->mono + peak-normalize -3 dBFS (24-bit intermediates, `build/audio_staging/manifest.json`) -> `afconvert` 32 kHz/16-bit/mono -> checked-in `assets/audio/*.wav` (~1.9 MB)
- [x] `tools/wav2c.c` written: RIFF parse/validate, raised-cosine edge fades (10 ms beds / 1 ms cues), emits the identical `g_pcm_*` + `NF_PCM_*_SAMPLES` interface; `tools/gen_pcm.c` deleted
- [x] Makefile `pcm` target rewired to wav2c + `assets/audio/`; `.gitignore` += `.DS_Store`, `assets/audio/incoming/`
- [x] Regenerated header deterministic (sha256 `695e057a…` stable across runs); fades verified at array edges
- [x] Gate: host 124/0/0, boundary 3/3, `make clean && make all` 0 warnings
- [x] Dolphin regression PASS: frame10 = 29188 B, md5 `597e3b8a66791d39c8931f7d4c9797cc` (exact M4 signature)
- [x] `assets/audio/CREDITS.md` — finalized: all 6 confirmed CC0 by owner (no per-track URLs recorded; pickup additionally credited via embedded Roberto Mocci metadata)
- [x] Committed on `master`; .dol handed to user for Dolphin/real-Wii testing

## Key Files Touched
- `src/core/audio.c/.h`, `enemy.c/.h`, `flashlight.c/.h`, `audio_events.h` — new M4 core modules
- `src/core/balance_config.h`, `elephant_state.c/.h`, `goldfish_ctx.h`, `sim.c/.h`, `wood_gathering.c` — M4 state, defaults, wiring, events
- `src/platform/platform_audio.c/.h` — audio adapter; consumes precomputed const waveforms
- `src/platform/platform_audio_pcm.h` — GENERATED (do not edit by hand); `make pcm` bakes `assets/audio/*.wav` via `tools/wav2c.c`, byte-identical across runs (sha256 `695e057a…`)
- `tools/wav2c.c` — host-only offline WAV->const-array baker (stdio allowed here; not part of core/platform boundary); replaces deleted `tools/gen_pcm.c`
- `assets/audio/*.wav` — trimmed 32 kHz/16-bit/mono CC0 bakes (checked in); `assets/audio/incoming/` originals gitignored
- `src/platform/main.c`, `platform_render.c/.h` — audio lifecycle; dark-cube silhouettes (0x0A0A12FF, never light-culled)
- `tests/test_m4_shadows_audio.c` — 22 M4 tests (FR-022..028, SC-013/014/016)

## Verification (audio-upgrade build, on shipped .dol)
- `build/nightfire_wii.dol`: 3,477,728 bytes, sha256 `5c96851c75a7f25c256d4db58e0a93264dbd25c0f7ed84cefd4bebecf0b6deb4` (M4 procedural build was 1,593,056 B, sha256 `42ebfc97…`)
- Dolphin (DolphinQt config w/ frame dump, ~7 s): 3D scene renders with audio fully enabled; PASS signature frame10 = 29188 B, md5 `597e3b8a66791d39c8931f7d4c9797cc` — reproduced exactly with baked samples; visual check: ground plane + horizon, wood cubes in perspective, campfire glow, HUD fuel/timer/best/wood counter
- Host: 124 tests, 0 failed, 0 assertion failures; `make check-boundary` PASS 3/3; clean Wii build 0 warnings
- Baked sample counts (32 kHz): fire 256000, amb 512000, pickup 1142, stoke 102400, hiss 64000, fire_out 31579; `g_pcm_*` const `.rodata`, no `.bss` PCM, no `DCFlushRange`

## M4 rendering regression — evidence & open follow-up
- **Symptom (pre-workaround):** flat screen + HUD only, 3D never rendered (~90 frames), when runtime PCM synthesis ran. FAIL signature frame10 = 8452 B, md5 `41396188ba3dd40849ebbe3908cedf92`. Fully deterministic.
- **Causal finding (bisection):** Test B (generator present, stores sunk to scratch volatile sink, playback on) PASS vs Test C (identical generator, real stores into PCM `.bss`, playback on) FAIL — runtime stores into the PCM `.bss` region are causal. Playback/DMA, libm (`nf_sinf`/scalar-sin variants), memory layout/adjacency, heap, timing/races, and source-level buffer overflow all exonerated.
- **Workaround shipped:** precompute the waveforms offline into const `.rodata` arrays (`platform_audio_pcm.h`); stores eliminated entirely. `make pcm` regenerates byte-identically; header checked in so `make all` needs no host tool. Upgraded post-M4 from procedural synthesis to baked CC0 recordings (same interface, same constraint).
- **OPEN follow-up:** root cause of why stores into that `.bss` region break GX 3D in Dolphin is unknown. Check on real Wii hardware whether the symptom reproduces (Dolphin-only vs platform-wide). Reference ELFs/map from failing builds: `/tmp/elfs` (note: that batch was later found to be all T2_zero builds — INVALID for reuse; rebuild from history if needed). Old failing layout: `g_pcm_fire_out` @ `8017f560` … `g_pcm_fire` end `8018b720`, abutting `g_sd_ready`/`_GRR_cam`/`_GRR_view`.
- **Do not retry (dead theories):** dcbf-corruption, heap-overlap, layout-adjacency-as-trigger, timing/race, libm-sinf execution, scalar-FP, core-libm, loop-workload, float-division as triggers, playback/DMA as trigger (Test C). `-a LLE` audio backend did not help; `-a NoAudio` not accepted by this Dolphin.

## Input diagnosis — "can't move" in Dolphin (debug-HUD build)
- **Symptom:** game runs, renders, audio plays, but WASD/mouse do nothing. Dolphin's own UI still gets keys (Cmd+Q quits, Esc toggles fullscreen), so the Quartz Keyboard&Mouse → emulated-Wiimote bridge is the silent leg, not Dolphin's event loop. Input Monitoring was granted; unclear if Dolphin was fully quit/relaunched after the grant (the Quartz event tap is created at launch).
- **Diagnostic tool (this commit):** `make debug` cross-compiles `build-debug/nightfire_wii_debug.dol` — the same sources plus `-DNF_DEBUG_INPUT`, which draws a green on-screen overlay (below the normal HUD) with the raw libogc WPAD state every frame: `err/status/data_present`, expansion type (0=none, 1=nunchuk, 255=unknown), raw + center Nunchuk stick (u8 ~128 rest), the normalized move vector the core deadzone actually sees, held buttons (hex; A=0008, Home=0100), and IR valid/x/y. Platform-only, stack-only, `#ifdef`'d out of the shipping build entirely.
- **Build isolation:** the debug variant builds into `build-debug/` (separate objects) so it can never contaminate `build/` — make does not track CFLAGS changes, so mixing variants in one build dir risks stale objects. `make clean` removes both. Shipping `build/nightfire_wii.dol` stays byte-identical (`5c96851c…`).
- **Verified:** debug `.dol` = 3,479,872 B, sha256 `7421ebc6…`; Dolphin frame-dump PASS (frame10 = 33400 B, ~4 KB larger than release = the overlay text), full render not the flat 8452 B failure. Release frame-dump still PASS (frame10 = 29188 B, md5 `597e3b8a…`). Host 124/0/0, boundary 3/3, both builds 0 warnings.
- **Next step (user):** run `build-debug/nightfire_wii_debug.dol` in Dolphin, click the window, press WASD / move mouse, read the overlay. All-zero at rest despite keypresses → environment/Dolphin side (fully quit with Cmd+Q and relaunch after the Input Monitoring grant so the event tap re-attaches). Overlay values changing but player not moving → game-side (would contradict the input audit).

## Decisions & Constraints
- Struct sizes pinned: BalanceConfig 188, Enemy 16, ElephantState 1232, AudioState 32, AudioEvent 24, FlashlightCone 28, GoldfishContext 5576
- Enemy spawn band radius 20..28 vs `light_radius` 18.0; default no-input drain hits fuel 0 ~tick 2790; session end pinned at contact (`fuel <= fuel_min` within `enemy_reach_radius` 1.5)
- Frame-dump harness: copy `/tmp/nf_dolphin_user` (DumpFrames=True, DumpFramesAsImages=True) to fresh dir per run; ~90-124 frames per 7 s run; frame 1 = green boot
- Baker determinism: trim/mono/normalize done once offline in Python (baked into the checked-in WAVs); wav2c itself is deterministic fade+emit, `-ffp-contract=off`; header regenerated twice -> identical sha256
- Sample pipeline: WAVs stay pure trimmed recordings; edge fades applied only in the baker (10 ms beds for seamless loop wrap, 1 ms one-shots); MP3 rejected (runtime MAD decode risks re-triggering the `.bss`-store regression)
- Sibling worktrees `../nightfire-wii-qwen`, `../nightfire-wii-antigravity` are OFF LIMITS

## Resume Pointer
1. Read this file and `git log --oneline -3`.
2. M4 + audio upgrade are committed on `master`; next milestone work (M5 save/codec exists on `feat/m5-save-codec` in the antigravity worktree — do not edit it from here).
3. Open items: **"can't move" input diagnosis is in progress** — user runs `build-debug/nightfire_wii_debug.dol` (see "Input diagnosis" section) and reports the on-screen WPAD overlay values; user testing of the audio-upgrade `.dol` on Dolphin and real Wii (aesnd playback on hardware unverified); real-Wii check of the pre-workaround regression and/or root-cause the `.bss`-store/GX interaction.