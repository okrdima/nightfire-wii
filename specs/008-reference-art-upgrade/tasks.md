---
description: "Task list for M8 — Reference Art Upgrade"
---

# Tasks: M8 — Reference Art Upgrade

**Input**: Design documents from `/specs/008-reference-art-upgrade/`

**Prerequisites**: `plan.md` (required), `spec.md` (required), `research.md`, `data-model.md`, `contracts/`, `quickstart.md`

**Tests**: Included because FR-078/SC-044 require host/boundary regression checks and the plan/research define updated and new host tests. Write the listed test tasks before their paired implementation tasks and verify they fail first where applicable.

**Organization**: Tasks are grouped by user story to enable independent implementation and testing. The requested stage gates are enforced in the dependency order: Stage 1 (US1 + US2) is accepted before Stage 2 (US3 + US4) begins.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies)
- **[Story]**: Which user story this task belongs to (e.g., US1, US2, US3, US4)
- Include exact file paths in descriptions

## Path Conventions

- Single project: `src/core/`, `src/platform/`, `tests/`, `tools/`, `docs/`, `assets/`, `specs/`, and root `Makefile`.

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Establish the M8 baseline, diagnostic showcase build target, and documentation/provenance foundations.

- [X] T001 Verify the pre-M8 baseline using `specs/008-reference-art-upgrade/quickstart.md` §1: run `env -u DEVKITPPC -u DEVKITPRO make test` and `make check-boundary`; confirm 177 tests pass, 0 failed, and guards report `PASS (3/3)` before changing code.
- [X] T002 [P] Extend `Makefile` with a `capture-showcase` target that builds `build-showcase/nightfire_wii_showcase.dol` using `EXTRA_CFLAGS=-DNF_CAPTURE -DNF_CAPTURE_SHOWCASE`, matching the existing `capture` target; add `build-showcase` to both clean rules and add the target to `make help`. Shipping `make all` must not define `NF_CAPTURE` or `NF_CAPTURE_SHOWCASE`.
- [X] T003 [P] Update `docs/art-direction.md` to record the M8 guardrail clarification (deterministic fixed-count procedural GX vertex emission allowed; dynamic mesh buffers, loaders, heap allocation, and retained mutable mesh banks remain banned) and the fixed stage order (Stage 1 hero + enemy before Stage 2 campfire + lighting + environment).
- [X] T004 [P] Update `assets/visual/CREDITS.md` with an inspiration-provenance note stating `assets/inspirations/*.jpeg` are aesthetic reference only, are never loaded/shipped/copied, and third-party assets remain `None`.

**Checkpoint**: Baseline recorded, showcase build target defined, and documentation/provenance guardrails in place.

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Shared palette extension, host test suite scaffold, and faceted mesh primitive library required by every visual story.

**⚠️ CRITICAL**: No user story work can begin until this phase is complete.

