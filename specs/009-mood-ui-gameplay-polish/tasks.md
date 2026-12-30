---
description: "Task list for M9 — Inspiration Mood, UI, Gameplay & View Polish"
---

# Tasks: M9 — Inspiration Mood, UI, Gameplay & View Polish

**Input**: Design documents from `/specs/009-mood-ui-gameplay-polish/`

**Prerequisites**: `plan.md` (required), `spec.md` (required), `research.md`, `data-model.md`, `contracts/`, `quickstart.md`

**Tests**: Included because FR-087/FR-088/FR-092/SC-050/SC-051/SC-053 require host regression checks and the plan/contracts define deliberate pin updates plus a new `tests/test_m9_polish.c` suite. Write each listed test task before its paired implementation task and verify it fails first (assertion, compile, or link failure as applicable).

**Organization**: Tasks are grouped by user story. M9 delivery is governed by hard stage gates in the plan: **Stage 1** (US1) is accepted before **Stage 2** (US2 + UI/view portion of US4), and **Stage 2** is accepted before **Stage 3** (US3 + gameplay integration). US4's view/UI work therefore appears before US3 to preserve the stage ordering required by `plan.md` and `quickstart.md`.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependency on an incomplete task)
- **[Story]**: Which user story this task belongs to (e.g., US1, US2, US3, US4)
- Include exact file paths in descriptions

## Path Conventions

- Single project: `src/core/`, `src/platform/`, `tests/`, `tools/`, `docs/`, `assets/`, `specs/`, and root `Makefile`.

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Establish the M9 baseline, diagnostic build targets, and provenance/documentation guardrails.

- [X] T001 Verify the pre-M9 baseline using `specs/009-mood-ui-gameplay-polish/quickstart.md` §1: run `env -u DEVKITPPC -u DEVKITPRO make test` and `make check-boundary`; confirm **182 tests** pass with 0 failed and `check-boundary: PASS (3/3 guards)`; confirm accepted M8 before captures under `specs/008-reference-art-upgrade/captures/` exist and remain unmodified.
- [X] T002 [P] Extend `Makefile` with isolated diagnostic targets `capture-m9` (`build-m9/nightfire_wii_m9.dol`, `EXTRA_CFLAGS="-DNF_CAPTURE -DNF_CAPTURE_M9"`) and `capture-fallback` (`build-fallback/nightfire_wii_fallback.dol`, `EXTRA_CFLAGS="-DNF_CAPTURE -DNF_FORCE_FALLBACK"`), matching the existing `capture`/`capture-showcase` pattern; remove `build-m9` and `build-fallback` in both `clean` branches, update `make help`, and ensure shipping `make all` defines neither macro.
- [X] T003 [P] Add the compile-time diagnostic hooks: under `#ifdef NF_FORCE_FALLBACK` in `src/platform/platform_render.c` make `platform_render_init()` deterministically take the existing primitive fallback path (textures/UI unavailable) without altering save/audio/simulation; under `#ifdef NF_CAPTURE_M9` in `src/platform/platform_capture.c` add the conditional M9 script scaffold/selection while leaving the standard `NF_CAPTURE` timeline intact; both macros compile out of shipping `make all`, and neither path writes EGM state.
- [X] T004 [P] Update `docs/art-direction.md` and `assets/visual/CREDITS.md` with the M9 guardrail/provenance preamble: three ordered stages; fixed-count procedural GX/no heap/no dynamic buffers; two lights with lantern subordination; `assets/inspirations/*.jpeg` remain aesthetic-only and never loaded/shipped/copied; no third-party visual assets added; M9 palette/geometry provenance to be recorded per stage.

**Checkpoint**: Baseline recorded, diagnostic build targets/hooks defined, and documentation/provenance guardrails in place.

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Shared M9 test suite scaffold and the 4-role palette extension used across visual, UI, and gameplay-cue stories.

**⚠️ CRITICAL**: No user story work can begin until this phase is complete.

- [X] T005 Create `tests/test_m9_polish.c` with `nf_suite_m9_polish_run()` (initially a minimal compiling suite), declare it in `tests/test_main.c`, and register it **last** after `nf_suite_m8_reference_art_run()`.
- [X] T006 Update existing palette pins in `tests/test_m7_visual_identity.c` and `tests/test_m8_reference_art.c` to `VISUAL_ROLE_COUNT == 36` and `sizeof(VisualPalette) == 144`; add assertions to `tests/test_m9_polish.c` pinning all 36 exact RGBA values (`data-model.md` §8), confirming roles 0..31 are unchanged from M8 and the 4 appended roles are exactly `VISUAL_ROLE_FOREST_RIDGE=0x0E1A20FF`, `VISUAL_ROLE_UNDERSTORY=0x1C3A2AFF`, `VISUAL_ROLE_PICKUP_CUE=0xE9D3A1FF`, `VISUAL_ROLE_UI_PANEL_EDGE=0x8C4A28FF`; verify these tests fail before T007.
- [X] T007 Extend `src/core/visual_theme.h` and `src/core/visual_theme.c` by appending the 4 roles after `VISUAL_ROLE_SMOKE` in the exact order/values from `data-model.md` §8: `FOREST_RIDGE=0x0E1A20FF`, `UNDERSTORY=0x1C3A2AFF`, `PICKUP_CUE=0xE9D3A1FF`, `UI_PANEL_EDGE=0x8C4A28FF`; set `VISUAL_ROLE_COUNT == 36`, `sizeof(VisualPalette) == 144`, preserve all 32 existing values and `visual_color`/`visual_mix_rgba`/`visual_scale_rgba` behavior including invalid-role return `NIGHT_VOID`; no heap/state.

**Checkpoint**: Palette and M9 host test suite are ready; all four user stories can now build on them.

---

## Phase 3: User Story 1 — Stage 1: Reference-mood visual polish closes the gap to the inspiration images (Priority: P1) 🎯 MVP

**Goal**: Close the documented mood gap with layered forest silhouettes, richer understory/ridge depth, stronger warm firelight against deeper cool night, richer embers/smoke/glow, and varied clip-free framing across menu, gameplay, and showcase, while keeping gameplay and fallback behavior unchanged.

**Independent Test**: Create the side-by-side gap review first, then capture after frames for campfire close-up, gameplay chase near/far from fire at normal/low fuel, mode select, and showcase forest framing; verify quickstart §5 (three depth layers, warm/cool contrast, campfire anchor, open lanes, determinism, fallback safe, unchanged core/EGM/gameplay).

### Implementation for User Story 1

