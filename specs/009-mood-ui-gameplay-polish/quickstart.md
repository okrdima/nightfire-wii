# Quickstart: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Feature**: `specs/009-mood-ui-gameplay-polish`
**Date**: 2026-12-28

This is the validation guide for M9. It is delivered in **three ordered,
independently acceptable stages**:

1. **Stage 1** — inspiration gap review, layered forest composition,
   atmosphere/firelight/framing (US1).
2. **Stage 2** — ember-lit UI skin, current-mode indicator, carried bundle
   polish (US2 + UI/view part of US4).
3. **Stage 3** — balance/mode pacing, enemy stick theft, pickable cues/target
   prompt/feedback, full captures/determinism/performance/provenance evidence
   (US3 + gameplay part of US4).

Accept Stage 1 before starting Stage 2, and Stage 2 before Stage 3. Record
each stage's evidence in `evidence.md` as it completes; M8 Stage 1 acceptance
remains preserved and unchallenged. The six reference images in
`assets/inspirations/` are aesthetic direction only — never loaded by the
game/build and no pixels/geometry/audio copied from them.

---

## 1. Prerequisites and Baseline

- macOS with Xcode command line tools (`clang`) for host tests and offline
  bakers.
- devkitPro (`DEVKITPPC=/opt/devkitpro/devkitPPC`) for Wii `.dol` builds.
- Dolphin emulator for deterministic captures and performance OSD.
- A real Wii + sensor bar + Wiimote/Nunchuk for hardware sign-off (record as
  **pending** if hardware is unavailable, as in M7/M8; never mark pass without
  real-hardware evidence).

Verify the M8 baseline before M9 implementation:

```sh
env -u DEVKITPPC -u DEVKITPRO make test
make check-boundary
```

Expected baseline: all M1–M8 tests pass (**182 tests**, 0 failed) and guard
output is `check-boundary: PASS (3/3 guards)`. Before captures are the
accepted M8 files under `specs/008-reference-art-upgrade/captures/` — do not
recapture/modify them; M9 captures are compared against them.

Baseline M8 texture catalog: `PLATFORM_TEX_COUNT == 20`, 67,648 bytes,
sha256 `eca0bcc49786538b46579e7fc75bca1bf491b644fd0a8e1d152e337de668e39d`
for `platform_textures_data.h`.

---

## 2. Host Tests, Boundary and Bakers

### 2.1 Host tests

```sh
env -u DEVKITPPC -u DEVKITPRO make test
```

Expected after M9:

- All M1–M8 suites pass with only the deliberate pin updates in
  `data-model.md` §11 (`test_egm_state.c`, `test_m4_shadows_audio.c`,
  `test_m6_game_modes_flow.c`, `test_m7_visual_identity.c`,
  `test_m8_reference_art.c`); all other suites remain unchanged.
- New suite `tests/test_m9_polish.c` (`nf_suite_m9_polish_run()`, registered
  last in `tests/test_main.c`) passes:
  - layout pins `BalanceConfig 220`, `GoldfishContext 6016`,
    `FeedbackState 24`, `EnemyTickResult 16`, `ElephantState 1276`
      (corrected from the stale 1268 note: the state embeds the 220-byte
      `BalanceConfig`; save codec/version/layout unchanged — recorded in
      evidence.md),
    `VisualPalette 144`, `DecorInstance 20`, `AUDIO_CUE_COUNT 5`;
  - palette 36 exact roles (existing 32 unchanged), `MAX_DECOR 192`,
    `DECOR_TARGET_COUNT 180`, `DECOR_KIND_COUNT 9`;
  - decor determinism/bounds/ridge/fern/lane gaps/capacity edges;
  - balance defaults/presets, 60-tick idle fuel, mode pacing differences,
    Chill enemy-free;
  - `visual_bundle_sticks` exact/proportional/edge rules;
  - `wood_interact_target` rules/ties/cap/prompts/purity + pickup/stoke
    flash hooks;
  - feedback init sentinel, timer decrement/freeze, theft rule table
    (zero-carry no-op, one stick/LIFO, cooldown boundary 120 ticks,
    overlapping enemies, lowest alive slot, pause/game-over freeze, restart
    reset, THEFT event/order/intensity);
  - `EnemyTickResult` catch detection independent of fuel, inclusive reach,
    destroyed-slot exclusion, no-catch sentinel.