- [X] T005 Extend `src/core/visual_theme.h` and `src/core/visual_theme.c` by appending 15 roles after the unchanged M7 roles 0..16, with exact RGBA values: `HERO_PARKA=0xD96B2BFF`, `HERO_COLLAR=0xE8B56AFF`, `HERO_TROUSER=0x4B4B33FF`, `HERO_BOOT=0x2B1D14FF`, `HERO_PACK=0x6E4B2AFF`, `HERO_BEDROLL=0xC9B48CFF`, `HERO_SKIN=0xC98F6BFF`, `HERO_CAP=0x7E3A1CFF`, `ENEMY_STONE=0x2A2E3AFF`, `ENEMY_STONE_DARK=0x161A24FF`, `PINE_LIGHT=0x244230FF`, `PINE_DARK=0x132A20FF`, `BARK=0x33241AFF`, `ASH=0x1E1B1DFF`, `SMOKE=0x6B707AFF`; set `VISUAL_ROLE_COUNT == 32` and `sizeof(VisualPalette) == 128`, preserving existing helpers' invalid-role behavior.
- [X] T006 Update `tests/test_m7_visual_identity.c` palette pins to `VISUAL_ROLE_COUNT == 32` and `sizeof(VisualPalette) == 128`; create `tests/test_m8_reference_art.c` with `nf_suite_m8_reference_art_run()` and register it in `tests/test_main.c` after the M7 suite; add assertions pinning all 32 role values and confirming roles 0..16 match M7 exactly.
- [X] T007 Create `src/platform/platform_mesh.h` and `src/platform/platform_mesh.c` per `specs/008-reference-art-upgrade/contracts/platform-interface.md` §1: define `PlatformDrawCtx` (with `anim_tick`, camera right/up/fwd basis, `bound_tex`, `textured`, `walk_phase`), `platform_mesh_ctx_init()`, `platform_mesh_bind()` one-entry cache, `platform_mesh_shade()`, `platform_mesh_box()`, `platform_mesh_frustum()`, `platform_mesh_cone()`, `platform_mesh_prism()`, `platform_mesh_wedge()`, and `platform_mesh_billboard()`. Emit `POS/NRM/CLR0/TEX0` in the exact M7 order, flat face normals, full-tile/planar UVs, culling NONE, fixed loop bounds, and no heap/dynamic buffers.
- [X] T008 Extend `src/platform/platform_mesh.c`/`.h` with `platform_mesh_rock()`: a fixed-template irregular faceted rock polyhedron with deterministic jitter selected by `salt` (using core `visual_hash2`/`visual_hash32`, never `CoreRng`), flat per-face normals, and fixed vertex-count emission.

**Checkpoint**: Palette, host test scaffold, and mesh emitter library are ready; all four user stories can now build on them.

---

## Phase 3: User Story 1 — Stage 1: Hero reads as the lantern-carrying woodsman (Priority: P1) 🎯 MVP

**Goal**: Replace the box-stack player with an original faceted woodsman (cap, orange parka/collar, olive trousers/boots, backpack + bedroll, carried wood bundle, hand lantern) while preserving facing, carry-state presentation, lantern subordination, and gameplay.

**Independent Test**: Capture hero front/3/4/side/back close-ups plus a normal gameplay chase frame from `capture-showcase`/`capture`; verify the quickstart §6.1 checklist, hero host tests, boundary guards, and unchanged gameplay/EGM pins.

### Tests for User Story 1

- [X] T009 [US1] Add `visual_bundle_sticks()` tests to `tests/test_m8_reference_art.c` covering `(0,8)->0`, `(1,8)->1`, `(4,8)->2`, `(8,8)->4`, `(99,8)->4`, `(0,0)->0`, `(5,0)->0`, `(1,1)->1`, always-in-`[0,4]` monotonicity for limits 1..16, and deterministic repeated calls; verify they fail before T010.

### Implementation for User Story 1