- [X] T008 [US1] Create `specs/009-mood-ui-gameplay-polish/gap-review.md` as the mandatory FR-079 starting deliverable: compare the accepted M8 captures (`specs/008-reference-art-upgrade/captures/s2_*`) side-by-side against all six `assets/inspirations/*.jpeg` references and record prioritized gaps across six categories — silhouette density, fire contrast, composition/framing, background depth, environment detail/integration, UI integration — with target outcomes for Stage 1/2 and status placeholders to be marked `resolved` (capture reference) or `deferred` (rationale); state references are aesthetic-only and never loaded/shipped/copied.
- [X] T009 [US1] Update decor test pins in `tests/test_m7_visual_identity.c` and `tests/test_m8_reference_art.c` from `MAX_DECOR 160`/`DECOR_TARGET_COUNT 144`/`DECOR_KIND_COUNT 7` to `MAX_DECOR 192`/`DECOR_TARGET_COUNT 180`/`DECOR_KIND_COUNT 9` (keep `sizeof(DecorInstance) == 20`, inner clear `6.0f`, prop clearance `2.5f`, min spacing `1.6f`, edge margin `1.0f`, max attempts `24`); add M9 decor coverage to `tests/test_m9_polish.c` for determinism (same seed byte-identical, different seed differs), non-ridge bounds/keep-out/prop-clearance/spacing, ridge annulus `[0.98,1.35]*half` with pair spacing `>=3.0f` and only `DECOR_RIDGE` outside playable bounds, outer 48-pine ring `[0.68,0.94]*half` complete for menu `props==NULL`, mid 36 pines in `[0.42,0.68]*half` with 40 angular sectors skipping cardinal sectors `0,10,20,30`, `DECOR_FERN` allowed in scatter incl. inner band, inner-band restriction to grass/fern/mushroom/low-rock, lantern cap `<=4`, capacity edges `0/1/8/48/MAX_DECOR` with unused entries zero/`active=0`, and no writes outside `out[0..cap)`; verify they fail before T010.
- [X] T010 [US1] Extend `src/core/decor_layout.h` and `src/core/decor_layout.c` per `data-model.md` §9 and `contracts/core-api.md` §9: `MAX_DECOR 192`, `DECOR_TARGET_COUNT 180`, appended `DECOR_FERN=7`/`DECOR_RIDGE=8` (`DECOR_KIND_COUNT 9`), keep `DecorInstance` 20-byte layout; implement deterministic phases — (A) existing 48 outer ring pines `0.68..0.94*half`, (B) 36 mid pines `0.42..0.68*half` over 40 sectors skipping cardinal sectors `0,10,20,30` so lane windows stay open, (C) 24 `DECOR_RIDGE` at `0.98..1.35*half` with pair spacing `>=3.0f` exempt from playable bounds/keep-out/prop/1.6-spacing, (D) mixed scatter up to remaining target slots (72 at full budget) including `DECOR_FERN`, lantern cap 4, existing inner-band restrictions; fill using a running active count, zero-fill `out[0..cap)` first, treat `props==NULL` as zero props, clamp `prop_count`, preserve `out==NULL`/`cap==0` handling, and keep pure/no EGM/CoreRng/heap/wall-clock.
- [X] T011 [P] [US1] Extend `src/platform/platform_models.h` and `src/platform/platform_models.c` for the new decor kinds and richer campfire atmosphere without new textures: render `DECOR_RIDGE` as large dark layered conifer/ridge silhouettes using `VISUAL_ROLE_FOREST_RIDGE` (fixed-count stacked tiers/trunk, deterministic hash variation by variant/index, no glow), `DECOR_FERN` as a low fixed-count understory clump using `VISUAL_ROLE_UNDERSTORY`/misted pine tones (small footprint, no glow), preserve all 7 existing decor models and safe unknown-kind handling; increase campfire embers `24→32` and smoke `10→12` with fixed deterministic salts/`anim_tick`, retain stones/logs/flame layers/halo and scale coherently by read-only `campfire_light.intensity`; all counts fixed/bounded, read-only EGM, no heap/wall clock/`CoreRng`.
- [X] T012 [P] [US1] Update `src/platform/platform_render.c` scene composition for Stage 1: extend the visual ground/backdrop extent to `PLATFORM_GROUND_VISUAL_HALF_EXTENT 44.0f` beyond the unchanged playable `world_half_size=30` so ridge bases sit on ground without floating/clipping and without changing collision/spawns/fuel/telemetry; draw all `MAX_DECOR` instances including ridge/fern through the opaque pass, preserve opaque→smoke(12)→additive pass order and fog/UI disable rules, and ensure `textures_ok == false` fallback handles new decor kinds safely as flat stable colors/blocks with no crash/uninitialized reads.
- [X] T013 [US1] Tune Stage 1 atmosphere/framing constants in `src/platform/platform_render.c` per `contracts/platform-interface.md` §5: fog `FOG_START_DIST 12.0f`/`FOG_END_DIST 38.0f`, deeper cool ambient/fog/clear, stronger warm orange/amber campfire diffuse/gain (target `DIFFUSE_LIGHT ~0xFFB066FF`, gain ~`0.90f` clip-checked within `0.86–0.90`, final recorded in evidence), keep flicker salt/min; keep exactly two lights (`GX_LIGHT0` campfire, `GX_LIGHT1` lantern), lantern radius `6.5`/fraction `0.55`/min `0.94`/below campfire/off on menu; vary framing deterministically — lower/closer menu diorama orbit (~radius 10.2, height 4.7, look 1.35, shift 6.0), closer/lower gameplay chase (~height 7.2, back 10.8, look 0.65, smoothing 31q8), retain M8 showcase windows (hero 150/60, enemy 420/30, campfire 540/60) and add a wider campfire/forest showcase window after tick 600 (~start 600, span 90, radius 7.8, height 3.4, look 1.2); derive only from `anim_tick`/read-only player, clip-free, no EGM writes/`CoreRng`/heap, and record exact final constants.
- [X] T014 [US1] Validate Stage 1 before acceptance: run `env -u DEVKITPPC -u DEVKITPRO make test` and `make check-boundary`; build `make all`, `make capture`, `make capture-showcase`, and smoke-check `make capture-fallback` for safe new-decor fallback; capture Stage 1 after frames under `specs/009-mood-ui-gameplay-polish/captures/` (campfire close-up, gameplay chase near/far from fire at normal/low fuel, mode select, new showcase forest framing), compare side-by-side against accepted M8 before captures and all six references, verify ≥3 depth layers/open lanes/campfire brightest at normal and low fuel, update `gap-review.md` statuses for Stage 1 gaps, add Stage 1 palette/ridge/fern/atmosphere notes to `assets/visual/CREDITS.md` and `docs/art-direction.md`, and record provisional Stage 1 results, frame map, and hashes in `evidence.md`.
- [X] T015 [US1] **Stage 1 acceptance gate** — verify every `quickstart.md` §5 check passes (gap review complete with statuses, layered composition/lanes, ridge grounding, lighting/fire anchor, two-light/lantern rules, varied framing, determinism across repeated frames, host/boundary/builds green, fallback smoke-check, M8 Stage 1 evidence untouched); record explicit Stage 1 acceptance with date and evidence in `specs/009-mood-ui-gameplay-polish/evidence.md`. **Do not start Stage 2 (T016+) until Stage 1 is accepted.**

