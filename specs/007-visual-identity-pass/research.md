# Research: M7 — Visual Identity Pass

**Feature**: `specs/007-visual-identity-pass`
**Date**: 2026-12-22
**Status**: Complete

This document records the technical decisions behind the Emberlight Low-Poly
pass. It resolves the open questions left by the plan: where the visual rules
live, how presentation time stays deterministic, how textures and fonts reach
the Wii without heap allocation, how the scene is composed, and how M7
reconciles with M6's mode-select contract.

The look itself is described in [docs/art-direction.md](../../docs/art-direction.md).
M7 implements that direction; it does not re-litigate it.

---

## D1. Core/platform split for visual modules

**Decision**: Four new pure-core modules hold every visual rule that can be
tested without hardware:

| Module | Responsibility |
|--------|----------------|
| `src/core/visual_theme.h/.c` | Fixed Emberlight palette, role lookup, integer colour mixing/scaling |
| `src/core/visual_motion.h/.c` | Deterministic hash, flicker, fixed-point sine/cosine, orbit, approach, compass, fade |
| `src/core/decor_layout.h/.c` | Deterministic non-gameplay decoration descriptors from `world_seed` |
| `src/core/pixel_font.h/.c` | Original 5×7 bitmap glyph table, glyph lookup, text metrics |

Platform code (`src/platform/platform_render.c`, new `platform_textures.*`,
`platform_ui.*`) owns only GX/GRRLIB binding, drawing, and transient
presentation state (camera smoothing, animation tick, generated decor array).

**Rationale**:
- The Constitution's host-testable boundary is the cheapest way to prove
  SC-032/SC-034/SC-035 (seed-stable decor, compass rules, deterministic
  presentation math) without a Wii.
- Keeping palette/font/decor rules in core prevents the platform from
  re-deriving gameplay-looking values (for example, decor spacing or a fuel
  colour ramp) in untested draw code.
- The modules are stateless or take all state by argument, so they add no EGM
  fields and no globals.

**Alternatives considered**:
- *All visual code in `src/platform/`* — rejected: decor determinism, compass
  math, and font coverage would only be testable on hardware, weakening
  SC-032/SC-034/SC-035.
- *Add visual fields to `GoldfishContext`* — rejected: violates FR-060/EGM
  separation and grows the 5992-byte context for presentation-only data.

---

## D2. Palette encoding and exact values

**Decision**: Encode colours as `u32` RGBA in the same byte order already used
by the renderer (`0xRRGGBBAA`, matching `GXColor`/`u32` literals such as
`0xF2E6C8FF`). `VisualRole` is a stable enum; `VisualPalette` stores one `u32`
per role. `visual_color()` bounds-checks and returns the night-void colour for
an invalid role.

| Role | Hex | RGBA `u32` |
|------|-----|-----------|
| `VISUAL_ROLE_NIGHT_VOID` | `#06090F` | `0x06090FFF` |
| `VISUAL_ROLE_GROUND_SHADOW` | `#0B1018` | `0x0B1018FF` |
| `VISUAL_ROLE_AMBIENT_NIGHT` | `#1B2430` | `0x1B2430FF` |
| `VISUAL_ROLE_FIRELIT_GROUND` | `#7A3E1F` | `0x7A3E1FFF` |
| `VISUAL_ROLE_FIRE_ORANGE` | `#FF7A2F` | `0xFF7A2FFF` |
| `VISUAL_ROLE_FIRE_AMBER` | `#FFB347` | `0xFFB347FF` |
| `VISUAL_ROLE_FIRE_CORE` | `#FFE08A` | `0xFFE08AFF` |
| `VISUAL_ROLE_WOOD` | `#6B4226` | `0x6B4226FF` |
| `VISUAL_ROLE_WOOD_DARK` | `#3B2416` | `0x3B2416FF` |
| `VISUAL_ROLE_STONE` | `#4A4F55` | `0x4A4F55FF` |
| `VISUAL_ROLE_PLAYER` | `#E7834F` | `0xE7834FFF` |
| `VISUAL_ROLE_ENEMY_BODY` | `#090A12` | `0x090A12FF` |
| `VISUAL_ROLE_ENEMY_EYES` | `#FF5A2A` | `0xFF5A2AFF` |
| `VISUAL_ROLE_UI_CREAM` | `#F2E6C8` | `0xF2E6C8FF` |
| `VISUAL_ROLE_UI_ACCENT` | `#E7834F` | `0xE7834FFF` |
| `VISUAL_ROLE_UI_PANEL` | `#0B1018` @ 85% | `0x0B1018D9` |
| `VISUAL_ROLE_UI_TRACK` | `#1B2430` | `0x1B2430FF` |

