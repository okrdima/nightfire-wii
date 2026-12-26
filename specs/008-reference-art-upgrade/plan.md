# Implementation Plan: M8 — Reference Art Upgrade

**Branch**: `008-reference-art-upgrade` | **Date**: 2026-12-26 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `/specs/008-reference-art-upgrade/spec.md`

## Summary

M8 upgrades the existing Emberlight Low-Poly scene toward the reference
inspiration images (`assets/inspirations/`) as an original stylized Wii/GX
approximation, in two ordered stages:

1. **Stage 1 — Hero and enemies first.** Replace the box-stack hero with a
   faceted, lantern-carrying woodsman (cap, orange parka/collar, olive
   trousers/boots, backpack + bedroll, carried wood bundle, hand lantern) and
   replace the two-box enemy with a faceted rock golem (stone head/torso/
   shoulders/arms/legs, deterministic per-slot variation, ember eyes).
2. **Stage 2 — Campfire, lighting, and environment atmosphere.** Upgrade the
   campfire (faceted stone ring, chunky crossed logs, angular multi-layer
   flame, embers, smoke, halo), expand deterministic environment dressing into
   a dense pine perimeter with boulders, fallen logs, and grass tufts, and
   strengthen warm-firelight-vs-cool-night shading, fog, facet separation, and
   smoke/glow atmosphere.

The work stays presentation-only. No EGM fields, gameplay rules, balance,
saves, controls, or UI layout change. Pure visual rules extend the existing M7
core helpers (`visual_theme`, `visual_motion`, `decor_layout`), while all GX
geometry/data lives in new platform-only modules (`platform_mesh`,
`platform_models`) built from fixed, heap-free faceted primitive emitters and
new original baked textures. Verification uses host tests, boundary guards,
Wii builds, deterministic Dolphin captures (including a diagnostic showcase
capture build for hero/enemy turnarounds), and a 60 Hz performance check.

## Technical Context

**Language/Version**: C11 for core and platform (compiled with devkitPPC
`powerpc-eabi-gcc` for Wii; native macOS `clang` for host tests). Existing
C++17 build flags remain unchanged; no new C++ source.

**Primary Dependencies**: Existing `libogc`, `GRRLIB` 3D/GX path, `libfat`,
`aesndlib`; existing offline host texture baker (`tools/bake_textures.c`,
native clang). No new libraries, runtime loaders, model formats, or
downloaded assets.

**Storage**: No save-format or persistence change. New texture tiles are
baked at build/development time by `tools/bake_textures.c` into
`src/platform/platform_textures_data.h` as `static const` GX-tiled RGBA8
arrays. Platform presentation state remains file-static `.bss`; decor storage
grows from 96 to 160 `DecorInstance` entries (3,200 bytes).

**Testing**: Host unit tests with native clang
(`env -u DEVKITPPC -u DEVKITPRO make test`), boundary guards
(`make check-boundary`), Wii `.dol` builds (`make all`, `make capture`,
new `make capture-showcase`), and deterministic Dolphin frame captures plus
manual hardware review. Existing 177 host tests and EGM layout pins must stay
green.

**Target Platform**: Nintendo Wii via `libogc` + `GRRLIB`/GX fixed-function
pipeline, 640×480 4:3 reference display, fixed 60 Hz simulation/render target.
Host validation runs on macOS.

**Project Type**: Single project — C11 game core (`src/core/`) + Wii platform
layer (`src/platform/`) + host tests (`tests/`) + host asset bakers (`tools/`).

**Performance Goals**: Hold the existing 60 Hz simulation/render target in a
60-second maximum-entity session (max enemies, props, sparks, 144 decor
instances, smoke/glow layers) on Dolphin/real Wii without sustained frame
drops. Keep all geometry fixed-count and bounded; no per-frame heap, no
dynamic vertex buffers, no runtime model loading.

**Constraints**:
- `src/core/*` remains 100% hardware-free and deterministic (no heap, no
  wall clock, no `CoreRng` consumption, no EGM writes from presentation).
- `src/platform/*` remains free of `malloc`/`calloc`/`realloc`/`free`, reads
  EGM state through `const` pointers only, and stores only transient
  presentation state.
- EGM layout pins (`sizeof(ElephantState)==1268`,
  `sizeof(GoldfishContext)==5992`, `sizeof(BalanceConfig)==212`) and all M1–M7
  gameplay/UI/persistence behavior remain unchanged.
- Stage 1 (hero + enemy) must be independently reviewable and accepted before
  Stage 2 (campfire + lighting + environment) is accepted.
- Fixed-function GX limits: two hardware lights stay unchanged (`GX_LIGHT0`
  campfire, `GX_LIGHT1` player lantern); no soft shadows, AO, bloom, or
  volumetric smoke; 4:3 layout and pixel UI unchanged.