- [X] T010 [US1] Add `visual_bundle_sticks()` declaration to `src/core/visual_motion.h` and pure integer implementation to `src/core/visual_motion.c`: return `0` if either argument is `0`; clamp count to limit; return `1` when limit is `1`; otherwise return `1 + ((carried - 1) * 3) / (limit - 1)` (result `0..4`, no overflow for carry limits through 64, no state/heap/RNG/wall clock).
- [X] T011 [P] [US1] Extend `tools/bake_textures.c` with original procedural 16x16 tiles `PARKA` (orange cloth weave/stitches), `TROUSER` (olive weave), and `PACK` (worn canvas/leather grain), each `w*h*4 = 1,024` bytes with baker self-checks; append `PLATFORM_TEX_PARKA`, `PLATFORM_TEX_TROUSER`, `PLATFORM_TEX_PACK` to `src/platform/platform_textures.h`; add matching size checks/descriptors in `src/platform/platform_textures.c`; run `make textures` to regenerate `src/platform/platform_textures_data.h` without changing existing 11 arrays. `PLATFORM_TEX_COUNT` becomes `14` at this Stage 1 point.
- [X] T012 [US1] Create `src/platform/platform_models.h` and `src/platform/platform_models.c` with `platform_models_player_lamp_world()` (exact M7 side/fwd/y math and output anchor shared by mesh, glow, and `GX_LIGHT1`), `platform_models_hero_opaque(ctx, es, gc)`, and `platform_models_hero_glow(ctx, gc)`; compose the faceted hero from `platform_mesh` primitives (two boots, olive legs, layered orange parka torso, collar/hood ring, head + nose wedge, cap crown + brim wedge, arms/gloves, backpack + flap, horizontal bedroll prism, 0..4 carried bundle sticks from `visual_bundle_sticks(gc->carried_count, es->balance.carry_limit)` with optional `carried_kinds[]` tinting, lantern cage/core) using palette roles and Stage 1 textures; read `gc`/`es` only as `const`, never write EGM.
- [X] T013 [US1] Add transient presentation-only walk tracking to `PlatformVisualState` in `src/platform/platform_render.c` (`walk_phase`, `last_player_x`, `last_player_z`, `walk_valid`) and initialize/reset it on init and screen/session changes; in `platform_render_tick`, accumulate `walk_phase` only from read-only player position delta while `flow.screen` is playing (paused/game-over freeze; menu keeps no player tracking), and pass it to the draw context.
- [X] T014 [US1] Wire the hero into `src/platform/platform_render.c`: build/init `PlatformDrawCtx` from camera basis, `anim_tick`, and `walk_phase`; reset texture bind cache per pass; call `platform_models_hero_opaque()` in the opaque pass and `platform_models_hero_glow()` in the additive pass only on gameplay screens (never menu); replace duplicate `player_lamp_world` math with `platform_models_player_lamp_world()` for both `GX_LIGHT1` and glow; preserve `PLATFORM_LAMP_RADIUS == 6.5f`, `PLAYER_LAMP_INTENSITY_FRAC == 0.55f`, strict subordination below lit campfire flicker, and zero lantern on menu; leave fallback path untouched when `textures_ok == false`.
- [X] T015 [US1] Add the compile-time-only hero orbit camera window to `src/platform/platform_render.c` under `#ifdef NF_CAPTURE_SHOWCASE` (fixed tick window(s) during gameplay showing the player front/3/4/side/back at close range); override only presentation camera position/look, never EGM state; compile out completely of shipping `make all` and standard `make capture`; record chosen tick window constants for evidence.
- [X] T016 [US1] Validate US1 independently: run `env -u DEVKITPPC -u DEVKITPRO make test` and `make check-boundary`; build `make all`, `make capture`, `make capture-showcase`; capture hero front/3/4/side/back + gameplay frames per `specs/008-reference-art-upgrade/quickstart.md` §6.1; verify all hero checklist items including bundle 0..limit behavior and lantern subordination; update `assets/visual/CREDITS.md` with Stage 1 hero textures/geometry and record provisional hero results in `specs/008-reference-art-upgrade/evidence.md`.

**Checkpoint**: Hero is independently testable and reviewable; enemy work can proceed on top of the shared `platform_models`/`platform_render` modules.

---

## Phase 4: User Story 2 — Stage 1: Enemies read as rock-golem shadows with ember eyes (Priority: P1)

**Goal**: Replace the two-box enemy with a faceted rock-golem (head/brow, torso, asymmetric shoulders, arms, legs, back plates) with deterministic per-slot variation, player-facing ember eyes, and clean destruction, without altering enemy behavior.

**Independent Test**: Capture a close-up enemy turnaround (front/3/4/side/back) plus gameplay frames with enemies in and out of firelight; verify quickstart §6.2 checklist, destroyed-slot cleanup, determinism, and unchanged enemy/core tests.

### Implementation for User Story 2