`VISUAL_ROLE_COUNT` is the enum terminator and the palette array length.

**Rationale**:
- The renderer already speaks `0xRRGGBBAA`; keeping one representation avoids
  per-draw conversion and makes host assertions exact.
- The palette is the single source of truth for both scene and UI (FR-048/054).
- `UI_PANEL` carries alpha because mode-select/pause panels are translucent.

**Alternatives considered**:
- *Floating-point linear colour* — rejected: introduces conversion and
  cross-platform rounding for no visual gain at this scale.
- *`GXColor` in core* — rejected: `GXColor` is a libogc type; core must stay
  hardware-free (Constitution II).

---

## D3. Deterministic presentation clock

**Decision**: Presentation time is a platform-local `u32 anim_tick` advanced by
`platform_render_tick()` exactly once per fixed simulation tick, and only while
`gc->flow.screen` is `GAME_SCREEN_MODE_SELECT` or `GAME_SCREEN_PLAYING`.
`GAME_SCREEN_PAUSED` and `GAME_SCREEN_GAME_OVER` freeze it.

- `platform_render_tick()` is called immediately after every `sim_tick()` in
  `main.c`, including menu-only ticks.
- `platform_render_frame()` is read-only: it draws with the current tick and
  camera, and never advances them.
- No wall-clock reads, no `CoreRng` calls, no writes to `ElephantState` or
  `GoldfishContext`.

**Rationale**:
- FR-059/SC-035 require identical frames for identical seed/input. Deriving
  animation from the simulation tick makes pause freeze exactly with gameplay
  and makes the fixed-step capture build reproducible.
- Advancing in `tick` (not `frame`) keeps animation at 60 Hz even when a frame
  runs zero or several catch-up ticks.
- Freezing on pause/game over is the correct UX and removes the only source of
  "living" motion while the player is reading a menu.

**Alternatives considered**:
- *Wall clock (`gettime`/`ticks_to_microsec`)* — rejected: banned for
  presentation by FR-059 and breaks capture reproducibility.
- *Advance in `platform_render_frame()`* — rejected: a frame can run 0–4 ticks;
  animation would run at display rate instead of simulation rate and would keep
  moving while paused.

---

## D4. Presentation pseudo-randomness

**Decision**: `visual_motion` uses its own integer hash stream, not `CoreRng`:

```c
u32 visual_hash32(u32 x);        /* Murmur3-style finalizer */
u32 visual_hash2(u32 a, u32 b);  /* domain-separated pair hash */
f32 visual_unit_f32(u32 h);      /* (h >> 8) * 2^-24, exact in f32 */
```

Decoration uses `visual_hash2(world_seed, index/salt)`; flicker/embers use
`visual_hash2(tick-derived key, salt)`.

**Rationale**:
- FR-052/FR-059 forbid decoration or presentation from touching gameplay RNG.
  A separate pure hash makes that structural, not a convention.
- `visual_unit_f32` uses only 24 bits so the conversion is exact in `f32` on
  both host and PowerPC, keeping repeated captures bit-identical.
- The hash has no state, so decor generation is a pure function of
  `(world_seed, world_half_size, props)`.

**Alternatives considered**:
- *Reuse `CoreRng` with a separate seed* — rejected: it couples presentation to
  gameplay RNG semantics and risks accidental stream sharing.
- *`rand()`/`srand()`* — rejected: banned by guard 3 and non-deterministic
  across platforms.

---

## D5. Fixed-point sine/cosine for orbit and decor placement