- Exit code 0, `0 failed, 0 assertion failure(s)`.

### 2.2 Boundary guards

```sh
make check-boundary
```

Expected `check-boundary: PASS (3/3 guards)` unchanged. M9 must not add heap
calls, hardware headers in core, wall-clock/`rand` in core, or any guard
exception. `src/platform/` remains free of `malloc`/`calloc`/`realloc`/`free(`.

### 2.3 Textures and PCM

```sh
make textures
git diff -- src/platform/platform_textures_data.h
make pcm
git diff -- src/platform/platform_audio_pcm.h
```

- Textures: no new tile; `make textures` regenerates byte-identical
  `platform_textures_data.h` (20 entries / 67,648 bytes). A change here
  requires contract amendment/evidence per `visual-assets.md` §2.
- PCM: `assets/audio/theft.wav` exists; `tools/wav2c.c` includes its entry;
  `make pcm` deterministically regenerates `platform_audio_pcm.h` containing
  `g_pcm_theft`; repeat runs are byte-identical. Existing 6 sources/voices
  and cue values 0..3 unchanged. Cue count is 5, voices 7.
- `assets/audio/CREDITS.md` records the theft source/derivation/license per
  `visual-assets.md` §4; `assets/visual/CREDITS.md` and
  `docs/art-direction.md` include M9 additions.

---

## 3. Wii Builds

```sh
make all                # shipping -> build/nightfire_wii.dol
make capture            # standard timestamped timeline -> build-capture/
make capture-showcase   # M8 showcase windows + post-600 forest window -> build-showcase/
make capture-m9         # M9 extended diagnostic timeline -> build-m9/
make capture-fallback   # forced primitive fallback diagnostic -> build-fallback/
```

Expected:
- `build/nightfire_wii.dol` — shipping; **no** capture macros/scripts
  (`NF_CAPTURE*`/`NF_FORCE_FALLBACK` compiled out); input/timing untouched.
- `build-capture/nightfire_wii_capture.dol` — existing deterministic
  timeline preserved; one sim tick per frame.
- `build-showcase/nightfire_wii_showcase.dol` — M8 showcase windows retained
  (hero 150–210, enemy 420–450, campfire 540–600) + wider campfire/forest
  window after tick 600.
- `build-m9/nightfire_wii_m9.dol` — `-DNF_CAPTURE -DNF_CAPTURE_M9` pure
  tick→input script for M9 evidence states (pickups/carry 0/1/limit, stoke,
  theft, all-mode screens, near/far fire normal/low fuel, pause/game-over/
  restart/mode change). Never injects EGM state.
- `build-fallback/nightfire_wii_fallback.dol` — `-DNF_CAPTURE
  -DNF_FORCE_FALLBACK`, forces texture/UI init failure to exercise the
  existing primitive fallback deterministically.
- `make clean` removes all build dirs including `build-m9`/`build-fallback`;
  `make help` lists the new targets. Isolated build dirs never mix
  shipping/capture objects.

---

## 4. Capture Matrix and Before/After Evidence

All after captures go under `specs/009-mood-ui-gameplay-polish/captures/`;
record frame/tick, build target, description and sha256 in `evidence.md` once
verified in Dolphin. Before set is the accepted M8 capture set unchanged.
Minimum M9 capture set (4:3, deterministic scripted states; exact ticks pinned
in `platform_capture.c` and evidence after Dolphin verification):