- [X] T017 [US2] Extend `tools/bake_textures.c` with original procedural 16x16 `GOLEM` tile (cool dark stone grain with sparse warm ember-fissure pixels, 1,024 bytes/self-check); append `PLATFORM_TEX_GOLEM` to `src/platform/platform_textures.h` and add size validation/descriptor in `src/platform/platform_textures.c`; run `make textures` to regenerate `src/platform/platform_textures_data.h` with existing arrays unchanged (`PLATFORM_TEX_COUNT == 15` after this Stage 1 task).
- [X] T018 [US2] Extend `src/platform/platform_models.h`/`.c` with `platform_models_enemies_opaque(ctx, es)` and `platform_models_enemy_eyes(ctx, es, gc)` per `contracts/platform-interface.md` §2: build each alive enemy as a faceted rock golem (two feet/legs, hunched irregular rock torso, head rock + brow wedge + jaw plane, asymmetric shoulder boulders, upper/forearm rock limbs, 2–3 back plates) from `platform_mesh` primitives and `ENEMY_STONE`/`ENEMY_STONE_DARK`/`GOLEM`; derive scale (0.90..1.12), shoulder asymmetry, plate offsets/yaw, and arm lean from `visual_hash2(slot_index, salt)`; face body yaw and both additive ember-eye anchors toward player `(dx,dz)` with a safe default when coincident; skip all opaque/glow geometry when `!e->alive`; never cull by light radius; read EGM inputs as `const` only.
- [X] T019 [US2] Wire enemies into `src/platform/platform_render.c` opaque and additive passes using the shared draw context: call `platform_models_enemies_opaque()` during gameplay (not menu), and `platform_models_enemy_eyes()` in the additive pass for every alive enemy regardless of light radius; preserve destroyed-slot cleanup, existing enemy spawn/movement/harassment behavior, draw order, and fallback path.
- [X] T020 [US2] Add the compile-time-only enemy orbit camera window to `src/platform/platform_render.c` under `#ifdef NF_CAPTURE_SHOWCASE`: choose a gameplay tick window with a known alive enemy slot and orbit its position front/3/4/side/back, overriding only presentation camera/look, compiled out of shipping/capture; record constants for evidence.
- [X] T021 [US2] **Stage 1 acceptance gate** — validate US1 + US2 together per `quickstart.md` §6: run host tests and boundary guards, build all three Wii targets, capture enemy turnaround + multiple-enemy gameplay frames, verify hero + enemy checklists, confirm zero visible destroyed-enemy remnants, compare two cold-boot runs for identical Stage 1 frames, confirm EGM pins/M1-M6 tests unchanged, update `assets/visual/CREDITS.md` with Stage 1 enemy asset entries, and record Stage 1 acceptance in `specs/008-reference-art-upgrade/evidence.md`. **Do not start Stage 2 (T022+) until Stage 1 is accepted.**

**Checkpoint**: Stage 1 is independently accepted; Stage 2 work may now begin.

---

## Phase 5: User Story 3 — Stage 2: Hero campfire and forest clearing carry the reference composition (Priority: P2)

**Goal**: Upgrade the campfire (faceted stone ring, chunky crossed logs, coal/ash, layered angular flame, embers, smoke, halo) and environment (dense pine perimeter, boulders, fallen logs, grass, bushes, mushrooms, lantern posts, faceted pickup props) while keeping the clearing playable and layout deterministic.

**Independent Test**: Capture campfire close-up, mode-select diorama, and gameplay chase; verify quickstart §7.2 checklist, decor tests/invariants, same-seed stability, and unchanged gameplay/core RNG.

### Tests for User Story 3

- [X] T022 [P] [US3] Update `tests/test_m7_visual_identity.c` pins to M8 values (`MAX_DECOR == 160`, `DECOR_TARGET_COUNT == 144`, `DECOR_KIND_COUNT == 7`, `sizeof(DecorInstance) == 20`, unchanged `DECOR_INNER_CLEAR_RADIUS == 6.0f`, `DECOR_PROP_CLEARANCE == 2.5f`, `DECOR_MIN_SPACING == 1.6f`, `DECOR_EDGE_MARGIN == 1.0f`, `DECOR_MAX_ATTEMPTS == 24`); add decor tests to `tests/test_m8_reference_art.c` for determinism (same seed byte-identical, different seed differs), bounds, fire keep-out, active-prop clearance, min spacing, kind/variant/active/yaw/scale ranges, lantern cap `<= 4`, menu `props == NULL, half == 30` full 48-pine ring across all quadrants, fallen logs only outside inner band, inner-band kinds restricted to grass/mushroom/rock, capacity edges `0/1/8/48/MAX_DECOR` with unused entries zero/`active=0`, and no writes outside `out[0..cap)`. Verify they fail before T023.