**Decision**: Implement a 256-entry `s16` quarter-referenced sine table in
`visual_motion.c` (`visual_sin_q15(u32 phase)`, `visual_cos_q15(u32 phase)`).
Phase is a full `u32` turn; the top 8 bits select a table entry. Results are
`-32767..32767`, converted to world units by multiplying by `1/32768.0f`
(exact in `f32`).

- Menu orbit: `phase = (u32)((u64)anim_tick * MENU_ORBIT_PHASE_STEP)`.
- Decor polar placement: angle hash → `u32 phase` → sine/cosine.
- Billboards: derive right vector from the compass-style direction vector, not
  from `atan2f`.

**Rationale**:
- `sinf`/`cosf` are deterministic within one binary but not guaranteed
  bit-identical between macOS clang and devkitPPC. Fixed-point integer math is
  bit-identical everywhere, which strengthens SC-032/SC-035.
- A 256-entry table is 512 bytes of `.rodata`; no runtime allocation.
- The table also removes any need for `math.h` in the orbit/decor path.

**Alternatives considered**:
- *`sinf`/`cosf`* — acceptable for compass/billboards, but rejected for decor
  and orbit where cross-platform frame identity is asserted.
- *Polynomial approximation* — rejected: more code and error analysis for no
  benefit over a small table.

---

## D6. Texture pipeline: offline bake, static GX data, no loaders

**Decision**: All textures are generated offline by a host-only tool
(`tools/bake_textures.c`) into `src/platform/platform_textures_data.h` as
`static const u8` arrays in GX-tiled **RGBA8** layout. At boot,
`platform_textures_init()` fills static `GRRLIB_texImg` descriptors
(`w`, `h`, `format = GX_TF_RGBA8`, `data = <const array>`) and validates sizes.
No `GRRLIB_LoadTexture`, `IMG_Load`, PNG/JPEG decoder, or `GRRLIB_InitTileSet`
is called from game code.

- All world tiles are 16×16 RGBA8 (1 KiB each).
- The glow sprite is 32×32 RGBA8 (4 KiB).
- The vignette is 64×64 RGBA8 (16 KiB).
- The font atlas is 128×48 RGBA8 (24 KiB), generated from the core glyph table.

`GRRLIB_SetTexture()` is used to bind a static `GRRLIB_texImg`; it calls
`GX_InitTexObj`/`GX_InitTexObjLOD` with the descriptor's data, width, height,
and format, and defaults to `GX_NEAR` filtering, which is exactly the hard-texel
look we want.

**Rationale**:
- The no-heap guard (Makefile guard 2) bans `malloc/calloc/realloc/free(` in
  `src/platform/`; GRRLIB's image loaders allocate. Static data sidesteps that.
- RGBA8 has a simple, well-documented 4×4 tile layout and 8-bit alpha for font,
  glow, and vignette. The memory cost (~51 KiB total) is negligible on Wii.
- Baking at build time keeps the frame path free of file I/O and decoding.
- `GRRLIB_SetTexture`'s default nearest filtering gives the pixel look without
  extra LOD calls.

**Alternatives considered**:
- *Runtime PNG loading* — rejected: heap, file I/O, and boot fragility.
- *RGB5A3/I4* — viable and smaller, but RGBA8 avoids format-specific packing
  bugs and gives clean alpha for the font/vignette. Revisit only if memory is
  tight.
- *Procedural textures generated at boot into a RAM buffer* — rejected: needs a
  writable buffer and risks heap-like static sizing; offline bake is simpler.

---

## D7. Textured 3D draw path

**Decision**: The M7 scene uses one custom GX vertex format for all 3D geometry:

```c
GX_SetVtxDesc(GX_VA_POS,  GX_DIRECT);
GX_SetVtxDesc(GX_VA_NRM,  GX_DIRECT);
GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS,  GX_POS_XYZ, GX_F32, 0);
GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM,  GX_NRM_XYZ, GX_F32, 0);
GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
GX_SetNumTexGens(1);
GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
```

A small platform helper draws a textured box/quad with per-face normals and
UVs. `GRRLIB_Camera3dSettings` + `GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false,
true)` still set the projection, view, and the POS/NRM/CLR attributes; M7 adds
TEX0 and the TEV/texgen state explicitly after that call. M7 does **not** mix
`GRRLIB_DrawCube`/`DrawTessPanel` into the textured pass, because those emit no
texture coordinates and would desync the FIFO. Untextured effects (glow,
embers, eyes) use a 1×1 white texture and vertex colour, so they share the same
vertex format.