**Checkpoint**: Stage 1 is independently accepted; Stage 2 UI/view work may now begin.

---

## Phase 4: User Story 2 — Stage 2: Cohesive ember-lit UI polish across every screen (Priority: P1)

**Goal**: Restyle mode select, HUD, pause, and game-over into one ember-lit pixel-interface language with clear typography hierarchy, focus/selected states, legible 4:3 alignment, preserved strings/item counts/controls/flow, deterministic static styling, and unchanged primitive fallback.

**Independent Test**: Capture mode select (each card selected), HUD at normal/low fuel, pause, game-over, and fallback; verify quickstart §6 (consistent skin, hierarchy/readability, no clipping/overlap at 4:3, preserved labels/items/controls/flow, repeated frames identical, fallback primitives unchanged). Full Stage 2 acceptance also requires US4's mode label and bundle tasks.

### Implementation for User Story 2

- [X] T016 [US2] Add shared ember-lit UI skin helpers in `src/platform/platform_ui.c`/`.h` and `src/platform/platform_render.c` using existing `POS+CLR0+TEX0` 2D pass and palette roles: dark `UI_PANEL` fills, 1 px borders `UI_PANEL_EDGE` unselected / `UI_ACCENT` selected, deterministic inner accent strip/corner ticks and selected left bars drawn as solid `WHITE` quads, typography hierarchy (menu title scale 4, pause/game-over title scale 3, primary labels/values scale 2, descriptions/hints scale 1 muted, cream primary, accent selection/emphasis/record/urgent), static/deterministic styling using `anim_tick` only if animated; preserve all existing `platform_ui_init/ready/shutdown/begin/end/text/text_width/panel/bar/compass/vignette` signatures/behavior, add no textures/font, and ensure runtime-fallback path never calls new textured helpers.
- [X] T017 [US2] Restyle the mode-select screen in `src/platform/platform_render.c` per `contracts/platform-interface.md` §2.3: panel `(120,72,400,336)`; title `"NIGHT FIRE"` centered `y=92` scale 4 cream; subtitle `"SELECT MODE"` centered `y=132` scale 1 muted; three cards `x=150, y=148+m*82, w=340, h=72` with `UI_PANEL` fill, border `UI_ACCENT` selected / `UI_PANEL_EDGE` else, 6 px selected left accent bar, mode name from `game_mode_info()->name` scale 2 at `(cx+24, cy+10)` accent when selected/cream else, description scale 1 muted at `cy+34`, best string via existing formatter scale 1 cream at `cy+52`, and hint `"D-Pad: Select   A: Start"` centered `y=436` scale 1 muted; preserve all existing labels/strings/item counts/flow.
- [X] T018 [US2] Restyle the PLAYING HUD in `src/platform/platform_render.c` per `contracts/platform-interface.md` §2.4: reserve top-left for mode label `(16,16)`; bordered fuel bar around `PLATFORM_HUD_FUEL_BAR_X=200, Y=18, W=240, H=14` with `UI_PANEL_EDGE`/`UI_ACCENT` warm fill and `UI_TRACK` track; fuel value centered over bar at `y=4` scale 1 cream; timer right-aligned to `UI_RIGHT_X=624` at `y=16` scale 1; best right-aligned at `y=30` scale 1; add `"WOOD"` caption at `(16,434)` scale 1 muted with carried text at `(16,448)` scale 1; compass centered `cx=320, cy=432, size=10` near/far radii `8.0/18.0`; keep prompt slot `y=392` and feedback slot `y=366` clear for Stage 3; use `hud_snapshot_build_gc`/existing formatters only (no gameplay arithmetic), read-only EGM, static/deterministic.
- [X] T019 [US2] Restyle pause and game-over overlays in `src/platform/platform_render.c` per `contracts/platform-interface.md` §2.3: keep dim full-screen panel `PLATFORM_OVERLAY_DIM_COLOR`/visible frozen scene; pause panel `(170,120,300,240)`, title `"PAUSED"` `y=136` scale 3 cream, reserve `y=168` for mode line, four existing `game_flow_pause_item_label(i)` rows at `row_x=190, row_w=260, y=192+i*34, h=28` using `ui_item_row` (selected accent border + 4 px left accent bar + accent label; unselected cream on panel with `UI_PANEL_EDGE` border; scale 2 centered), hint `"D-Pad: Select   A: Confirm"` centered `y=338` scale 1 muted; game-over panel `(150,84,340,312)`, title `"GAME OVER"` `y=128` scale 3 cream, rows `label_x=174/value_x=300` with TIME `y=176`, MODE `y=210` (existing value `info->name`), BEST `y=244`, NEW RECORD! centered `y=280` scale 2 accent only when flagged, two existing `game_flow_gameover_item_label(i)` rows at `row_x=170, row_w=300, y=312+i*34, h=28` with same selection treatment, hint `"D-Pad: Select   A: Confirm"` centered `y=380` scale 1 muted; preserve all labels/item counts/values/flow and fit 4:3 without clipping/overlap.

**Checkpoint**: US2 visual skin is implemented; Stage 2 acceptance completes after US4 mode label/bundle tasks T020–T025.

---

## Phase 5: User Story 4 — Stage 2: User-friendly interface, current-mode indicator, and carried-wood view (Priority: P2)

**Goal**: Make the active mode visible on HUD/pause/game-over for every mode, make focus/hints/status easier to understand, and make the hero visibly carry 0/1/carry-limit sticks derived read-only from gameplay state, hidden at zero and updated immediately across state changes.

**Independent Test**: Capture mode select, HUD/pause/game-over in Survival/Chill/Hardcore, and hero bundle at 0/1/limit from chase + close-up; verify quickstart §6 and US4 acceptance (mode text after selection/restart, exact bundle count for default limit 3, fully hidden at zero, immediate updates after pickup/stoke/restart/mode change, freeze/determinism, fallback). Theft-shrink capture is verified after theft exists in Stage 3.

### Implementation for User Story 4