### Implementation for User Story 3

- [X] T023 [US3] Extend `src/core/decor_layout.h` and `src/core/decor_layout.c` with `MAX_DECOR 160`, `DECOR_TARGET_COUNT 144`, `DECOR_PINE_RING_COUNT 48`, `DECOR_PINE_RING_MIN_FRAC 0.68f`, `DECOR_PINE_RING_MAX_FRAC 0.94f`, and appended `DECOR_FALLEN_LOG` (`DECOR_KIND_COUNT == 7`, `DecorInstance` layout unchanged); implement Phase A deterministic angular-sector pine ring around `[0.68,0.94]*world_half_size` with sector-confined hash jitter and retry rules, then Phase B mixed outer/mid/inner scatter with inner band restricted to grass/mushroom/low rock, no pines/logs/lanterns in inner band, lantern cap 4, and all existing bounds/keep-out/prop-clearance/spacing invariants; zero-fill `out[0..cap)`, clamp `prop_count`, handle `out == NULL`/`cap == 0`/`props == NULL`, and use no EGM writes, `CoreRng`, heap, or wall clock.
- [X] T024 [P] [US3] Extend `tools/bake_textures.c` with original procedural tiles: 16x16 `BARK`, `PINE`, `ASH` (1,024 bytes each) and 32x32 hard-edged angular `FLAME` silhouette and soft wispy `SMOKE` (4,096 bytes each) with non-empty alpha and transparent borders; add baker size/alpha self-checks; append `PLATFORM_TEX_BARK`, `PLATFORM_TEX_PINE`, `PLATFORM_TEX_ASH`, `PLATFORM_TEX_FLAME`, `PLATFORM_TEX_SMOKE` to `src/platform/platform_textures.h` and validation/descriptors in `src/platform/platform_textures.c`; run `make textures` to regenerate `src/platform/platform_textures_data.h`; final `PLATFORM_TEX_COUNT == 20`, existing arrays unchanged, total static texture data `67,648` bytes (`52,288 + 7*1,024 + 2*4,096`).
- [X] T025 [US3] Extend `src/platform/platform_models.h`/`.c` with campfire presentation per `contracts/platform-interface.md` §2: `platform_models_campfire_opaque(ctx)` (low faceted ash disc, 10–12 irregular hash-varied faceted stone-ring boulders at radius ~1.05–1.25, 4–5 chunky tapered crossed/leaned logs with bark/charred ends and coal faces using `ASH`/`BARK`/`WOOD*`), `platform_models_campfire_smoke(ctx, intensity)` (~10 slow alpha billboards rising from above the flame using `TEX_SMOKE`, fading out), and `platform_models_campfire_additive(ctx, intensity)` (3–4 layered angular `TEX_FLAME` cutouts + faceted hot core, 24 ember billboards on deterministic loops, 1–2 additive `TEX_GLOW` halo layers); clamp `intensity` to `[0,1]` locally, derive all motion/flicker from `ctx->anim_tick` + intensity, keep a coherent low-ember/coal floor as fuel approaches zero, and never write `gc->campfire_light`.
- [X] T026 [US3] Extend `src/platform/platform_models.h`/`.c` with environment geometry per `contracts/visual-assets.md` §3: `platform_models_decor_opaque(ctx, decor, count)` for all 7 `DecorKind` values (tiered trunk + 3–4 conical pine frustums with yaw offsets, faceted bush lumps, 1–3 boulder rock clusters, tapered fallen log with cut end, crossed grass blade fins, stem + cone mushroom, lantern post/bracket/cage), `platform_models_decor_glows(ctx, decor, count)` aligning lantern glow to its cage, and `platform_models_props(ctx, es)` rendering active `StaticProp` pickups as faceted branch/log segments with pale cut ends; skip unknown kinds/inactive props safely and read EGM as `const`.
- [X] T027 [US3] Integrate Stage 2 geometry and smoke into `src/platform/platform_render.c` per `contracts/platform-interface.md` §5: in opaque pass call campfire opaque, decor opaque (using regenerated 144-instance layout), and props only when not menu (campfire/decor are visible on menu); add a separate alpha smoke pass after opaque and before additive using `GX_BM_BLEND` (`SRCALPHA`, `INVSRCALPHA`), depth test `LEQUAL`, depth write off, lighting/fog handled consistently, drawing campfire smoke on both menu and gameplay; call campfire additive and decor lantern glows in the existing additive pass; keep 2D UI after 3D with fog disabled, keep fallback path unchanged when `textures_ok == false`, and preserve all existing M7 pass/lantern rules.
- [X] T028 [US3] Add the compile-time-only campfire orbit close-up camera window to `src/platform/platform_render.c` under `#ifdef NF_CAPTURE_SHOWCASE` (fixed tick window orbiting `(0,0,0)` at close range; compiled out of shipping/capture, presentation-only); record constants for evidence.
- [X] T029 [US3] Validate US3 independently before lighting polish: run host tests and boundary guards; build `make all`, `make capture`, `make capture-showcase`; capture Stage 2 campfire close-up, mode-select diorama, and gameplay chase to provisional files under `specs/008-reference-art-upgrade/captures/`; verify quickstart §7.2 campfire/environment checklist including all categories and open playable center; update `assets/visual/CREDITS.md` with Stage 2 textures/geometry; record provisional results in `evidence.md`.