**Rationale**:
- GRRLIB's primitives are colour-only; textured low-poly needs TEX0 and a TEV
  modulate stage.
- One vertex format for the whole pass removes descriptor toggling and FIFO
  desync risk (the M1 lesson that produced the `normalmode=true` fix).
- `GRRLIB_ObjectView` can still be used to set per-object modelview matrices;
  it does not touch descriptors.
- The 1×1 white texture lets additive quads use the same path, keeping the draw
  code small.

**Alternatives considered**:
- *`GRRLIB_SetTexture` + `GRRLIB_DrawCube`* — rejected: no TEX0 in GRRLIB's
  primitive stream; the texture would be ignored or corrupt the FIFO.
- *Custom shaders / TEV indirection* — rejected: unnecessary for M7 and outside
  the fixed-function budget.

---

## D8. Pixel font: original 5×7 glyphs, atlas, graceful fallback

**Decision**: `pixel_font.c` defines an original 5×7 glyph table for printable
ASCII `0x20..0x7E` (95 glyphs). Each glyph is 7 bytes; the low 5 bits of each
byte are one row, MSB = leftmost pixel. `pixel_font_glyph(char)` returns the
7-byte glyph, mapping unknown characters to a visible fallback glyph (`?`).
The host baker walks the same table to produce the 128×48 RGBA8 atlas (16×6
cells of 8×8, one pixel of padding), so the core table is the single source of
truth.

Platform text drawing uses `platform_ui_text()` with integer scales
(`1, 2, 3, 4`) and 1-pixel tracking. If the atlas/textures are unavailable,
`platform_ui_text()` draws nothing and `platform_ui_bar()` falls back to the
existing primitive fuel bar; the game remains playable (FR-061/SC-033 edge
case).

**Rationale**:
- An original table avoids the reference project's font (`runescape_uf.ttf`)
  and any OFL attribution complexity while satisfying FR-062.
- 5×7 is legible at 640×480 when scaled ×2 for titles and ×1 for labels.
- Generating the atlas from the core table guarantees the drawn glyphs match
  the host-tested table.

**Alternatives considered**:
- *Bundle an OFL font (Silkscreen/Press Start 2P) and render with FreeType* —
  rejected for M7: adds a font file, licensing manifest, and runtime loader;
  a tiny original bitmap face is enough.
- *Use `GRRLIB_PrintfSystemFont`* — rejected: it is the placeholder look M7 is
  replacing and its glyph set is not pixel-styled.

---

## D9. Hero campfire composition

**Decision**: The campfire at the origin is a fixed composition:

1. **Stone ring** — 10 stone boxes at radius 1.1, yaw/scale jittered from a
   fixed hash salt.
2. **Crossed logs** — 4 wood boxes at y≈0.22, yaw 0/45/90/135° + jitter.
3. **Flame** — 3 stacked camera-facing quads (core/mid/outer) with additive
   blending and palette colours `FIRE_CORE`, `FIRE_AMBER`, `FIRE_ORANGE`;
   scale/offset animated by `visual_flicker01(anim_tick, salt)`.
4. **Embers** — 16 small additive billboards rising on a deterministic loop
   (`visual_hash2(index, tick/…)`), fading with height.
5. **Glow halo** — one large additive billboard using `TEX_GLOW`, alpha scaled
   by `gc->campfire_light.intensity`.
6. **Light** — `GRRLIB_SetLightDiff(0, up, gc->campfire_light.radius,
   gc->campfire_light.intensity * flicker_multiplier, DIFFUSE_LIGHT)`.

The core `CampfireLight` remains the source of truth for radius/intensity. The
flicker multiplier is presentation-only (a 0.90–1.00 visual modulation), never
written back to `GoldfishContext`.

**Rationale**:
- FR-049/SC-030 make the campfire the hero prop; the layered composition reads
  at 640×480 and from the chase camera.