| Group | Required captures |
|-------|-------------------|
| Before (M8 accepted) | Reuse `specs/008-reference-art-upgrade/captures/s2_*` (no recapture): campfire close-ups, mode select, gameplay near/far fire, low fuel, pause, game-over, fallback, showcase |
| After — mood/layers | campfire close-up; gameplay chase near fire and far from fire at normal fuel and at low fuel; wider showcase forest/campfire framing; mode-select diorama |
| After — UI all modes | gameplay HUD, pause, game-over for **Survival, Chill, Hardcore** (9 frames; mode text visible/identifiable); mode-select cards showing each highlight; fallback menu/gameplay/pause/game-over |
| After — carried bundle | hero at 0 carried, 1 carried, and carry limit (default 3: 2 and 3 too if captured), visible from gameplay chase + close-up; verify hidden at 0 |
| After — interaction/feedback | pickable props vs decoration visible; in-range target highlight + `A: PICK UP`; `CARRY FULL` at cap; `A: STOKE` + `STOKED`; pickup `+1 WOOD`; theft `STOLEN!` with decremented carried count/bundle and cooldown behavior |
| After — lighting/framing | showcase hero/enemy retained framing + new wider forest window; low-fuel coherent dimming with campfire still brightest anchor |

For each stage, capture only what that stage introduces (Stage 1 mood/layers/
framing; Stage 2 UI/mode/bundle; Stage 3 gameplay cues/theft/feedback) and
record evidence before advancing.

---

## 5. Stage 1 Validation — Mood, Layers, Atmosphere, Framing

1. **Gap review first (FR-079/SC-047)**: create
   `specs/009-mood-ui-gameplay-polish/gap-review.md` comparing accepted M8
   captures side-by-side against all six `assets/inspirations/*.jpeg` across:
   silhouette density, fire contrast/color, composition/framing, background
   depth, environment detail/integration, and UI integration. Record
   prioritized gaps, target outcome, final status (`resolved` with capture
   reference or `deferred` with rationale). References stay aesthetic-only.
2. **Layered composition**:
   - verify distant ridge silhouettes + mid pine wall + outer ring + ferns/
     understory read as multiple depth layers; cardinal/diagonal gameplay
     lanes remain open and readable;
   - ridge bases sit on extended visual ground (±44) with no floating/clipping;
   - verify menu diorama, gameplay chase, showcase framing are varied and
     clip-free; M8 showcase windows preserved.
3. **Atmosphere/firelight**:
   - deeper cool blue-black night vs stronger warm orange/amber campfire
     pool/glow; fog start/end pulled closer; embers/smoke/glow richer but
     bounded and deterministic;
   - campfire remains the brightest anchor at normal and low fuel; low fuel
     dims coherently with no bloom/white clip;
   - only two lights; lantern remains subordinate/off on menu; no HUD wash.
4. **Tests/builds**: host tests + boundary green; `make all`, `make capture`,
   `make capture-showcase` build; Stage 1 after captures hashed; gap-review
   statuses updated; determinism of repeated frames verified.
5. **Accept Stage 1** in `evidence.md` before starting Stage 2.

---

## 6. Stage 2 Validation — UI Skin, Mode Indicator, Carried Bundle

1. **Ember-lit UI all screens**: mode select, HUD, pause, game-over share
   panel/border/accent skin, clear title/value/hint hierarchy, readable 4:3
   alignment; all existing strings/labels, item counts, controls and flow
   preserved; control hints present (`D-Pad: Select   A: Start` on menu;
   `D-Pad: Select   A: Confirm` on pause/game-over). Max-length strings fit.
2. **Current-mode indicator**: `MODE: <name>` visible on HUD (top-left) and
   pause overlay, and existing MODE row on game-over; verify all three modes
   (`SURVIVAL`, `CHILL`, `HARDCORE`) update after selection/restart/mode
   change using `game_mode_info(es->mode)->name` (no stale menu index/hardcode).
3. **Carried bundle**: default limit 3 shows exactly 0/1/2/3 sticks; hidden
   fully at 0; readable from gameplay chase and close-up; updates immediately
   across pickup/stoke/theft/restart/mode change; no cached count/EGM field.