**Checkpoint**: Campfire and environment composition is functional and independently testable; lighting/atmosphere tuning may now refine it.

---

## Phase 6: User Story 4 — Stage 2: Lighting and atmosphere sell warm firelight against cold night (Priority: P2)

**Goal**: Tune fixed-function GX lighting, fog, vignette, emissive/smoke balance, and frozen-screen behavior so the warm firelit center contrasts with deep cool blue-black night while hero, pickups, enemies, and HUD stay readable across all screens and fuel states.

**Independent Test**: Capture gameplay, mode-select, pause, and game-over frames at high/medium/low fuel plus fallback; verify quickstart §7.1–§7.3 and §8–§10 determinism, 60 Hz performance, and fallback requirements.

### Implementation for User Story 4

- [X] T030 [US4] Tune lighting/fog/vignette constants in `src/platform/platform_render.c`: strengthen warm orange/amber `GX_LIGHT0` firelight against cool blue-black ambient, deepen linear fog start/end falloff and vignette balance, and verify faceted normals/shades read as distinct planes; keep exactly two hardware lights (`GX_LIGHT0` campfire, `GX_LIGHT1` lantern), keep `GX_LIGHT1` radius `6.5`/fraction `0.55`/strictly below campfire flicker and zero on menu, refresh lights/fog every frame, disable fog before 2D UI, and add no shadows/AO/bloom/volumetric effects.
- [X] T031 [US4] Tune emissive/smoke/campfire atmosphere balance in `src/platform/platform_models.c` and `src/platform/platform_render.c`: keep fires/embers/smoke/glow visible without obscuring HUD, pickups, hero, or active enemies; ensure smoke is alpha-blended and does not glow/additive-wash, glow layers do not fill the screen, darkness silhouettes remain discernible, and campfire stays the brightest visual anchor whenever lit; preserve deterministic `anim_tick`/hash motion.
- [X] T032 [US4] Audit and fix screen-state animation/freeze behavior in `src/platform/platform_render.c` and `src/platform/platform_models.c`: `anim_tick` advances only on menu/playing, paused and game-over scenes freeze camera/hero/walk phase/embers/smoke/flames/vignette, menu orbit renders campfire + smoke + full forest backdrop with no session entities/player lantern light, and resume continues deterministically.
- [X] T033 [US4] Run determinism and 60-second maximum-entity performance validation per `quickstart.md` §8–§9: compare two cold-boot runs for identical overlapping frames and frozen pause frames; run max-enemy/prop/spark/144-decor session in Dolphin with OSD and record backend/resolution/frame samples; if pressure appears, apply only the documented presentation degradation order in `src/platform/platform_render.c`/`platform_models.c` (decor `144→112→88`, ground `16→12`, embers `24→12`, smoke `10→6`, secondary glow layer), never reducing gameplay entities/alive enemies, then re-verify determinism and readability.
- [X] T034 [US4] Verify and fix the fallback path: audit `src/platform/platform_render.c` so `textures_ok == false` takes only `draw_flat_scene` + primitive HUD and never calls M8 textured model functions; create/run a temporary diagnostic fallback build (do not ship the force-fallback flag) through menu → gameplay → pause → game-over; confirm no crash/garbage/uninitialized reads; record method/results in `evidence.md`.
- [X] T035 [US4] **Stage 2 final acceptance** — complete the required deterministic capture matrix under `specs/008-reference-art-upgrade/captures/` (`s2_` prefix): campfire close-up, gameplay chase, mode select, pause, game over, low-fuel frame, fallback diagnostic; verify quickstart §7.1–§7.3 and SC-041..SC-045; run full host/boundary/build regression; confirm Stage 1 acceptance in `evidence.md` predates Stage 2; finalize `evidence.md` with build hashes, actual frame numbers, checksums/pixel diffs, performance details, fallback results, provenance confirmation, and real-Wii status marked pass or `pending`.