- Keeping core light values authoritative preserves M2/M3 gameplay and host
  telemetry.
- Additive billboards are cheap and sell the glow without a render target.

**Alternatives considered**:
- *A single flame cube* — rejected: does not read as fire at distance.
- *Particle system for flame* — rejected: the existing spark pool is gameplay
  state; a separate visual ember loop is cheaper and deterministic.

---

## D10. Environment dressing generation

**Decision**: `decor_layout_generate(out, cap, world_seed, world_half_size,
props, prop_count)` places up to `min(cap, 72)` instances using `visual_hash2`
and fixed-point polar placement:

- **Bands**: ~60% outer (`0.62..0.94 × half`), ~30% mid (`0.38..0.62`), ~10%
  inner (`0.20..0.38`).
- **Kinds**: pines, bushes, rocks, grass tufts, mushrooms, occasional lantern
  posts (max 4). Inner band excludes pines/lanterns.
- **Rejection**: radius `< DECOR_INNER_CLEAR_RADIUS (6.0)`; within
  `DECOR_PROP_CLEARANCE (2.5)` of an active prop; within `DECOR_MIN_SPACING
  (1.6)` of an already-placed decor; out of `[-half+1, half-1]`.
- **Attempts**: 24 per instance; failed instances are skipped.
- **Output**: zero-filled first; `active=1` only for placed instances.

The menu backdrop calls the same generator with `props=NULL, prop_count=0`, so
it uses the same seed-stable dressing without a session's props.

**Rationale**:
- FR-052/SC-032 require seed-stable, non-gameplay dressing that keeps the fire
  area open and does not obscure pickups.
- Prop clearance is the only gameplay-aware rule; it reads static props, never
  enemies (which move), and decoration stays at the perimeter.
- A 72-instance target leaves headroom under the 96 cap for tuning without
  changing the contract.

**Alternatives considered**:
- *Random square scatter* — rejected: clumps and can land on the fire/props.
- *Reuse `prop_scatter`* — rejected: that is gameplay state generation with a
  different spacing/exclusion contract and `CoreRng`.

---

## D11. Camera model

**Decision**: `PlatformVisualState` holds a smoothed camera and look target.

- **Playing**: 3/4 chase camera at `(player_x, 8.0, player_z + 12.0)` target,
  looking at `(player_x, 0.5, player_z)`, with soft follow: each tick move the
  camera/look by `visual_approach(current, target, 31/256)` (~12%/tick). The
  camera keeps a fixed world-space offset (no yaw chase) so the scene stays
  readable and the campfire remains a stable anchor.
- **Mode select**: slow orbit around the campfire at radius 11.0, height 5.5,
  looking at `(0, 1.5, 0)`; one revolution per 1200 ticks (20 s). The orbit uses
  the fixed-point sine table.
- **Paused / game over**: freeze the camera at its current pose; the overlay is
  drawn over the frozen scene. No camera motion while paused.
- **Transitions**: on entering a screen, if the camera was never initialized or
  the screen changed from `MODE_SELECT` to `PLAYING`, snap to the new target on
  the first tick (no wild sweep). On `PLAYING -> PAUSED -> PLAYING`, keep the
  current pose and resume smoothing.

**Rationale**:
- FR-058/SC-035 require a soft chase, a cinematic menu orbit, stable paused
  frames, and no clipping/wild sweeps.
- A fixed world-space chase offset avoids nausea and keeps the fire on screen.
- Snapping on screen entry is the simplest way to avoid a cross-scene sweep.

**Alternatives considered**:
- *Yaw-following camera* — rejected: harder to keep the fire readable and more
  likely to clip into decoration.
- *Physics-based spring* — rejected: more state and tuning for no acceptance
  benefit.

---

## D12. Compass math

**Decision**: `visual_compass(player_x, player_z, fire_x, fire_z, near, far)`
returns a normalized direction vector, an intensity in `[0,1]`, and a visible
flag:

- `dist2 < near²` → hidden, intensity 0.
- Otherwise `dir = (fire - player) / dist`,
  `intensity = clamp((dist - near) / (far - near), 0, 1)`.
