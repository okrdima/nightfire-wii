# Progress

- **Goal:** M4 (Shadows & Audio, FR-022..FR-028, SC-013..SC-016) on `master`: core enemy/spawn/flashlight/audio events + platform silhouettes/aesnd, host tests, Dolphin verification, docs, commit.
- **Updated:** 2026-12-21
- **Status:** complete (M4 shipped; Dolphin regression root cause documented as open follow-up)
- **Branch / Commit:** master @ M4 commit (see git log)

## Plan & State
- [x] Plan artifacts: `specs/004-shadows-audio/{plan,research,data-model,quickstart,tasks}.md` + `contracts/{core-api,platform-interface}.md`; `.specify/feature.json` -> 004
- [x] Core: `audio_events.h`, `flashlight.h/.c`, `enemy.h/.c`, `audio.h/.c`; M4 fields/defaults in `balance_config.h`, `elephant_state.h/.c`, `goldfish_ctx.h`; `sim.c/h` wiring; pickup/stoke events in `wood_gathering.c`
- [x] Platform: `platform_audio.h/.c` (6 aesnd voices, `g_audio_ok` gating, seq-reset), enemy silhouettes in `platform_render.h/.c`, audio lifecycle in `main.c` (init after save-load, update per tick, shutdown on exit)
- [x] Host tests: `tests/test_m4_shadows_audio.c` (22) + pins in `test_main.c`/`test_egm_state.c` -> 124 passed / 0 failed
- [x] Dolphin regression unblocked via agreed workaround: waveforms precomputed offline (`tools/gen_pcm.c`, `make pcm`) into const `.rodata` arrays (`src/platform/platform_audio_pcm.h`); runtime PCM stores eliminated
- [x] `src/platform/main.c` wiring verified (init/update/shutdown lifecycle clean vs baseline)
- [x] Docs updated: quickstart test count 17 -> 22 + `make pcm` note; this file
- [x] Final gate: `env -u DEVKITPPC -u DEVKITPRO make test` -> 124/0/0; `make check-boundary` -> PASS 3/3; `make clean && make all` -> 0 warnings
- [x] Temp worktree `/private/tmp/nf_m3_baseline` removed; M4 committed on `master`

## Key Files Touched
- `src/core/audio.c/.h`, `enemy.c/.h`, `flashlight.c/.h`, `audio_events.h` — new M4 core modules
- `src/core/balance_config.h`, `elephant_state.c/.h`, `goldfish_ctx.h`, `sim.c/.h`, `wood_gathering.c` — M4 state, defaults, wiring, events
- `src/platform/platform_audio.c/.h` — audio adapter; consumes precomputed const waveforms
- `src/platform/platform_audio_pcm.h` — GENERATED (do not edit by hand); `make pcm` from `tools/gen_pcm.c`, byte-identical across runs (sha256 `8e06e46d…`)
- `tools/gen_pcm.c` — host-only offline waveform generator (stdio allowed here; not part of core/platform boundary)
- `src/platform/main.c`, `platform_render.c/.h` — audio lifecycle; dark-cube silhouettes (0x0A0A12FF, never light-culled)
- `tests/test_m4_shadows_audio.c` — 22 M4 tests (FR-022..028, SC-013/014/016)

## Verification (final, on shipped .dol)
- `build/nightfire_wii.dol`: 1,593,056 bytes, sha256 `42ebfc97c172d93c1cee42b9650d6b04d58cd7571ecdfbc613b72afcfbd7cd33`
- Dolphin (DolphinQt config w/ frame dump, ~7 s): 3D scene renders with audio fully enabled; PASS signature frame10 = 29188 B, md5 `597e3b8a66791d39c8931f7d4c9797cc`; frames 5/30/60 ≈ 29 KB, deterministic across runs; visual check: ground plane + horizon, wood cubes in perspective, campfire glow, HUD fuel/timer/best/wood counter
- Host: 124 tests, 0 failed, 0 assertion failures; `make check-boundary` PASS 3/3; clean Wii build 0 warnings
- PCM layout now: `g_pcm_*` in `.rodata.*` (e.g. `g_pcm_amb` @ `801141e0`), no `.bss` PCM, no `DCFlushRange`

## M4 rendering regression — evidence & open follow-up
- **Symptom (pre-workaround):** flat screen + HUD only, 3D never rendered (~90 frames), when runtime PCM synthesis ran. FAIL signature frame10 = 8452 B, md5 `41396188ba3dd40849ebbe3908cedf92`. Fully deterministic.
- **Causal finding (bisection):** Test B (generator present, stores sunk to scratch volatile sink, playback on) PASS vs Test C (identical generator, real stores into PCM `.bss`, playback on) FAIL — runtime stores into the PCM `.bss` region are causal. Playback/DMA, libm (`nf_sinf`/scalar-sin variants), memory layout/adjacency, heap, timing/races, and source-level buffer overflow all exonerated.
- **Workaround shipped:** precompute the six waveforms offline into const `.rodata` arrays (`tools/gen_pcm.c` -> `platform_audio_pcm.h`); stores eliminated entirely. `make pcm` regenerates byte-identically; header checked in so `make all` needs no host tool.
- **OPEN follow-up:** root cause of why stores into that `.bss` region break GX 3D in Dolphin is unknown. Check on real Wii hardware whether the symptom reproduces (Dolphin-only vs platform-wide). Reference ELFs/map from failing builds: `/tmp/elfs` (note: that batch was later found to be all T2_zero builds — INVALID for reuse; rebuild from history if needed). Old failing layout: `g_pcm_fire_out` @ `8017f560` … `g_pcm_fire` end `8018b720`, abutting `g_sd_ready`/`_GRR_cam`/`_GRR_view`.
- **Do not retry (dead theories):** dcbf-corruption, heap-overlap, layout-adjacency-as-trigger, timing/race, libm-sinf execution, scalar-FP, core-libm, loop-workload, float-division as triggers, playback/DMA as trigger (Test C). `-a LLE` audio backend did not help; `-a NoAudio` not accepted by this Dolphin.

## Decisions & Constraints
- Struct sizes pinned: BalanceConfig 188, Enemy 16, ElephantState 1232, AudioState 32, AudioEvent 24, FlashlightCone 28, GoldfishContext 5576
- Enemy spawn band radius 20..28 vs `light_radius` 18.0; default no-input drain hits fuel 0 ~tick 2790; session end pinned at contact (`fuel <= fuel_min` within `enemy_reach_radius` 1.5)
- Frame-dump harness: copy `/tmp/nf_dolphin_user` (DumpFrames=True, DumpFramesAsImages=True) to fresh dir per run; ~90-124 frames per 7 s run; frame 1 = green boot
- Generator determinism: fixed LCG seeds, scalar sine, `-ffp-contract=off`; header regenerated twice -> identical sha256
- Sibling worktrees `../nightfire-wii-qwen`, `../nightfire-wii-antigravity` are OFF LIMITS

## Resume Pointer
1. Read this file and `git log --oneline -3`.
2. M4 is committed; next milestone work (M5 save/codec exists on `feat/m5-save-codec` in the antigravity worktree — do not edit it from here).
3. Open item: real-Wii check of the pre-workaround regression (see above) and/or root-cause the `.bss`-store/GX interaction.