**Checkpoint**: Stage 2 is fully accepted as a unit after Stage 1; all FR-064..FR-078 acceptance evidence exists.

---

## Phase 7: Polish & Cross-Cutting Concerns

**Purpose**: Final documentation, provenance, and whole-feature quickstart verification.

- [X] T036 [P] Finalize `docs/art-direction.md` with M8 implementation notes (palette roles, faceted model families, stage order, reference-inspiration-only provenance) and confirm the guardrail wording matches `specs/008-reference-art-upgrade/contracts/visual-assets.md` §4.
- [X] T037 [P] Perform the provenance audit against `assets/visual/CREDITS.md` and the tree: confirm every M8 texture and geometry class is credited, `Third-party assets: None` is accurate, `assets/inspirations/*.jpeg` are not loaded or copied into `src/`/`assets/visual/`/generated headers, and `make textures` is deterministic; fix any documentation gaps.
- [X] T038 Run the whole-feature validation in `specs/008-reference-art-upgrade/quickstart.md`: `env -u DEVKITPPC -u DEVKITPRO make test`, `make check-boundary` (PASS 3/3), repeat `make textures` byte-identical check, `make all`, `make capture`, `make capture-showcase`; confirm existing EGM layout pins and M1–M7 tests remain green, all M8 tests pass, and update `evidence.md` with final verification results.

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: No dependencies — can start immediately.
- **Foundational (Phase 2)**: Depends on Setup (T001–T004) and blocks all user stories.
- **US1 (Phase 3)**: Depends on Foundational completion.
- **US2 (Phase 4)**: Depends on US1 completion because it extends the shared `platform_models`/`platform_render` files created in US1; within Stage 1, hero is delivered before enemy per plan order.
- **Stage 1 acceptance (T021)**: Must complete and record acceptance before any Stage 2 task (T022+).
- **US3 (Phase 5)**: Depends on Stage 1 acceptance (T021) because Stage 2 visuals must not block Stage 1 value.
- **US4 (Phase 6)**: Depends on US3 (T022–T029) since lighting/atmosphere tunes the campfire/environment passes.
- **Stage 2 acceptance (T035)**: Depends on US3 + US4 completion and Stage 1 acceptance.
- **Polish (Phase 7)**: Depends on US4/Stage 2 acceptance.

### Within Each User Story

- Tests are written first and must fail before the paired implementation: T009 before T010; T022 before T023.
- Shared helpers/textures before models; models before renderer integration; renderer integration before showcase/acceptance validation.
- `PlatformDrawCtx` and `platform_mesh` primitives must exist before any model task.
- Stage 1 hero/enemy showcase captures and credits updates occur before T021 acceptance; Stage 2 captures/credits/evidence occur before T035 acceptance.

### Parallel Opportunities