- `near = 8.0`, `far = 18.0` (presentation constants).
- The platform draws a triangle from `dir` (tip = center + dir×size, base =
  center - dir×size×0.5 ± perp×size×0.5) with `UI_ACCENT` at the given
  intensity. No `atan2f` is needed.

**Rationale**:
- FR-057/SC-034: only read-only player/fire positions, no gameplay effect.
- A direction vector plus triangle avoids angle wrap and trig in the UI.
- The intensity ramp makes the compass fade in as the player leaves the fire.

**Alternatives considered**:
- *`atan2f` + rotated sprite* — rejected: unnecessary trig and rotation state.
- *Minimap* — out of scope and more expensive.

---

## D13. Atmosphere: fog, vignette, glow, flicker

**Decision**: Use fixed-function GX effects only:

- **Fog**: `GX_SetFog(GX_FOG_LIN, 18.0f, 55.0f, 0.5f, 60.0f, night_void)` during
  the 3D pass; disable with `GX_SetFog(GX_FOG_NONE, ...)` before the 2D pass.
- **Vignette**: a full-screen 2D quad using `TEX_VIGNETTE` (64×64 RGBA8) with
  alpha blending, drawn after the 3D pass and before the HUD.
- **Glow**: additive billboards for the fire halo, embers, enemy eyes, and
  lantern posts; `GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE)` so glow does not
  write depth.
- **Flicker**: `visual_flicker01(anim_tick, salt)` modulates the GX light
  brightness and flame quad scale/alpha only.

**Rationale**:
- FR-053 asks for vignette/darkening, fog, additive glows, and flicker without
  changing gameplay lighting. Fixed-function GX does all of this cheaply.
- A 64×64 vignette texture is far cheaper than per-pixel post-processing.
- Depth-write-off glow avoids sorting artifacts.

**Alternatives considered**:
- *Low-resolution render target + post shader* — explicitly out of scope for
  M7; may be a later experiment only if the frame budget allows.
- *Per-vertex vignette* — rejected: needs dense tessellation and still misses
  the screen-space effect.

---

## D14. Performance budget and degradation

**Decision**: The M7 frame budget is:

| Item | Bound |
|------|-------|
| Ground | 16×16 textured quads (256 quads) |
| Decor | ≤ 72 instances |
| Gameplay props | ≤ 32 active (MAX_PROPS 64 storage) |
| Enemies | ≤ 8 alive |
| Sparks | ≤ 128 active |
| Campfire | 10 stones + 4 logs + 3 flame quads + 16 embers + 1 glow |
| Player | 6 boxes |
| UI | HUD text/bar + one screen overlay + compass + vignette |

All loops are fixed-bound and allocation-free. If measured cost is too high,
reduce in this order: decor count → ground grid (16×16 → 12×12) → ember count
→ glow quad size. Never change gameplay counts or simulation work.

**Rationale**:
- SC-036 requires 60 Hz with maximum entities. The budget is conservative and
  every item is bounded by an existing core limit.
- The degradation order protects the hero campfire and gameplay readability.

**Alternatives considered**:
- *Dynamic LOD* — rejected: extra state and determinism risk for a scene this
  small.

---

## D15. Deterministic acceptance captures

**Decision**: Add an optional diagnostic build (`make capture`,
`-DNF_CAPTURE`) that:

- runs exactly **one** fixed simulation tick per rendered frame (no wall-clock
  accumulator);
- replaces `platform_input_poll()` with a scripted `SimInput` timeline keyed by
  tick number;
- keeps the shipping build's real-time accumulator untouched.

Scripted timeline (60 Hz):

| Ticks | Screen | Input |
|-------|--------|-------|
| 0–29 | mode select | none (menu orbit) |
| 30 | mode select | A (confirm Survival) |
| 31–599 | playing | deterministic movement pattern |
| 600–659 | paused | pause pressed at 600; no navigation |
| 660 | playing | pause toggles back |
| 661–3599 | playing | movement pattern, no stoking |
| 3600+ | game over | fuel exhausted; stable overlay |

Dolphin frame dumps at fixed frame numbers then give the five required captures:
mode select (frame 20), campfire close-up (frame 20 or a dedicated menu camera
frame), gameplay chase (frame ~300), pause (frame ~620), game over (frame
~3610). Because there is no wall clock and the input script is fixed, repeated
runs of the same build produce identical frames.