- All new models/textures are original project work (CC0-compatible) with
  provenance recorded; reference images are inspiration only and never
  shipped/copied.
- Lantern rule preserved: local lantern light is always strictly dimmer than
  the lit campfire and is black/off on player-less menu screens.
- Enemy readability preserved: every alive enemy is drawn regardless of light
  radius with visible ember eyes; destroyed slots leave no remnants.

**Scale/Scope**: One renderer/scene. About 2 new platform modules, 3 extended
core visual modules + 1 new pure helper, 9 new baked textures (7 new 16×16
tiles + 2 32×32 effect cutouts; final catalog in
contracts/visual-assets.md), 144 deterministic decor instances, fixed
actor/campfire part catalogs, one new diagnostic showcase build target, and
updated visual captures/tests. No new gameplay, screens, audio, or save data.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Gate | Evidence in plan | Status |
|-----------|------|------------------|--------|
| I. Elephant-Goldfish Separation | No new persistent/per-tick gameplay state; any new state classified before writing | `ElephantState` / `GoldfishContext` unchanged; all new geometry/pose/camera/animation state is transient platform presentation or pure core helper values (data-model §7) | PASS |
| II. Host-Testable Core Boundary | `src/core/*` stays hardware-free C11 and host-testable | Extended core modules use standard C11 only; no hardware headers; new palette/decor/bundle rules covered by native clang host tests | PASS |
| III. Deterministic 60 Hz Simulation | Presentation deterministic/tick-derived; no wall clock, no core RNG, no gameplay drift | All geometry variants, flame/ember/smoke motion, actoring, and showcase cameras derive from `anim_tick` + `visual_hash*`; core RNG unused; EGM read-only | PASS |
| IV. Hardware I/O Isolation | GX calls only in `src/platform/*` behind narrow interfaces | New `platform_mesh`/`platform_models` are platform-only; contracts define read-only inputs and no EGM writes | PASS |
| V. Milestone-Scoped Delivery | Independently testable increments, no regression of verified milestones | Explicit Stage 1 gate (hero + enemy) before Stage 2; host/boundary/capture/perf gates and M1–M7 regression checks in quickstart | PASS |

**Post-Design Re-Check (after Phase 1 artifacts)**: PASS. Design adds no
constitution violations; no Complexity Tracking entries are required. The M7
guardrail wording "no runtime mesh generation" is explicitly clarified (not
weakened) in the M8 visual-assets contract: fixed-count procedural GX vertex
emission is allowed; dynamic mesh buffers, loaders, and heap allocation remain
banned.

## Project Structure

### Documentation (this feature)

```text
specs/008-reference-art-upgrade/
├── plan.md              # This file (/speckit.plan command output)
├── research.md          # Phase 0 output — technical decisions and rationale
├── data-model.md        # Phase 1 output — visual entities, pins, state model
├── quickstart.md        # Phase 1 output — staged validation & capture guide
├── contracts/           # Phase 1 output — interface and asset contracts
│   ├── core-api.md
│   ├── platform-interface.md
│   └── visual-assets.md
├── checklists/
│   └── requirements.md  # Already created by /speckit.specify
└── tasks.md             # Phase 2 output (/speckit.tasks — not created here)
```

### Source Code (repository root)

```text
src/
├── core/                         # hardware-free deterministic core (no new gameplay)
│   ├── visual_theme.c/.h         # EXTEND: new hero/enemy/environment palette roles
│   ├── visual_motion.c/.h        # EXTEND: visual_bundle_sticks() carry presentation
│   ├── decor_layout.c/.h         # EXTEND: dense pine ring, fallen logs, 144-item layout
│   └── ... (all existing core modules unchanged)
├── platform/                     # Wii hardware/GX/presentation layer
│   ├── platform_mesh.c/.h        # NEW: faceted primitive emitters, facet shading,
│   │                             #      billboard emission, texture bind cache
│   ├── platform_models.c/.h      # NEW: hero/lantern, rock-golem enemies, campfire,
│   │                             #      smoke, decor/props geometry + glows
│   ├── platform_render.c/.h      # EXTEND: orchestration, lighting/fog tune, passes,
│   │                             #         showcase camera hook, new module calls
│   ├── platform_textures.c/.h    # EXTEND: new texture enum entries/binding checks
│   ├── platform_textures_data.h  # REGENERATE via tools/bake_textures.c
│   ├── platform_capture.c        # EXTEND only if showcase timeline needs hooks
│   ├── main.c                    # minimal capture-build hook if needed
│   ├── platform_ui.c/.h          # unchanged layout; vignette path reused
│   ├── platform_input.c          # unchanged (preserve committed D-pad fallback)
│   └── ... (audio/save unchanged)
└── ...
tests/
├── test_m7_visual_identity.c     # UPDATE: new palette/decor pins for M8
├── test_m8_reference_art.c       # NEW: M8 host tests (palette, decor, bundle)
├── test_main.c                   # REGISTER: nf_suite_m8_reference_art_run()
└── ... (M1–M6 suites unchanged)
tools/
└── bake_textures.c               # EXTEND: new original procedural texture tiles
docs/
└── art-direction.md              # UPDATE: M8 guardrail clarification/stage notes
assets/
└── visual/CREDITS.md             # UPDATE: new textures/geometry provenance
Makefile                          # EXTEND: capture-showcase target; textures unchanged
```