- Setup: T002, T003, T004 touch different files and can run in parallel after T001.
- US1: T011 (texture baker/enum/data header) can run in parallel with T009/T010 (core helper tests/implementation) because files do not overlap; T012+ depend on both helpers and textures.
- US3: T022 (host decor tests) and T024 (Stage 2 texture baker/enum/data header) touch different files and can run in parallel with T023 (decor implementation), subject to test-first ordering for T023.
- Polish: T036 (`docs/art-direction.md`) and T037 (`assets/visual/CREDITS.md` + provenance audit) can run in parallel; T038 runs last.
- Within `platform_models.c`/`platform_render.c`, all implementation tasks are sequential because they extend the same files.

---

## Parallel Example: User Story 1

```bash
# Independent work streams after Foundational (Phase 2):
Task: "T009 [US1] Add visual_bundle_sticks tests in tests/test_m8_reference_art.c"
Task: "T010 [US1] Implement visual_bundle_sticks in src/core/visual_motion.c/.h"
Task: "T011 [P] [US1] Add PARKA/TROUSER/PACK baked tiles and enum entries in tools/bake_textures.c and src/platform/platform_textures.*"

# After T010+T011:
Task: "T012 [US1] Create platform_models hero/lamp anchor implementation"
Task: "T013 [US1] Add presentation walk-phase tracking in platform_render.c"
```

## Parallel Example: User Story 3

```bash
# After Stage 1 acceptance (T021):
Task: "T022 [P] [US3] Add/decor pin tests in tests/test_m7_visual_identity.c and tests/test_m8_reference_art.c"
Task: "T024 [P] [US3] Add BARK/PINE/ASH/FLAME/SMOKE tiles and enum/data regeneration"

# After tests and decor implementation:
Task: "T023 [US3] Extend src/core/decor_layout.h/.c"
Task: "T025 [US3] Add campfire models to src/platform/platform_models.c/.h"
```

---

## Implementation Strategy

### MVP First (Stage 1 Hero Only — US1)

1. Complete Phase 1 Setup and Phase 2 Foundational.
2. Complete Phase 3 US1 (hero model + bundle helper + lantern anchor + hero capture/checklist).
3. **STOP and VALIDATE**: Run T016 hero validation independently; verify hero checklist, host tests, boundary guards, and unchanged gameplay.

### Stage 1 Increment (US1 + US2)

4. Complete Phase 4 US2 (rock-golem enemy + ember eyes + showcase turnarounds).
5. Run T021 Stage 1 acceptance gate; record Stage 1 evidence/credits; commit Stage 1 separately before starting Stage 2.

### Stage 2 Increment (US3 + US4)

6. Complete Phase 5 US3 (campfire, environment decor/props, smoke pass) and validate T029 independently.
7. Complete Phase 6 US4 (lighting/fog/vignette/atmosphere, freeze behavior, performance, fallback) and run T035 Stage 2 acceptance matrix.
8. Complete Phase 7 Polish (docs/provenance/full quickstart verification).

### Incremental Delivery

1. Stage 1 hero (US1) → independent hero validation/capture (MVP).
2. Stage 1 enemy (US2) → combined Stage 1 acceptance + separate commit (T021 gate).
3. Stage 2 campfire/environment (US3) → independent composition validation (T029).
4. Stage 2 lighting/atmosphere (US4) → combined Stage 2 acceptance + separate commit (T035 gate).
5. Polish → final provenance/docs/quickstart record (T036–T038).

---

## Notes

- `[P]` tasks use different files and have no dependency on incomplete tasks.
- `[Story]` labels map tasks to `spec.md` user stories for traceability.
- Stage gate is hard: T021 must pass before T022; Stage 1 must remain independently valuable without Stage 2.
- All presentation code reads EGM state through `const` pointers, never writes `ElephantState`/`GoldfishContext`, never uses `CoreRng`/wall clock, and never allocates heap in `src/core/` or `src/platform/`.
- Commit after each task or logical group, with Stage 1 and Stage 2 as separate committable increments.
- Stop at each checkpoint to validate the story independently before starting the next story.