**Rationale**:
- FR-063/SC-035 require deterministic captures for the five views.
- One tick per frame removes host/emulator timing variance without touching
  shipping behavior.
- The script uses only normal input, so it never writes EGM state from platform
  code.

**Alternatives considered**:
- *Compile-time "start in screen X"* — rejected: would require platform writes
  to `flow.screen`, violating the read-only boundary even in a diagnostic build.
- *Manual play + screenshots* — kept as a supplementary check, but not
  reproducible enough for SC-035.

---

## D16. M6 reconciliation

**Decision**: M7 supersedes exactly one M6 presentation sentence: M6's
mode-select contract said "full-screen menu over the background (no 3D scene or
HUD, so a stale session from Change Mode is not shown)." M7 replaces the blank
background with a **dedicated, session-independent campfire diorama**:

- the menu scene draws the campfire, ground, and deterministic perimeter decor;
- it draws **no** session props, player, enemies, sparks, or HUD;
- the menu overlay, strings, navigation, and flow are exactly M6;
- pause and game-over keep the frozen session scene plus their M6 overlays.

`platform_render_frame(es, gc)` keeps its M6 signature. M7 adds
`platform_render_init()` and `platform_render_tick(es, gc)`; `main.c` calls the
tick after each `sim_tick()`.

**Rationale**:
- The spec's US4/FR-058 explicitly asks for a cinematic campfire orbit behind
  mode select; a blank background cannot satisfy it.
- The stale-session concern is still honored because no session entities are
  drawn.
- M6 flow/navigation/strings are untouched, so SC-033 and the M6 acceptance
  suite remain valid.

**Alternatives considered**:
- *Keep the blank menu background* — rejected: fails US4/FR-058 and the
  "complete diorama" goal.
- *Draw the live session behind the menu* — rejected: shows stale entities and
  contradicts M6's explicit intent.

---

## D17. Asset provenance and credits

**Decision**: Every M7 visual asset is original and generated in-repo:

- textures are procedurally authored in `tools/bake_textures.c` (no external
  art files required);
- the font is an original 5×7 bitmap table in `pixel_font.c`;
- geometry is composed from primitive boxes/quads in code;
- no reference-repository code, textures, models, shaders, fonts, or audio are
  copied.

`assets/visual/CREDITS.md` records the origin and license of each texture/font
and states that all are original project work (CC0-compatible for this
project's purposes). The reference repository is credited as visual inspiration
only.

**Rationale**:
- FR-062/SC-037 require 100% documented provenance and zero copied assets.
- Procedural original assets are the simplest way to prove that.

**Alternatives considered**:
- *CC0 texture packs* — acceptable, but adds download/provenance work and file
  I/O; procedural tiles are enough for the target look.

---

## Open risks

1. **Static `GRRLIB_texImg` binding** — `GRRLIB_SetTexture` reads `data`,
   `w`, `h`, `format`; the plan uses those fields only. Verify on hardware that
   a static descriptor with `tiledtex=false` and `data` in `.rodata` renders
   correctly. Fallback: bind a GX texture object directly in `platform_textures`
   and draw with the custom path (no GRRLIB texture call).
2. **RGBA8 GX tiling** — the baker must emit the standard 4×4 RGBA8 tile
   layout. Mitigation: bake a known 4×4 test pattern and validate its byte
   layout in a host self-check before trusting the full atlas.
3. **Fog + 2D state** — `GX_SetFog` must be disabled before `GRRLIB_2dMode()`;
   otherwise the HUD/vignette can be fogged. The renderer will explicitly call
   `GX_SetFog(GX_FOG_NONE, ...)` after the 3D pass.
4. **Capture duration** — game over takes ~60 s of simulated time at Survival
   rates. The capture build can use Hardcore or a shorter script; the exact
   tick is recorded in `quickstart.md` after the first run.
5. **M6 implementation order** — M7 assumes M6 flow/screen fields exist. The
   plan is written against the M6 contract; implementation starts only after
   M6 is merged so the renderer can compile against the real fields.