- [X] T020 [US4] Add `visual_bundle_sticks()` tests first: update deliberate expectations in `tests/test_m8_reference_art.c` (default limit 3 must now show exact count; `(3,3)->3`, `(99,3)->3`, keep `(4,8)->2`/`(8,8)->4` valid) and add a full mapping test to `tests/test_m9_polish.c` covering `0` when either argument is `0`, clamp count to limit, `carry_limit <= 4` exact `min(carried,4)` (`0→0,1→1,2→2,3→3,4→4`), `carry_limit > 4` proportional `1 + ((carried-1)*3)/(limit-1)` (`limit 8: 1→1,2→1,3→1,4→2,5→2,6→3,7→3,8→4`), all results in `[0,4]`, monotonic non-decreasing across limits 1..16, and deterministic repeated calls; verify they fail before T021.
- [X] T021 [US4] Implement the M9 `visual_bundle_sticks(u32 carried_count, u32 carry_limit)` in `src/core/visual_motion.c`/`.h`: return `0` if either input is `0`; clamp `carried = min(carried_count, carry_limit)`; if `carry_limit <= 4` return `min(carried, 4)`; otherwise use pure integer math `1 + (u32)(((u64)(carried - 1) * 3u) / (u64)(carry_limit - 1))` (result `0..4`, no overflow/state/heap/RNG/wall clock); leave all other `visual_motion` helpers unchanged.
- [X] T022 [US4] Add the current-mode indicator in `src/platform/platform_render.c` using read-only `game_mode_info(es->mode)->name` (never `flow.mode_index`/hardcoded strings; invalid mode falls back Survival): HUD top-left `"MODE: <name>"` at `(16,16)` scale 2 cream/accent; pause centered `"MODE: <name>"` at `(320,168)` scale 2 under the `PAUSED` title (final pause geometry `PAUSE_TITLE_Y 136`, `PAUSE_MODE_Y 168`, rows from `192`); game-over existing MODE row value `info->name` restyled; verify longest `"MODE: HARDCORE"` fits left of fuel bar (`x<=184 < 200`) and all three modes update automatically after selection/restart/mode change.
- [X] T023 [US4] Polish the hero carried bundle in `src/platform/platform_models.c` (`hero_draw_bundle`) per `contracts/platform-interface.md` §4.4: derive read-only every frame from `gc->carried_count`, the M9 `visual_bundle_sticks(gc->carried_count, es->balance.carry_limit)` count, and `gc->carried_kinds[]`; render `0` sticks as fully hidden (no geometry/glow); default limit 3 shows exact 0/1/2/3; improve placement/scale so 1–4 sticks are readable from gameplay chase and close-up, clear of facing/lantern, forming a growing bundle with pale cut-end accents in `VISUAL_ROLE_PICKUP_CUE` and per-kind body tint; no cached count, no extra EGM field, updates immediately after pickup/stoke/theft/restart/mode change, no heap/wall clock/`CoreRng`.
- [X] T024 [US4] Extend `src/platform/platform_capture.c` under `NF_CAPTURE_M9` with the Stage 2 pure tick→input timeline (no EGM writes/reads for fabrication): cover mode-select for all three card highlights, PLAYING HUD, PAUSED, and GAME_OVER for Survival/Chill/Hardcore (selection/restart/mode change through real input), and hero bundle at 0/1/carry-limit via real movement/aim/action scripted inputs; keep the standard `NF_CAPTURE` timeline behavior intact, shipping unaffected, and record exact tick constants after Dolphin verification in `evidence.md`.
- [X] T025 [US4] **Stage 2 acceptance gate** — requires Stage 1 accepted (T015); run host tests + `make check-boundary`; build `make all`, `make capture`, `make capture-showcase`, `make capture-m9`, `make capture-fallback`; capture Stage 2 after frames under `specs/009-mood-ui-gameplay-polish/captures/` (mode select each selected card, HUD/pause/game-over for Survival/Chill/Hardcore, bundle 0/1/limit chase + close-up, fallback menu/gameplay/pause/game-over), verify `quickstart.md` §6 (consistent ember skin/hierarchy, all-mode mode text after selection/restart, exact bundle/zero hidden and immediate updates on pickup/stoke/restart/mode change, hints/status readable with no clipping at 4:3, repeated-frame determinism, fallback primitive path unchanged/no new textured helpers), update `assets/visual/CREDITS.md` + `docs/art-direction.md` with Stage 2 UI/bundle geometry notes, record provisional results/hashes in `evidence.md`, and explicitly accept Stage 2 before Stage 3. **Do not start Stage 3 (T026+) until Stage 2 is accepted.** (Theft-shrink bundle verification is captured in Stage 3 after FR-088 is implemented.)

**Checkpoint**: Stage 2 is independently accepted; Stage 3 gameplay/balance/interaction work may now begin.

---

## Phase 6: User Story 3 — Stage 3: Gameplay balance, enemy theft, interaction clarity and feedback (Priority: P2)

**Goal**: Retune documented balance/mode pacing values, add deterministic enemy catch/stick theft with a protection window and audio/HUD feedback, add pickable-vs-decoration cues, in-range target highlight and pickup/stoke/carry-full prompts, wire immediate HUD feedback, and complete deterministic capture/evidence/perf/fallback validation.

**Independent Test**: Run deterministic host tests for balance presets/pacing, enemy catch selection, theft rule table/cooldown/freeze/reset/audio ordering, `wood_interact_target`/flash hooks, and layout pins; then capture all required after states (all modes, pickups/carry 0/1/limit, prompts/feedback, theft, fallback, near/far fire, showcase) and verify quickstart §7.

### Balance and EGM shape