**Structure Decision**: Single-project repository. Core/platform separation is
retained: deterministic visual rules/pins that can be host-tested live in
`src/core/` (extending existing M7 modules rather than adding gameplay state);
all GX emission and asset bindings live under `src/platform/`. New platform
modules split geometry primitives (`platform_mesh`) from model/prop drawing
(`platform_models`) so `platform_render.c` remains the single orchestrator for
camera, lighting, passes, UI, and fallback. The offline baker and host tests
stay in their existing `tools/` and `tests/` locations.

## Implementation Strategy (Ordered Stages)

### Stage 1 — Hero and Enemy (required first, independently acceptable)

1. **Core visual rules**: extend `VisualRole`/palette with hero/enemy/environment
   roles; add `visual_bundle_sticks()`; keep existing 17 role values and EGM
   pins intact; update M7 pin tests and add M8 core tests.
2. **Mesh foundation**: add `platform_mesh` faceted primitive emitters (faceted
   box, tapered prism/frustum, cone/pyramid, wedge, hash-jittered rock,
   billboard) with flat normals, per-face shade, full-tile UVs, and cached
   texture binds. No heap, fixed vertex counts, direct GX emission.
3. **Hero and enemy textures**: extend `tools/bake_textures.c` with original
   parka/trouser/pack/bark/golem tiles (plus Stage 2 tiles or add them in
   Stage 2) and regenerate `platform_textures_data.h`; register new enum
   entries and size checks.
4. **Hero model**: replace box stack with faceted woodsman (cap, head, parka,
   collar, arms/gloves, olive trousers/boots, backpack + bedroll, carried wood
   bundle from `gc->carried_count`/`carried_kinds`, right-hand lantern aligned
   to shared `player_lamp_world()` anchor). Preserve facing clarity, lantern
   glow/light rules, and fallback.
5. **Enemy model**: replace two boxes with faceted rock golem (head/brow,
   torso, asymmetric shoulders, arms, legs, back plates) with deterministic
   per-slot variation and body-facing toward the player; keep additive ember
   eyes always drawn for alive enemies, none for destroyed slots.
6. **Stage 1 validation**: host tests + boundary guards + Wii build + Dolphin
   hero front/3/4/side/back, enemy turnaround, and gameplay captures using the
   new deterministic `capture-showcase` build. Stage 1 is accepted before
   Stage 2 changes land.

### Stage 2 — Campfire, Lighting, Environment Atmosphere

7. **Campfire upgrade**: faceted irregular stone ring, chunky crossed faceted
   logs/charred ends, ash bed, angular multi-layer flame cutouts + hot core,
   increased embers, additive halo(s), and a new alpha-blended smoke pass;
   all animation/fuel response derived from `anim_tick` and read-only
   `light_intensity`.
8. **Decor expansion**: extend `decor_layout` with a guaranteed 48-slot outer
   pine ring plus 96 mixed mid/inner items, `DECOR_FALLEN_LOG`, boulders,
   bushes, grass tufts, mushrooms, lantern posts; deterministic, bounds/
   keep-out/prop-clearance/spacing preserved; inner clear area/lanes remain
   open. Render faceted cones/pines, rock clusters, logs, blade tufts.
9. **Lighting and atmosphere tuning**: warm firelit center vs deeper cool
   blue-black night; facet normals/shades produce visible plane separation;
   tune fog start/end, lighting colors/intensities (without changing the
   two-light contract or lantern subordination rule), glow/smoke/ember
   visibility, vignette balance, and readability of hero/pickups/enemies/HUD
   across menu/playing/paused/game-over and fuel states. Upgrade pickup props
   to faceted logs/branches.
10. **Stage 2 validation**: full host/boundary/Wii/capture/determinism/
    performance suite, fallback path check, and final evidence record.

## Phase 0 / Phase 1 Outputs

- **Phase 0**: `research.md` — resolves the design decisions (mesh strategy,
  actor/campfire/environment design, texture additions, capture strategy,
  performance/degradation, staging, testing).
- **Phase 1**: `data-model.md`, `contracts/core-api.md`,
  `contracts/platform-interface.md`, `contracts/visual-assets.md`,
  `quickstart.md`.

## Complexity Tracking

No constitution violations or unjustified complexity. No entries required.