4. **HUD feedback hooks**: fuel bar/timer/best/carried/compass layout clear of
   mode text/prompt/feedback slots; pickup/stoke flash timers wired
   (`+1 WOOD`/`STOKED` appear as timers are set; full `STOLEN!` lands Stage 3).
5. **Fallback unchanged**: forced-fallback menu/gameplay/pause/game-over
   primitive overlays render/play identically in shape; no new textured UI
   helpers invoked on fallback.
6. **Tests/builds**: host tests + boundary + `make all`/capture builds green;
   Stage 2 UI/all-mode/bundle/fallback captures hashed; repeated-frame
   determinism (static pause/game-over frames identical). **Accept Stage 2**
   before Stage 3.

---

## 7. Stage 3 Validation — Balance, Theft, Interaction Clarity, Feedback

1. **Balance/mode pacing (FR-087/SC-050)**: record before/after diff table
   (data-model §2.2) and verify:
   - Survival default 0.85/s + 0.035 drift, 4 enemies, approach 0.20–2.20;
   - Chill 0.40/s + 0.020, 0 enemies, inherits approach/M9 tunables;
   - Hardcore 1.60/s + 0.090, 10 enemies, approach 0.35–2.80;
   - theft protection 120 ticks and feedback 30 ticks all modes;
   - 60-tick idle fuel ~99.13 / 99.59 / 98.36; analytic drain ~55.1 s /
     82.0 s / 32.6 s; scripted host pacing tests show clearly distinct modes
     while preserving all other mechanics.
2. **Enemy catch/theft (FR-088)**:
   - host tests cover catch detection/selection/inclusive reach/destroyed
     exclusion and every theft rule/edge (zero carry stays 0, exactly one
     LIFO stick, overlapping enemies max one per 120-tick window, boundary at
     T+120, deterministic lowest slot, pause/game-over freeze, restart reset,
     same-tick pickup/theft ordering, THEFT cue event/order/intensity);
   - capture verifies a visible theft: count decrements, bundle shrinks,
     `STOLEN!` feedback visible, audio cue wired (`platform_audio` 7th voice);
     cooldown prevents immediate repeat theft; pause/game-over freeze theft/
     timers/feedback; restart resets.
3. **Interaction clarity (FR-089/SC-052)**:
   - active pickable props clearly distinct from decorative logs/bark/
     ferns/rocks (pale cut ends/glint vs dark decor); decor never shows
     pickable cue/glint;
   - in-range target highlight + prompt exact strings `A: PICK UP`,
     `A: STOKE`, `CARRY FULL`; target matches actual action/tie-break/cap;
   - pickup/stoke feedback `+1 WOOD`/`STOKED` visible and count updates same
     frame; theft `STOLEN!`; pause/game-over freeze timers; restart resets.
4. **Full validation**:
   - host tests (`env -u DEVKITPPC -u DEVKITPRO make test`) + boundary
     `PASS (3/3 guards)`;
   - all builds above (`make all`, `capture`, `capture-showcase`,
     `capture-m9`, `capture-fallback`);
   - **determinism**: two cold-boot runs of the same diagnostic build over
     overlapping frames produce identical frame hashes; repeated pause/
     game-over frames frozen; menu/gameplay/game-over repeatable;
   - **performance**: 60-second Hardcore max-entity OSD session (10 enemies,
     32 props, 180 decor incl. ridge/fern, active smoke/embers/sparks)
     sustains 60 Hz / ~60 updates/sec with no sustained frame drops; record
     OSD captures/metrics. If pressure appears, degrade presentation in the
     contracted order (decor 180→148→120 keeping ring, smoke 12→8, embers
     32→24, ridge 24→16, glow layers), never gameplay enemies/pickups/HUD,
     and re-verify determinism/readability;
   - **fallback**: forced-fallback diagnostic captures menu/gameplay/pause/
     game-over are playable, no crash/garbage;
   - **provenance/credits**: run provenance greps/diff checks; confirm no
     `assets/inspirations/` reference in loaders/build, no copied reference
     assets, `assets/visual/CREDITS.md`, `assets/audio/CREDITS.md`,
     `docs/art-direction.md` updated, `platform_textures_data.h` unchanged,
     PCM regeneration deterministic, M8 Stage 1 evidence untouched;
   - **real Wii**: record status **pass** only if validated on real hardware;
     otherwise record **pending** with note (as in M7/M8).