- [X] T026 [US3] Update deliberate existing test pins and add balance tests first: in `tests/test_egm_state.c` update defaults to `base_drain_per_sec 0.85f`, `difficulty_factor 0.035f`, `enemy_count 4`, approach `0.20f/2.20f`, add `theft_protection_ticks 120u`/`feedback_flash_ticks 30u`, pin sizes `BalanceConfig 220`, `EnemyTickResult 16`, `GoldfishContext 6016`, `FeedbackState 24`, `ElephantState 1268`, update default 60-tick idle fuel expectation to `~99.132797`, and update the `goldfish_ctx_init` memcmp test for the `last_theft_enemy=0xFFFFFFFFu` sentinel exception; in `tests/test_m4_shadows_audio.c` update only `EnemyTickResult` size/field assertions and default-derived expectations touched by tuning (leave explicit-config tests unchanged); in `tests/test_m6_game_modes_flow.c` update presets to Chill `0.40f/0.020f/0` enemies and Hardcore `1.60f/0.090f/10` enemies with approach `0.35f/2.80f`, enemy counts `4/0/10`, 60-tick idle fuel pins `99.132797/99.590172/98.355751`, and preset-derived fuel/segment pins (leave explicit-config tests unchanged); add `tests/test_m9_polish.c` assertions for exact defaults/presets/unchanged tunables, Chill zero enemies, and deterministic scripted pacing showing distinct Survival/Chill/Hardcore behavior (no-input and stoke/evade checks, Chill longest, Hardcore harshest); verify tests fail first (tests referencing not-yet-added `FeedbackState` fields may fail to compile until T030).
- [X] T027 [US3] Implement M9 balance and shape changes in `src/core/balance_config.h`, `src/core/elephant_state.c`, and `src/core/game_mode.c`/`.h` per `data-model.md` §2 and `contracts/core-api.md` §1: append `u32 theft_protection_ticks` (`120u`) and `u32 feedback_flash_ticks` (`30u`) after `swing_debounce_ticks` (`sizeof(BalanceConfig)==220`); set Survival/default `base_drain_per_sec=0.85f`, `difficulty_factor=0.035f`, `enemy_count=4u`, `enemy_approach_rate_min=0.20f`, `enemy_approach_rate_max=2.20f`; set Chill overrides only `0.40f`, `0.020f`, `0u`; Hardcore overrides only `1.60f`, `0.090f`, `10u`, `0.35f`, `2.80f`; both inherit default approach/theft/feedback tunables; update stale doc comments in `balance_config.h`/`game_mode.h`, preserve all other tunables and mode metadata strings, keep `ElephantState` 1268 bytes and save codec unchanged.

### Enemy catch, feedback and theft

- [X] T028 [US3] Add catch/feedback/audio tests first in `tests/test_m9_polish.c`: `EnemyTickResult` `player_catch`/`catch_slot` inclusive `enemy_reach_radius` boundary, fuel/contact independence, lowest alive slot selection with multiple overlapping enemies, destroyed/light-destroyed slots excluded, no-catch sentinel `0xFFFFFFFFu`, `pad` zero, unchanged alive/harass/contact; `FeedbackState` exact 24-byte layout/field order, `goldfish_ctx_init` zero+sentinel, timers decrement by 1 only on PLAYING ticks, pause/game-over freeze, restart reset; `AUDIO_CUE_THEFT` appended value `4`/`AUDIO_CUE_COUNT==5` keeping values 0..3 stable, emitted once with intensity `1.0f` only on successful theft with same-tick ordering interact pickup/stoke `<` THEFT `<` `audio_update` proximity/fire-out; verify tests fail before T030–T032.
- [X] T029 [US3] Add theft rule tests first in `tests/test_m9_polish.c` for every `theft_step` table row: null guards, `session_over`/contact-latch tick no theft, `player_catch==0` no theft, active cooldown blocks theft/re-arm/feedback, zero carried stays zero with no feedback/cooldown/counter change, N>0 steals exactly one LIFO stick (`carried_count--`, `carried_kinds[count]=0`), sets cooldown `120`/flash `30`, increments `total_stolen`, records `last_theft_enemy=er.catch_slot`, never negative, overlapping enemies steal at most one per 120-tick window, next theft allowed at tick `T+120` and blocked at `T+119`, same-tick pickup can be stolen and stoke count is seen by theft, pause/game-over freeze timers/theft/feedback and restart resets all via `goldfish_ctx_init`; verify tests fail before T030–T032.
- [X] T030 [P] [US3] Extend `src/core/goldfish_ctx.h`/`.c` and `src/core/audio_events.h`: append `FeedbackState feedback` after `ControlsState controls` at offset 5988 with exact `u32` fields in order `theft_cooldown_ticks`, `theft_flash_ticks`, `pickup_flash_ticks`, `stoke_flash_ticks`, `total_stolen`, `last_theft_enemy` (`sizeof(FeedbackState)==24`, `sizeof(GoldfishContext)==6016` with 4-byte zero tail pad); `goldfish_ctx_init` `memset` then set `feedback.last_theft_enemy=0xFFFFFFFFu`; append `AUDIO_CUE_THEFT` after `AUDIO_CUE_FIRE_OUT` before `AUDIO_CUE_COUNT` (value 4, count 5) preserving existing enum values/ring behavior; keep no heap/wall clock/`CoreRng`.
- [X] T031 [P] [US3] Extend `src/core/enemy.h`/`.c` per `contracts/core-api.md` §2: reorder/pad `EnemyTickResult` to exactly 16 bytes `{u32 alive_count; u32 harass_count; u32 catch_slot; u8 contact; u8 player_catch; u8 pad[2];}`; during `enemy_update` after each alive enemy's final clamped/repelled position detect inclusive catch `(e->x-px)^2+(e->z-pz)^2 <= enemy_reach_radius^2`, set `player_catch=1` and lowest alive slot `catch_slot`, independent of fuel/light/contact, skip destroyed/light-destroyed slots; set no-catch `catch_slot=0xFFFFFFFFu`/`player_catch=0`/zero pad on all early/no-catch paths; preserve movement/repel/harass/contact and `enemy_update` signature.
- [X] T032 [US3] Create `src/core/theft.h` and `src/core/theft.c` per `contracts/core-api.md` §4 and `data-model.md` §5: pure deterministic `theft_timers_tick(GoldfishContext *gc)` decrementing each non-zero timer by 1 (null-safe), and `theft_step(ElephantState *es, GoldfishContext *gc, const EnemyTickResult *er)` implementing the normative table — guards, `session_over` no-op, `player_catch`, cooldown, zero-carried no-op, LIFO pop one stick and clear `carried_kinds[carried_count]`, set cooldown `es->balance.theft_protection_ticks`, flash `es->balance.feedback_flash_ticks`, increment `total_stolen`, set `last_theft_enemy=er->catch_slot`, emit `AUDIO_CUE_THEFT` intensity `1.0f`; no heap/globals/wall clock/`CoreRng`, no other module mutating feedback state beyond init/wood/theft.
- [X] T033 [US3] Wire theft/feedback timers into `src/core/sim.c` (and update documented tick order in `src/core/sim.c`/`.h`) per `contracts/core-api.md` §5: in the PLAYING enemy step (step 3g) call `theft_timers_tick(gc)` once before `enemy_update`, run `enemy_update` to build `EnemyTickResult`, apply existing contact latch (`er.contact` → `gc->session_over=1`), call `theft_step(es,gc,&er)` after the latch so contact/game-over tick never steals, then apply harass drain only when `harass_count>0 && !gc->session_over`; keep timers/theft inside the flow gate so pause/game-over freeze them, restart/mode change reset via existing `goldfish_ctx_init`, interact step 3e precedes enemy/theft, and `audio_update`/visible set/telemetry/game-over transition follow; no other shipping caller of theft functions.
- [X] T034 [P] [US3] Add the theft audio cue asset and voice: create `assets/audio/theft.wav` as a distinct short one-shot CC0-derived cue (e.g., trim/edit existing CC0 `enemy_hiss.wav` into a clearly different short theft burst, or add a verified CC0 source) processed per the existing chain to 32 kHz/16-bit/mono with recorded trim/peak/source/license; add the `theft` entry to the fixed `SOUNDS[]` table in `tools/wav2c.c`; run `make pcm` to deterministically regenerate `src/platform/platform_audio_pcm.h` with `g_pcm_theft` and existing 6 arrays unchanged; add a 7th static voice mapped to `g_pcm_theft` and handle `AUDIO_CUE_THEFT` in `src/platform/platform_audio.c` while preserving cues 0..3/voice behavior/failure no-op; update `assets/audio/CREDITS.md` row and license/derivation note.

