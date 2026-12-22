# Implementation Plan: M7 — Visual Identity Pass

**Branch**: `007-visual-identity-pass` | **Date**: 2026-12-22 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/007-visual-identity-pass/spec.md`

## Summary

M7 gives Night Fire Wii its **Emberlight Low-Poly** presentation identity without
touching M1–M6 gameplay. The pass is deliberately split so the EGM boundary stays
intact and the visual rules stay host-testable:

1. **Pure core visual helpers** — new hardware-free C11 modules for the fixed
   palette (`visual_theme`), deterministic presentation math (`visual_motion`),
   deterministic non-gameplay decoration descriptors (`decor_layout`), and the
   original bitmap pixel typeface (`pixel_font`). They contain no EGM state, no
   heap, no wall-clock reads, and no gameplay RNG use. Host tests cover palette
   values, seed-stable decoration, camera/compass/flicker math, and glyph
   coverage.
2. **Platform-local presentation state** — a static `PlatformVisualState` in
   `src/platform/` holds the presentation tick, smoothed chase camera, menu
   orbit, and generated decoration array. It is never stored in
   `ElephantState`/`GoldfishContext`, never persisted, and never written back to
   core.
3. **Hero scene pass** — a composed campfire (stone ring, crossed logs, layered
   flame, embers, additive glow), textured ground/props/player/enemies, shadow
   enemy ember eyes, deterministic perimeter dressing, cool night fog, vignette,
   and firelight that follows the existing core `CampfireLight`.
4. **Pixel UI pass** — an original 5×7 bitmap typeface rendered at integer
   scales, styled HUD (fuel bar top-center, timer/best top-right, carried wood
   bottom-left), mode-select cards, pause/game-over panels, and a compass toward
   the campfire. All dynamic strings remain the existing core formatters and
   M6 menu labels.
5. **Camera and flow integration** — a soft-follow 3/4 chase camera while
   playing, a slow campfire orbit behind mode select, and frozen presentation
   while paused/game over. `platform_render_tick()` advances presentation once
   per fixed 60 Hz tick; `platform_render_frame()` remains read-only.
6. **Deterministic acceptance** — an optional fixed-tick capture build, Dolphin
   frame captures for the five required views, host/boundary regression runs,
   and a credits manifest proving all visual assets are original or licensed.

The visual rules, exact palette, module APIs, decor bands, screen composition,
and fallback behavior are pinned in [research.md](./research.md),
[data-model.md](./data-model.md), and `contracts/`.

## Technical Context

**Language/Version**: C11 (`-std=c11 -Wall -Wextra -Werror -ffp-contract=off` on
host tests; `-std=c11 -Wall -Wextra` on `devkitPPC`).

**Primary Dependencies**: Existing `libogc`/`WPAD`, `GRRLIB` 4.6.1 over `GX`,
`libfat`, and the M4 audio adapter. M7 adds no third-party runtime library and
loads no external font/texture files: textures and the pixel font are compiled
in as static read-only data. GX fixed-function lighting/fog/blending is used;
no shaders, render targets, or post-processing framework are required.

**Storage**: No save-format changes. M6's 24-byte v2 `"NFW2"` save remains the
only persisted data; M7 visual state and decoration are transient. Texture/font
data live in `.rodata`; generated decoration lives in platform `.bss`.

**Testing**: Existing zero-dependency host harness
(`env -u DEVKITPPC -u DEVKITPRO make test`) with a new
`tests/test_m7_visual_identity.c` suite registered from `tests/test_main.c`.
`make check-boundary` must stay 3/3. Dolphin/real-Wii visual checks and
deterministic frame captures are manual/emulator acceptance steps in
[quickstart.md](./quickstart.md).

**Target Platform**: Nintendo Wii (PowerPC Gekko, big-endian) with standard 4:3
output (640×480 reference layout); macOS host (arm64/x86_64) for pure-core tests.
16:9-specific layout is out of scope.

**Project Type**: Single game binary (`build/nightfire_wii.dol`) + host test
binary (`build/host/nightfire_host_tests`), plus an optional diagnostic
fixed-tick capture build.

**Performance Goals**: Hold the existing 60 Hz simulation/render target during a
60-second maximum-entity session. Fixed draw budget: one textured ground grid,
≤ 96 decor instances, 32 gameplay props, ≤ 8 enemies, ≤ 128 sparks, the hero
campfire, and 2D UI. All per-frame work is bounded, allocation-free, and uses
preloaded/static resources. If measured cost is too high, reduce decor count or
ground tessellation before changing gameplay.

**Constraints**: No writes to `ElephantState` or `GoldfishContext` from the
visual pass; no new EGM fields or layout changes; no heap calls in
`src/core/` or `src/platform/`; no hardware headers in `src/core/`; no
wall-clock or gameplay-RNG use for presentation; no copied reference assets;
all visual assets original or CC0/OFL with credits; M1–M6 behavior and tests
unchanged.

**Scale/Scope**: New core modules `visual_theme`, `visual_motion`,
`decor_layout`, `pixel_font`; new platform modules `platform_textures`,
`platform_ui`; substantial rewrite of `platform_render.c`; small `main.c`
boot/tick integration; optional capture build; one new host suite plus a
credits manifest and visual acceptance captures.

## Constitution Check

*GATE: Evaluated before Phase 0 research. Re-check after Phase 1 design.*

| # | Principle / Gate | Status | How the plan satisfies it |
|---|------------------|--------|---------------------------|
| I | Elephant-Goldfish Separation (NON-NEGOTIABLE) | ✅ PASS | M7 adds no EGM fields and changes no existing struct layout. Palette/motion/decor/font helpers are stateless pure functions; camera, animation phase, and the generated decor array live only in a static platform `PlatformVisualState`. Nothing visual is persisted or written into `ElephantState`/`GoldfishContext`. |
| II | Host-Testable Core Boundary (NON-NEGOTIABLE) | ✅ PASS | Palette values, deterministic hash/flicker/orbit/chase/compass math, decor generation, and the bitmap glyph table live in `src/core/*` with standard C11 only and are covered by native clang tests. Platform code only binds GX textures, draws, and owns presentation state. |
| III | Deterministic 60 Hz Simulation | ✅ PASS | Presentation advances on fixed ticks via `platform_render_tick()`, never wall-clock. Flicker/ember phases use a pure integer hash, decoration uses a private deterministic hash stream (not gameplay `CoreRng`), and camera smoothing uses a fixed per-tick factor. Pause/game-over freeze the presentation clock, so frames remain stable. |
| IV | Hardware I/O Isolation | ✅ PASS | GX/GRRLIB, texture objects, WPAD, SD, and screen I/O stay under `src/platform/*`. Core receives no hardware headers and the visual helpers do not reference EGM types except the read-only `StaticProp` list used for decor spacing. |
| V | Milestone-Scoped Delivery | ✅ PASS | M7 is presentation-only: no gameplay, balance, mode, flow, persistence, or control changes. M1–M6 host suites and boundary guards remain green; the M6 screens/strings/navigation are preserved and only visually skinned. |

**Result: PASS — no violations.**

## Project Structure

### Documentation (this feature)

```text
specs/007-visual-identity-pass/
├── spec.md
├── plan.md                              # This file
├── research.md                          # Phase 0 decisions & technical pins
├── data-model.md                        # Palette, structs, screen composition
├── quickstart.md                        # Host + Wii/Dolphin visual validation
├── checklists/
│   └── requirements.md                  # Spec quality checklist
└── contracts/
    ├── core-api.md                      # New pure-core visual module contracts
    ├── platform-interface.md            # Render/UI/texture/main integration
    └── visual-assets.md                 # Texture/font provenance + fallback
```

### Source Code (repository root)

```text
src/
├── core/
│   ├── visual_theme.h/.c                # NEW: Emberlight palette + integer colour helpers
│   ├── visual_motion.h/.c               # NEW: hash, flicker, orbit, chase, compass math
│   ├── decor_layout.h/.c                # NEW: deterministic non-gameplay decor descriptors
│   ├── pixel_font.h/.c                  # NEW: original 5×7 bitmap glyph table/measure
│   ├── balance_config.h                 # unchanged (M6 values)
│   ├── elephant_state.h/.c              # unchanged (M6 layout 1268)
│   ├── goldfish_ctx.h                   # unchanged (M6 layout 5992)
│   ├── sim.h/.c                         # unchanged (M6 gameplay order)
│   ├── game_mode.h/.c, game_flow.h/.c   # M6 modules, read-only for M7
│   ├── controls.h/.c, save_codec.*      # M6 modules, unchanged
│   ├── hud_format.*                     # existing formatters, unchanged
│   └── audio.*, enemy.*, ...            # M1–M4 modules, unchanged
└── platform/
    ├── platform_render.h/.c             # M7 scene, screen composition, camera tick
    ├── platform_textures.h/.c           # NEW: original pixel tiles → static GX textures
    ├── platform_textures_data.h         # NEW: generated const GX tile data
    ├── platform_ui.h/.c                 # NEW: pixel text/panel/compass drawing
    ├── platform_capture.h/.c            # NEW: NF_CAPTURE scripted input (empty in shipping)
    ├── main.c                           # boot render init + per-tick presentation advance
    ├── platform_input.c                 # M6 input mapping (unchanged)
    ├── platform_audio.c                 # M6 behavior unchanged
    └── platform_save.c                  # M6 behavior unchanged

tools/
└── bake_textures.c                      # NEW host-only original tile → GX data baker

tests/
├── test_m7_visual_identity.c            # NEW: palette, decor, motion, font
├── test_main.c                          # register M7 suite
└── test_*.c                             # existing M1–M6 suites (M6 suite added by M6)

assets/
└── visual/
    └── CREDITS.md                       # NEW: texture/font provenance manifest
```

**Structure Decision**: Extend the existing single-project `src/core` +
`src/platform` layout. Pure visual rules go in core (host-testable); all GX,
texture, font-drawing, and camera-state code stays in platform. No new
directories beyond `assets/visual/` and the existing `tools/`/`tests/` pattern.

## M6 Dependency and Reconciliation

M7 is layered after M6 and assumes these M6 contracts exist:

- `GoldfishContext.flow.screen` (`ModeSelect`, `Playing`, `Paused`, `GameOver`),
  `flow.mode_index`, `flow.pause_index`, `flow.gameover_index`,
  `flow.new_record`, `flow.exit_requested`.
- `game_mode_info()`, `balance_config_for_mode()`, pause/game-over item labels,
  `hud_format_best()`/`hud_snapshot_build_gc()`, and the v2 save path.
- The M6 input mapping and flow behavior are unchanged; M7 never synthesizes
  menu actions or writes flow state.

One M6 presentation sentence is intentionally superseded: M6's mode-select
contract said "no 3D scene or HUD, so a stale session from Change Mode is not
shown." M7 replaces the blank background with a **dedicated, session-independent
campfire diorama** behind the menu. It still draws no session props, player,
enemies, sparks, or HUD, so a stale session is never shown. The menu overlay,
strings, navigation, and flow remain exactly M6. Pause and game-over continue to
use the frozen session scene plus their M6 overlays.

`platform_render_frame(es, gc)` keeps its M6 signature. M7 adds
`platform_render_init()` (boot-time texture/UI setup) and
`platform_render_tick(es, gc)` (one fixed-tick presentation update). `main.c`
calls `platform_render_tick()` after each `sim_tick()` inside the fixed-step
loop, including consumed menu ticks, so the menu orbit advances while simulation
is frozen.

## Implementation Phases

1. **Core visual foundations** — `visual_theme`, `visual_motion`,
   `decor_layout`, `pixel_font`; host tests for palette, determinism, decor
   bands/clearances, camera/compass math, and glyph coverage.
2. **Platform resource pipeline** — original 16×16 world tiles plus the 32×32
   glow, 64×64 vignette, and 128×48 font atlas baked to static GX RGBA8 data
   (`tools/bake_textures.c`, `make textures`), `platform_textures` init/bind,
   `platform_ui` pixel text/panel drawing, `assets/visual/CREDITS.md`.
3. **Hero pass** — textured ground grid, composed campfire, player silhouette,
   enemy silhouettes + ember eyes, prop/spark materials, fog, vignette, and
   firelight following core `CampfireLight`.
4. **Environment pass** — deterministic pines/bushes/rocks/grass/mushrooms/
   lantern posts with prop spacing rejection and open campfire ring.
5. **UI/flow pass** — HUD layout, mode-select cards, pause/game-over panels,
   compass, screen-specific composition, M6 strings/navigation preserved.
6. **Camera/polish pass** — soft chase lag, menu orbit, clean transition snaps,
   pause/game-over freeze, `make capture` build, frame-budget tuning,
   Dolphin/Wii sign-off, and evidence recording.

## Performance and Determinism Budget

- One textured ground grid (target 16×16 quads; reduce if needed), one campfire
  composition, ≤ 72 decor instances (96 cap), 32 props, ≤ 8 enemies, ≤ 128
  sparks, and fixed 2D UI. No per-frame allocation, no dynamic texture creation,
  no file I/O in the frame path.
- All world textures are 16×16 RGBA8; the glow is 32×32, the vignette is 64×64,
  and the font atlas is 128×48. World materials use `GX_NEAR` for hard texels;
  additive glow/vignette use alpha gradients baked into the texture rather than
  linear filtering, so the pixel look stays consistent.
- Presentation time is `PlatformVisualState.anim_tick`, advanced once per fixed
  tick only while the screen is `MODE_SELECT` or `PLAYING`. Paused and game-over
  freeze it. No wall-clock reads and no gameplay RNG calls.
- Decoration is regenerated only when the seed/session context changes, never
  per frame. Menu backdrop decoration uses the same pure generator with no
  gameplay props.
- Acceptance capture build (`NF_CAPTURE`, `make capture`) runs exactly one fixed
  tick per frame and uses a scripted `SimInput` timeline so repeated runs with
  the same build produce identical frames; the shipping build keeps the
  real-time accumulator. `make textures` regenerates the static GX data header
  from `tools/bake_textures.c`; the generated header is checked in, so `make
  all` never needs the baker.

## Complexity Tracking

> No Constitution Check violations. No complexity exceptions required.