---

## 8. Evidence Template and Acceptance Checklist

Write `specs/009-mood-ui-gameplay-polish/evidence.md` containing:

1. **Stage records**: Stage 1 / Stage 2 / Stage 3 implementation status,
   validation commands/results, acceptance date and explicit acceptance before
   next stage.
2. **Gap-resolution summary**: table mapping each gap in `gap-review.md` to
   status (`resolved`/`deferred`), rationale, after-capture reference; note
   M8 before captures reused untouched.
3. **Balance/mode pacing diff**: before/after table from data-model §2.2,
   derived 60-tick idle fuel, analytic drain times, scripted host pacing
   results.
4. **Capture matrix**: for each after capture — file, build/target, frame/tick
   or frozen window, description, sha256; separate before baseline reference.
   Include all-mode HUD/pause/game-over, bundle 0/1/limit, pickable/target/
   feedback/theft, fallback, close-up/near/far/low-fuel, showcase windows.
5. **Determinism/performance**: cold-boot repeat comparison, frozen-window
   hash matches, 60 s Hardcore OSD metrics (20s/40s/60s, set-v/ticks), any
   degradation applied in order.
6. **Fallback**: forced-fallback capture hashes and playability notes.
7. **Provenance/credits**: grep/diff results, texture/PCM regeneration
   results, credits/docs updates, confirmation inspiration images never
   loaded/shipped/copied.
8. **Real-Wii status**: **PASS** (with hardware/dates) or **PENDING** (explicit
   note); never inferred from Dolphin.

Final acceptance checklist (all required):

- [x] M1–M8 host tests pass after documented deliberate pins; M9 suite passes;
      exit 0, 0 failed. (199/0, 2026-12-30)
- [x] `make check-boundary` → `PASS (3/3 guards)`; no new guard exception.
- [x] `sizeof(BalanceConfig)==220`, `sizeof(GoldfishContext)==6016`,
      `sizeof(EnemyTickResult)==16`, `sizeof(FeedbackState)==24`,
      `sizeof(ElephantState)==1276` (corrected from the stale 1268 note —
      see §2.1), palette 36/144, decor 192/180/9.
- [x] `make all`, `make capture`, `make capture-showcase`, `make capture-m9`,
      `make capture-fallback` build successfully; shipping has no diagnostic
      code. (final hashes in evidence.md)
- [x] Texture catalog unchanged (20/67,648 bytes, deterministic `make
      textures`); PCM regenerated deterministically with 7th theft voice;
      credits updated.
- [x] Stage 1 gap review complete with resolved/deferred statuses; layered
      composition/lighting/framing evidence recorded; Stage 1 accepted before
      Stage 2. (accepted 2026-12-29)
- [x] Stage 2 all-mode UI/mode indicator/carried bundle 0/1/limit/hint/fallback
      captures accepted before Stage 3. (accepted 2026-12-30)
- [x] Stage 3 balance/theft/prompt/feedback captures + tests; pause/game-over
      freeze and restart reset verified; same-tick ordering verified.
- [x] Full after capture set present, hashed, deterministic (two cold boots),
      and includes every required state; M8 before set referenced untouched.
      (18,844 overlapping frames byte-identical)
- [x] 60 s Hardcore max-entity performance meets 60 Hz with no sustained drops
      (or contracted degradation applied and re-verified). (Speed 100% /
      VPS 59.94 in all four ≥60 s samples; no degradation applied)
- [x] Fallback diagnostic captures playable; no crash/garbage.
- [x] Provenance/credits/art-direction updated; inspiration images never
      loaded/shipped/copied.
- [x] Real-Wii sign-off recorded **PASS** or **PENDING** honestly. (PENDING —
      no physical Wii/Nunchuk hardware available)