### Interaction clarity, cues and feedback

- [X] T035 [US3] Add wood-interaction tests first in `tests/test_m9_polish.c`: `wood_interact_target` always zero-fills/defaults `NONE/WOOD_NO_PROP_INDEX/0,0/NULL`, null-safety, STOKE precedence when `carried_count>0 && wood_near_campfire`, inclusive `pickup_range` boundary, nearest active prop selection, equal-distance lowest-index tie break, PICKUP action/prop index/position with exact prompt `"A: PICK UP"`, at effective cap `min(carry_limit,MAX_CARRIED)` returns `WOOD_ACTION_NONE` but selected prop index/position and exact prompt `"CARRY FULL"`, none case returns sentinel/NULL prompt, no mutation of `es`/`gc`; add pickup/stoke flash tests proving `pickup_flash_ticks`/`stoke_flash_ticks` set to `es->balance.feedback_flash_ticks` only on successful `wood_pickup`/`wood_stoke` (including fuel-clamped stoke) and untouched on rejected calls; verify tests fail before T036.
- [X] T036 [P] [US3] Extend `src/core/wood_gathering.h`/`.c` per `contracts/core-api.md` §6: define `WoodInteractAction` (`NONE=0,PICKUP,STOKE`), `WOOD_NO_PROP_INDEX 0xFFFFFFFFu`, `WoodInteractTarget {u32 action; u32 prop_index; f32 x,z; const char *prompt;}` and pure read-only `wood_interact_target(const ElephantState*, const GoldfishContext*, f32 px, f32 pz, WoodInteractTarget *out)` mirroring `wood_pickup` selection/boundary/tie-break and STOKE precedence with exact static prompt literals `"A: PICK UP"`, `"A: STOKE"`, `"CARRY FULL"`; set `gc->feedback.pickup_flash_ticks = es->balance.feedback_flash_ticks` on successful `wood_pickup` and `gc->feedback.stoke_flash_ticks = es->balance.feedback_flash_ticks` on successful `wood_stoke` (including clamped fuel); preserve existing signatures/audio/sparks/LIFO/ranges/counts and do not mutate flash on no-ops.
- [X] T037 [US3] Extend `src/platform/platform_models.h`/`.c` per `contracts/platform-interface.md` §4 and update the `src/platform/platform_render.c` call site: change `platform_models_props` to `platform_models_props(PlatformDrawCtx *ctx, const ElephantState *es, const GoldfishContext *gc)`; render active pickable props with brighter faceting, pale cut ends in `VISUAL_ROLE_PICKUP_CUE`, and one deterministic additive warm glint billboard above each active prop pulsing from `anim_tick`; keep all decorative logs/bark/grass/rocks/ferns dark with no pale cut/glint; read-only call `wood_interact_target` and draw at most one larger pulsing target highlight ring/glow at the selected prop position (still highlight prop for `CARRY FULL` with no action) or warm campfire ring pulse for `WOOD_ACTION_STOKE`, additive/depth-tested/depth-write-off, clear of HUD/enemies; fallback flat props remain playable/unchanged; no EGM writes/heap/wall clock/`CoreRng`.
- [X] T038 [US3] Extend `src/platform/platform_render.c` HUD interaction feedback per `contracts/platform-interface.md` §2.4: read `wood_interact_target` read-only and draw prompt centered `cx=320, y=392` scale 2 with exact helper text `"A: PICK UP"`/`"A: STOKE"`/`"CARRY FULL"` (hidden when prompt NULL; warning accent for `CARRY FULL`); read `gc->feedback` read-only and draw at most one feedback string centered `cx=320, y=366` scale 2 with deterministic priority `"STOLEN!"` (urgent accent) `>` `"STOKED"` (accent) `>` `"+1 WOOD"` (cream/accent) while its flash timer is non-zero, hidden when all zero; keep carried count via existing `hud_snapshot_build_gc`/formatters updated same frame with warm pickup-flash highlight; ensure prompt/feedback never overlap compass (`cy=432`), carried readout, top HUD, or each other; static/deterministic/read-only, fallback primitive HUD unchanged.

### Diagnostic captures, evidence and Stage 3 acceptance

- [x] T039 [US3] Extend `src/platform/platform_capture.c` under `NF_CAPTURE_M9` with the Stage 3 pure tick→input timeline for the remaining evidence states via real gameplay/flow only (never mutate/read EGM to fabricate): pickups to 1 and carry limit (bundle 0/1/limit), stoke (`A: STOKE`/`STOKED`), pickable vs decor and in-range targets (`A: PICK UP`, `CARRY FULL`), enemy catch theft (`STOLEN!`, carried count/bundle decrement, cooldown prevents immediate repeat), near/far from fire at normal/low fuel, all-mode HUD/pause/game-over as needed; keep standard `NF_CAPTURE` timeline backward-compatible with re-verified frame map after balance changes documented in evidence, shipping unaffected, and exact tick constants recorded once verified in Dolphin.
- [x] T040 [US3] Run Stage 3 validation captures and record evidence: build all targets (`make all`, `make capture`, `make capture-showcase`, `make capture-m9`, `make capture-fallback`); capture the full M9 after set under `specs/009-mood-ui-gameplay-polish/captures/` covering campfire close-up, gameplay near/far normal/low fuel, mode select, HUD/pause/game-over for Survival/Chill/Hardcore, fallback menu/gameplay/pause/game-over, bundle 0/1/limit at chase+close-up including theft shrink, pickable-vs-decor, target highlight + `A: PICK UP`/`A: STOKE`/`CARRY FULL`, feedback `+1 WOOD`/`STOKED`/`STOLEN!`, and showcase framing incl. post-600 forest window; map against accepted M8 before captures without modifying them; update `gap-review.md` final `resolved`/`deferred` statuses with capture references/rationale; record before/after balance/mode-pacing diff table, derived 60-tick idle fuels/analytic drain times/scripted host pacing results, capture frame maps and sha256 hashes in `evidence.md`; update Stage 3 `assets/visual/CREDITS.md`/`docs/art-direction.md` (pickable cue/target highlight/feedback geometry).
- [x] T041 [US3] Run determinism, freeze, performance and fallback validation per `quickstart.md` §7/§8: compare two cold-boot runs of the diagnostic builds over overlapping frames and confirm identical hashes (menu, gameplay, UI, bundle, prompts/feedback, game-over); confirm pause/game-over freeze scene/UI/bundle/cooldown/theft/feedback timers; run a 60-second Hardcore maximum-entity OSD session (10 enemies, 32 props, 180 decor incl. ridge/fern, smoke/embers/sparks) and record ~60 updates/sec/frame metrics; if pressure appears apply only the contracted degradation order (decor target 180→148→120 keeping ring, smoke 12→8, embers 32→24, ridge 24→16, glow layers) and never drop gameplay enemies/pickups/HUD, re-verifying determinism/readability; verify forced-fallback diagnostic menu/gameplay/pause/game-over is playable with no crash/garbage and no new textured UI calls; record all results in `evidence.md`.
- [x] T042 [US3] **Stage 3 acceptance gate** — verify `quickstart.md` §5–§8 final gates: M1–M8 host suites pass with only documented deliberate pin updates, new M9 suite passes with 0 failures, `make check-boundary` reports `PASS (3/3 guards)`; all five Wii targets build; full before/after capture set hashed; gap-resolution summary, balance/mode-pacing diff, theft/prompt/feedback captures (including bundle shrink after theft), all-mode UI, fallback, determinism/freeze/performance evidence recorded; provenance/credits Stage 3 updates present; M8 Stage 1 evidence untouched; record explicit Stage 3 acceptance date and real-Wii status **PASS** only with real-hardware evidence, otherwise **PENDING** with note in `evidence.md`.

**Checkpoint**: All user stories are implemented and Stage 3 is accepted; final documentation/provenance audit and whole-feature quickstart verification remain.

---

## Phase 7: Polish & Cross-Cutting Concerns

**Purpose**: Final documentation, provenance audit, and whole-feature quickstart verification.

- [x] T043 [P] Finalize `docs/art-direction.md` with M9 implementation notes: layered forest composition/depth/lane rules, 4 new palette role usages, deeper cool night/warmer firelight atmosphere guardrails, two-light/lantern subordination, ember-lit UI language/hierarchy, pickable-vs-decor cue, ranged highlight/prompt/feedback language, carried bundle polish, varied framing, fixed-count procedural GX/no-heap/no-dynamic-buffer rules, and reference-inspiration-only/no-copy provenance; confirm wording matches `contracts/visual-assets.md`.
- [x] T044 [P] Finalize `assets/visual/CREDITS.md` and `assets/audio/CREDITS.md` and run the provenance/determinism audit: confirm M9 palette roles, ridge/fern/understory/pickable/highlight/bundle/UI/atmosphere geometry are credited as original project work; confirm `theft.wav` row/derivation/license is recorded; confirm `assets/inspirations/*.jpeg` are never loaded/shipped/copied (`src/`/build/generated header grep and asset-tree checks) and no third-party assets were added; run `make textures` twice and confirm byte-identical unchanged 20-entry/67,648-byte catalog (`platform_textures_data.h` sha256 `eca0bcc49786538b46579e7fc75bca1bf491b644fd0a8e1d152e337de668e39d`); run `make pcm` twice and confirm deterministic 7-voice header; record results in `evidence.md`.
- [x] T045 Run the whole-feature validation in `specs/009-mood-ui-gameplay-polish/quickstart.md`: `env -u DEVKITPPC -u DEVKITPRO make test`, `make check-boundary` (`PASS 3/3`), `make textures`, `make pcm`, and all Wii builds (`make all`, `make capture`, `make capture-showcase`, `make capture-m9`, `make capture-fallback`); confirm shipping build has no diagnostic macros/scripts, existing EGM/save pins are as pinned, M8 Stage 1 evidence remains untouched, all required captures/evidence/checklists are complete with real-Wii status marked `PASS` or `PENDING` honestly; update `evidence.md` final verification summary and tick the quickstart acceptance checklist. Do not commit unless the user asks.

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (T001–T004)**: No dependencies; T002–T004 run in parallel after T001.
- **Foundational (T005–T007)**: Depends on Setup; blocks all user-story phases. T005 before T006; T006 verifies red before T007.
- **Stage 1 / US1 (T008–T015)**: Depends on Foundational. T008 gap review first; T009 tests before T010; T011/T012 can run in parallel after T010; T013 follows T012; T014 validation before T015 hard gate.
- **Stage 1 acceptance (T015)**: Must be recorded before any Stage 2 task (T016+).
- **Stage 2 / US2 (T016–T019)**: Depends on T015; touches `platform_render.c`/`platform_ui.*` sequentially after T016.
- **Stage 2 / US4 (T020–T025)**: T020 tests before T021; T020/T021 may proceed alongside US2 because they touch core/tests only; T022 (`platform_render.c`) depends on T019; T023 (`platform_models.c`) depends on T021 and can run in parallel with T022; T024 depends on T022/T023; T025 gate depends on US2 + T020–T024.
- **Stage 2 acceptance (T025)**: Must be recorded before any Stage 3 task (T026+).
- **Stage 3 / US3 (T026–T042)**: Depends on T025. Test tasks T026/T028/T029/T035 precede paired implementations. T030/T031 can run in parallel after tests; T032 depends on T030/T031; T033 depends on T032; T034 depends on T030 and can run parallel with T031–T033; T036 depends on T030/T035 and can run parallel with T031–T034; T037 depends on T036; T038 depends on T037; T039 depends on T032/T033/T036–T038; T040/T041 validation before T042 gate.
- **Polish (T043–T045)**: Depends on Stage 3 acceptance (T042). T043/T044 run in parallel; T045 runs last after both.

### User Story Dependencies

- **US1 (P1)**: Independent after Foundational; delivers Stage 1 MVP.
- **US2 (P1)**: Starts only after Stage 1 acceptance; consumes palette role `VISUAL_ROLE_UI_PANEL_EDGE` and current EGM state read-only.
- **US4 (P2, view portion)**: View/UI/mode/bundle tasks complete in Stage 2 before Stage 3; depends on Foundational, Stage 1 acceptance, and `platform_render` integration after T019. Theft-shrink bundle observation is verified in Stage 3 after US3 theft exists (T040/T041), but bundle derivation itself is Stage 2.
- **US3 (P2, gameplay)**: Starts only after Stage 2 acceptance; consumes existing `FeedbackState`/palette/UI slots prepared earlier and does not break US1/US2/US4.

### Within Each User Story

- Write listed tests first and verify they fail before paired implementation (T006 before T007; T009 before T010; T020 before T021; T026 before T027; T028/T029 before T030–T032; T035 before T036).
- Core rules/helpers before platform rendering; model/geometry before renderer integration; renderer integration before capture/acceptance.
- `Source` files that share `src/platform/platform_render.c` (T012/T013, T016–T019, T022, T037/T038) are sequential, not parallel.
- Stage acceptance gates are hard: T015 blocks T016+; T025 blocks T026+.

### Parallel Opportunities

- Setup: T002, T003, T004 are independent after T001.
- Foundational: T005 then T006/T007 sequential due to test-first.
- US1: T011 (`platform_models.c/.h`) and T012 (`platform_render.c` ground/pass) can run in parallel after T010; T013 follows T012; T014 validation after all implementation.
- US4 Stage 2: T020/T021 touch core/test files and can overlap US2 UI work; T022 (`platform_render.c`) and T023 (`platform_models.c`) can run in parallel once their prerequisites are complete.
- US3: T030 (`goldfish_ctx.h/.c`, `audio_events.h`) and T031 (`enemy.h/.c`) are parallel; T034 audio asset/voice and T036 wood helper (`wood_gathering.*`) are disjoint from theft/sim files and can run in parallel after their prerequisite enum/fields/test tasks complete.
- Polish: T043 (`docs/art-direction.md`) and T044 (`assets/*/CREDITS.md` + provenance/determinism audit) run in parallel; T045 runs last.

---

## Parallel Example: User Story 1

```bash
# After gap review (T008) and red decor tests (T009):
Task: "T010 Extend src/core/decor_layout.h/.c with layered phases, ridge, fern"
# After T010, these two independent files can proceed together:
Task: "T011 [P] [US1] Add ridge/fern models and 32 embers/12 smoke in src/platform/platform_models.c/.h"
Task: "T012 [P] [US1] Extend visual ground to ±44 and integrate decor/pass/fallback in src/platform/platform_render.c"
# Then T013 atmosphere/framing in platform_render.c, then T014 captures/evidence, then T015 gate.
```

## Parallel Example: User Story 2 + User Story 4 (Stage 2)

```bash
# After Stage 1 acceptance (T015):
Task: "T016 [US2] Add shared ember UI helpers"
# Core bundle work can overlap UI work:
Task: "T020 [US4] Add visual_bundle_sticks tests"
# After T019 and T021, disjoint platform files can proceed together:
Task: "T022 [P] [US4] Add current-mode indicator in src/platform/platform_render.c"
Task: "T023 [P] [US4] Polish hero carried bundle in src/platform/platform_models.c"
# Then T024 capture timeline and T025 Stage 2 acceptance gate.
```

## Parallel Example: User Story 3 (Stage 3)

```bash
# After Stage 2 acceptance (T025) and test tasks T026/T028/T029:
Task: "T030 [P] [US3] Add FeedbackState and AUDIO_CUE_THEFT enum"
Task: "T031 [P] [US3] Add EnemyTickResult catch detection in src/core/enemy.c/.h"
# After T030, disjoint audio/wood work can overlap theft core/sim:
Task: "T034 [P] [US3] Add theft.wav, PCM regeneration and 7th voice"
Task: "T036 [P] [US3] Implement wood_interact_target and flash hooks"
# Then T032 theft module, T033 sim wiring, T035/T037/T038 cues/UI, T039 timeline,
# T040 captures/evidence, T041 determinism/perf/fallback, T042 Stage 3 gate.
```

---

## Implementation Strategy

### MVP First (Stage 1 — US1 Only)

1. Complete Phase 1 Setup (T001–T004) and Phase 2 Foundational (T005–T007).
2. Do T008 gap review first, then US1 implementation/tests T009–T014.
3. **STOP and VALIDATE**: Run T014/T015; compare captures against M8 baseline and all six references; verify three depth layers, fire anchor, framing, determinism, fallback smoke-check, and unchanged gameplay/EGM.
4. Do not start Stage 2 until Stage 1 is accepted in `evidence.md`.

### Stage 2 Increment (US2 + US4 view/UI)

5. Complete US2 skin/menu/HUD/pause/game-over (T016–T019) and US4 bundle formula/mode indicator/bundle geometry (T020–T023).
6. Extend `NF_CAPTURE_M9` timeline (T024), run T025 Stage 2 acceptance gate, update credits/art-direction/evidence, explicitly accept Stage 2 before Stage 3.

### Stage 3 Increment (US3 gameplay + final validation)

7. Balance/shape tuning (T026–T027), enemy catch/feedback/theft/audio (T028–T034), interaction target/cues/prompts/feedback (T035–T038), capture timeline (T039), full captures/evidence (T040), determinism/freeze/perf/fallback (T041), Stage 3 acceptance gate (T042).
8. Complete Polish (T043–T045): docs, provenance/credits audit, whole-feature quickstart validation and final evidence checklist.

### Parallel Team Strategy

1. Team completes Setup + Foundational together.
2. After Stage 1 acceptance, one developer handles US2 UI while another can prepare US4 core bundle tests/implementation (T020–T021); renderer work sequences through `platform_render.c`.
3. After Stage 2 acceptance, split core theft/sim (`T030–T033`) from audio/wood/prompt platform work (`T034–T038`) where files are disjoint, keeping tests-first and renderer-file sequencing.
4. Bring all work together for T039–T045 capture, determinism, performance, fallback, provenance, and quickstart validation.

---

## Notes

- `[P]` tasks use different files and have no dependency on an incomplete task; tasks touching `src/platform/platform_render.c` or `tests/test_m9_polish.c` are intentionally sequential.
- `[Story]` labels map tasks to `spec.md` user stories for traceability.
- Stage gates are hard: T015 (Stage 1) must pass before T016; T025 (Stage 2) must pass before T026.
- No task may write EGM state from presentation; all UI/scene/model/capture paths read `ElephantState`/`GoldfishContext` through `const` pointers, never call `CoreRng`/wall clock in presentation, and never allocate heap in `src/core/` or `src/platform/`.
- All new visual geometry stays deterministic fixed-count procedural GX with no new textures unless a contract amendment is approved; `theft.wav` is the only new asset and must carry documented CC0/derived provenance.
- `assets/inspirations/*.jpeg` remain aesthetic-only and are never loaded, shipped, or copied.
- Real-Wii status must be recorded honestly as `PASS` (with hardware evidence) or `PENDING` (as in M7/M8); never inferred from Dolphin.
- Do not commit changes unless the user asks; when commits are requested, keep Stage 1, Stage 2, Stage 3, and Polish as separate increments.
- Stop at each stage checkpoint to validate the story independently before starting the next stage.
