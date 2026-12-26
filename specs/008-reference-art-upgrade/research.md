# Research: M8 — Reference Art Upgrade

**Feature**: `specs/008-reference-art-upgrade`
**Date**: 2026-12-26
**Status**: Complete

This document records the technical decisions for the staged low-poly visual
upgrade. It builds on the M7 Emberlight renderer and the M7 research decisions
(`specs/007-visual-identity-pass/research.md`), which remain in force unless a
decision below explicitly extends or supersedes one. The reference images in
`assets/inspirations/` are aesthetic inspiration only; no asset is copied.

---

## D1. Scope split: core visual rules vs platform geometry

**Decision**: Extend existing pure-core visual modules for rules that must be
host-tested, and add platform-only modules for all GX geometry:

- `src/core/visual_theme.*`: append new palette roles (hero, enemy stone,
  forest, ash, smoke).
- `src/core/visual_motion.*`: add `visual_bundle_sticks()` for the hero's
  visible carried-wood bundle.
- `src/core/decor_layout.*`: expand target count, add a deterministic outer
  pine ring and `DECOR_FALLEN_LOG`, and strengthen kind/band rules.
- `src/platform/platform_mesh.*` (new): fixed faceted primitive emitters,
  per-face shading, billboard emission, texture bind cache.
- `src/platform/platform_models.*` (new): hero, enemy, campfire, decor, props
  draw functions driven by a read-only draw context.
- `src/platform/platform_render.c`: remains the single orchestrator for camera,
  lighting, fog, blend passes, UI, fallback, and frame orchestration.

`ElephantState`, `GoldfishContext`, `BalanceConfig`, saves, and gameplay code
do not change.

**Rationale**: Follows the M7 precedent (host-testable visual rules in core,
hardware calls in platform) and keeps `platform_render.c` from becoming an
unmaintainable monolith. Host tests can lock palette bytes, decor pins, and
carry-bundle presentation without requiring devkitPro.

**Alternatives considered**:
- *Put everything in `platform_render.c`*: rejected; the M8 model catalog would
  push the file beyond ~2,500 lines and make visual rules untestable on host.
- *Add a new core gameplay actor module*: rejected; visual part transforms do
  not alter simulation and are not EGM state.

---

## D2. Geometry strategy: fixed faceted primitive emission (no heap)

**Decision**: Emit original low-poly geometry directly through GX immediate
mode from a small fixed set of primitive emitters:

- faceted box (with optional taper on top/bottom),
- tapered prism/frustum (`4`/`6`/`8` sides, capped),
- cone/pyramid tiers (used for pine tiers, cap crown, flame core),
- horizontal prism/cylinder (logs, bedroll, lantern post),
- wedge (cap brim, nose, spines),
- deterministic irregular rock polyhedron built from a fixed vertex template
  with hash-driven jitter and flat per-face normals,
- camera-facing billboard (existing behavior, moved/shared).

Every emitter computes flat face normals and emits POS + NRM + CLR0 + TEX0 in
the existing M7 3D vertex format order. Faces use full `0..1` tile UVs (or
simple planar mapping on caps) with nearest-filtered textures and vertex-color
tints. Geometry is transformed by yaw/scale through `GRRLIB_ObjectView` or
local-space rotation math, exactly within the current proven GX path. Vertex
counts and loop bounds are fixed constants; no dynamic buffers, no model
loaders, no heap.

**Supersedes/clarifies**: M7's visual-assets guardrail said "no runtime mesh
generation." M8 interprets that guardrail as banning dynamic mesh buffers,
loaders, and allocation; deterministic per-frame fixed-shape vertex emission
(an extension of the existing box emission) is now explicitly allowed. The
M8 contract and `docs/art-direction.md` record this clarification.

**Rationale**: Fixed-function GX needs per-face normals for the reference's
faceted lighting look. Procedural fixed emitters avoid file I/O, loaders,
heap, and asset-pipeline risk; they match the existing direct-emission box path
and are deterministic by construction (no retained GPU buffers to manage).

**Alternatives considered**:
- *Continue with only axis-aligned boxes*: rejected; cannot produce the
  faceted silhouettes, pine tiers, or rock golems the references require.
- *Bake vertex arrays into a generated header*: viable, but requires a new
  mesh baker and more static data for little benefit; direct emission of a few
  thousand vertices/frame already fits the Wii budget.
- *Load OBJ/glTF models from SD at boot*: rejected; adds heap/file decode and
  boundary risk, and M8 acceptance forbids heap in platform.

---

## D3. Facet shading and lighting within fixed-function GX

**Decision**: Keep the two hardware lights unchanged (`GX_LIGHT0` campfire,
`GX_LIGHT1` lantern) and add deterministic per-face shade multipliers in the
mesh emitter:

- top/upward-facing faces: full vertex color,
- side faces: slightly darker,
- downward/underside faces: darkest,
- combined with a cool ambient and warm campfire diffuse so each facet has a
  distinct value plane under GX lighting.

Stage 2 tunes the runtime ambient/diffuse/fog constants (warm fire colored
diffuse, cool blue-black ambient/fog, slightly closer fog start/end) but does
not add lights, shadows, AO, or bloom. Additive billboards and alpha smoke
approximate glow and atmosphere.

**Rationale**: Fixed-function GX has no per-pixel post-processing or shadow
maps; flat normals + per-face color variation + two point lights are the
cheapest way to get readable faceted planes. It keeps the existing lantern
subordination clamp intact and avoids performance risk.

**Alternatives considered**:
- *Third hardware light*: rejected by GX/Wii limits and the lighting contract.
- *Vertex-shader/custom GX TEV post effect*: out of scope and high risk for
  the frame budget; not needed for the stylized target.
- *Low-resolution render target*: still optional/deferred; not part of M8.

---

## D4. Hero design and carried-wood presentation

**Decision**: Build the hero from the faceted primitive set at roughly the same
world footprint (~1.8 units tall, ground y=0, local +Z forward):

- boots + olive trouser legs with knee/boot separation,
- layered orange parka torso (faceted, wider shoulders/hem) with collar/hood
  ring,
- faceted head with nose cue, cap crown + forward brim,
- upper/lower arms and gloves; right arm positioned to hold the lantern,
- backpack pack + flap on the back with a horizontal rolled bedroll on top,
- carried wood bundle on the pack/side: visible stick count from a new pure
  `visual_bundle_sticks(carried_count, carry_limit)` (0 hidden → up to 4),
  reading `gc->carried_count` and optionally `gc->carried_kinds` for stick
  variety,
- lantern cage body and warm core glow using the shared
  `player_lamp_world()` anchor, so the mesh, additive glow, and `GX_LIGHT1`
  position always coincide.

Walk animation uses a presentation-only step phase accumulated in
`platform_render_tick` from read-only player movement (or a subtle tick idle);
paused/game-over freeze because `anim_tick` does not advance and player
position does not move. No EGM state is added.

**Rationale**: The reference hero's readability comes from the silhouette
(cap, orange coat, backpack/bedroll, lantern) and clear facing. A single lamp
world anchor prevents visual/light drift. Using a pure bundle-count helper
keeps the carry-limit presentation testable on host.

**Alternatives considered**:
- *Render 0–8 sticks (one per carried piece)*: rejected; visual clutter and
  draw cost; a bounded 1–4 stick bundle proportionally reflects the carry
  range while staying readable.
- *Duplicate lantern position math inside hero code*: rejected; drift risk
  between mesh, glow, and `GX_LIGHT1`.

---

## D5. Enemy rock-golem design, variation, and readability

**Decision**: Replace the two-box enemy with a faceted rock golem built from
irregular rock polyhedra and tapered stone prisms:

- two short stone legs/feet,
- large hunched torso rock,
- head rock with brow wedge and jaw plane,
- asymmetric shoulder boulders, upper arms and forearms (hash-varied size and
  lean),
- 2–3 back plates/spines for silhouette,
- two additive ember-eye billboards at the head front (plus small glow) using
  the same player-facing vector as the body.

Deterministic variation per enemy slot uses `visual_hash2(slot, salt)` for
scale, shoulder asymmetry, plate offsets, and lean; body yaw faces the player
direction (with a safe default when coincident). No behavior, spawn, movement,
or destruction logic changes. Drawing still iterates `enemy_count`, skips
`!alive`, and never culls by light radius. Destroyed slots leave no opaque or
additive remnants.

**Readability**: use the new `ENEMY_STONE` / `ENEMY_STONE_DARK` palette roles
(not pure black) so ambient/firelight reveals the facet planes against the
night void, while ember eyes remain additive and always visible. The M7
`VISUAL_ROLE_ENEMY_BODY`/`ENEMY_EYES` remain available for fallback/UI.

**Rationale**: The reference enemy is a chunky stone creature whose eyes are
the primary darkness cue. Deterministic hash variation keeps each golem
distinct without touching core RNG. Facing the player makes the silhouette and
eyes read as a threat from the chase camera.

**Alternatives considered**:
- *Use enemy grid `dir` for body yaw*: rejected; `dir` is N/S/E/W and can
  briefly point away from the player at junctions; visual facing toward the
  player matches the eyes and spec.
- *Randomize variation with `CoreRng`*: forbidden and would drift gameplay
  determinism.

---

## D6. Campfire upgrade and smoke pass

**Decision**: Upgrade the campfire in Stage 2 while keeping the same world
anchor `(0,0,0)` and read-only fuel-driven intensity:

- **Stone ring**: 10–12 irregular faceted boulders around radius ~1.1, varied
  heights/yaws/tones, no plain boxes.
- **Logs**: 4–5 chunky tapered faceted logs crossed/leaned in the ring, with
  bark texture and charred dark ends plus glowing coal faces near the center.
- **Ash bed**: low dark faceted disc under the logs.
- **Flame**: add a baked hard-edged angular flame alpha tile
  (`PLATFORM_TEX_FLAME`) drawn as 3–4 layered, flickering additive billboards
  (outer orange, inner amber, hot core) plus a small faceted core; sizes and
  heights derive from `anim_tick` and `light_intensity`.
- **Embers**: 24 additive ember billboards on deterministic loops rising from
  the logs, dimming with intensity.
- **Smoke**: baked wispy `PLATFORM_TEX_SMOKE` (32×32) drawn as ~10 slow
  alpha-blended billboards in a new smoke pass (depth test on, depth write
  off, `SRCALPHA`/`INVSRCALPHA`), rising from just above the flame and fading
  out; dims with intensity.
- **Halo**: keep radial `TEX_GLOW` additive halo, optionally two layers
  (tight core + wider soft), alpha scaled by intensity; never clipped square.

Fuel response follows the existing read-only `light_intensity`: flames, glow,
embers, and smoke shrink/dim as fuel falls; a low ember/coal floor keeps the
game-over fire coherent without misleading brightness. The campfire remains
the brightest lit anchor every frame, and the lantern clamp rule is untouched.

**Rationale**: Angular layered flames + faceted ring/logs + smoke directly
address the reference campfire. A separate alpha pass is required because
additive smoke cannot darken/tint as convincingly and would blow out; GX blend
state is easy to switch between passes.

**Alternatives considered**:
- *Additive smoke in the existing pass*: rejected; rimmed/glowy smoke lacks
  the reference's soft cool plume and increases warm wash.
- *Volumetric or particle-system smoke*: rejected; overkill and unaffordable
  on fixed-function GX; fixed billboard loop is deterministic and bounded.
- *New gameplay light/flicker state*: rejected; intensity stays read-only
  from `gc->campfire_light`.

---

## D7. Environment expansion and decor layout

**Decision**: Extend `decor_layout` deterministically as two phases:

1. **Outer pine ring**: `DECOR_PINE_RING_COUNT = 48` pines placed in
   deterministic angular sectors around radius `[0.68, 0.94] * half`
   (jittered angle/radius/scale/yaw/variant), so the clearing has a dense
   forest frame on all sides rather than probabilistic pines.
2. **Mixed scatter**: remaining slots up to `DECOR_TARGET_COUNT = 144`
   placed across outer/mid/inner bands with kind rules:
   - outer/mid: pines (outer only), bushes, boulders, fallen logs, grass,
     mushrooms, lantern posts (cap 4),
   - inner band (outside fire keep-out radius 6): only low grass, mushrooms,
     and low rocks — no tall pines/logs/boulders on gameplay lanes.

`MAX_DECOR` grows to 160 to leave cap headroom; `DecorInstance` layout stays
20 bytes. All existing invariants remain: bounds, fire keep-out radius 6.0,
active-prop clearance 2.5, minimum spacing 1.6, edge margin 1.0, deterministic
from `world_seed` only, no EGM writes, no `CoreRng`.

Rendering uses faceted geometry: tiered conical pine frustums + trunk, rock
clusters, tapered fallen logs, crossed blade grass tufts, faceted mushrooms,
and lantern post/cage; pickup props become faceted branch/log segments.
Trees stay outside the menu orbit/clip radius (camera radius 11).

**Rationale**: The reference's forest reads as a dense dark wall of pines
framing an open lit clearing. A dedicated ring guarantees that composition;
band rules keep lanes and pickups readable. Fixed spacing/bounds preserve
host-testability and performance bounds.

**Alternatives considered**:
- *Only raise target count and rely on random kind odds*: rejected; with six
  kinds, pines remain sparse and the ring can have gaps.
- *Add decoration that collides or blocks enemies*: rejected; decor is
  non-gameplay and must not alter movement, spawning, or readability.

---

## D8. Texture additions and offline baking

**Decision**: Extend `tools/bake_textures.c` with original procedural tiles
and regenerate `src/platform/platform_textures_data.h` (checked in):

| New enum | Size | Content |
|----------|------|---------|
| `PLATFORM_TEX_PARKA` | 16×16 | Warm orange cloth weave with stitching/creases |
| `PLATFORM_TEX_TROUSER` | 16×16 | Dark olive cloth weave |
| `PLATFORM_TEX_PACK` | 16×16 | Worn canvas/leather pack grain |
| `PLATFORM_TEX_BARK` | 16×16 | Dark pine bark |
| `PLATFORM_TEX_PINE` | 16×16 | Deep blue-green needle/facet grain |
| `PLATFORM_TEX_GOLEM` | 16×16 | Cool dark stone with sparse ember fissure pixels |
| `PLATFORM_TEX_ASH` | 16×16 | Charred ash/coal bed |
| `PLATFORM_TEX_FLAME` | 32×32 | Hard-edged angular flame silhouette alpha |
| `PLATFORM_TEX_SMOKE` | 32×32 | Soft wispy smoke alpha |

Existing 11 textures remain unchanged in name/content. `platform_textures_init`
validates the new arrays with the same GX tile size rules and descriptor fill.
Total static texture data becomes ~66 KiB (exact bytes in
contracts/visual-assets.md). All procedural, no downloads, no external files;
CREDITS updated. Stage 1 may add only the hero/enemy tiles needed for its gate;
the remaining tiles land in Stage 2 (catalog is fixed in the contract).

**Rationale**: M7's palette-plus-16px-tile approach already gives the retro
textured facet look; a small set of new original tiles lets hero/enemy/forest
read distinctly without bloating ROM or changing the proven GX descriptor
path.

**Alternatives considered**:
- *Use only vertex colors with existing tiles*: workable but flatter; new
  tiles add material identity (parka, bark, pine, golem) at tiny size.
- *Higher-resolution 128px textures*: rejected; increases ROM and draw texture
  cache pressure with little gain at 640×480 nearest-filtered output.
- *Runtime PNG decoding*: forbidden by no-heap and fallback simplicity.

---

## D9. Deterministic capture strategy and showcase build

**Decision**:

- Keep `make capture` (`-DNF_CAPTURE`) and its scripted timeline/one-tick-per-
  frame determinism unchanged. Hero facing naturally varies across the
  scripted circular walk, and gameplay/menu/pause/game-over frames are
  captured from it.
- Add a diagnostic `make capture-showcase` target (`-DNF_CAPTURE_SHOWCASE`,
  `build-showcase/nightfire_wii_showcase.dol`) that shares the same fixed
  one-tick-per-frame capture timeline but overrides only the presentation
  camera for defined tick windows:
  - campfire orbit close-up around `(0,0,0)` (Stage 2),
  - hero orbit around the player at close range showing front/3/4/side/back,
  - enemy orbit around a chosen alive enemy slot showing the rock golem
    turnaround.
  The override is compiled out of shipping and standard capture builds.
  Exact tick windows are chosen during implementation so enemies are alive and
  the hero is in open ground; they are recorded in the evidence file.
- Capture files live under `specs/008-reference-art-upgrade/captures/` with a
  stage prefix, and an `evidence.md` records build hashes, frame numbers,
  checksums, determinism, performance, and real-Wii status.

**Rationale**: The spec's Stage 1 acceptance explicitly requires front/3/4/
side/back hero and enemy turnaround captures; the chase camera alone cannot
frame the enemy closely. A diagnostic compile-time camera keeps shipping
behavior and EGM state untouched and preserves identical-run determinism.

**Alternatives considered**:
- *Change the shipping camera or add a debug input binding*: rejected; changes
  product behavior/controls.
- *Add fake showcase state into core*: rejected; presentation-only need, must
  not alter EGM.
- *Manually move the camera in Dolphin*: not reproducible/deterministic across
  runs, weak evidence.

---

## D10. Performance budget, degradation, and fallback

**Decision**:

- Keep all loops fixed-count and stack/static only. Approximate budgets at
  worst case: ground 16×16 quads, 144 decor instances with faceted pines
  (~2k triangles), campfire (~1k), hero (~0.5k), 16 enemies × ~0.4k = ~6.4k,
  props/sparks/billboards <1k → roughly 10–12k triangles/frame across a few
  batched passes. This is within fixed-function GX capability at 640×480.
- Batch by texture where practical and keep the one-entry bind cache; avoid
  per-face `GX_Begin`/`GX_End` where a single emitter batch fits.
- Smoke uses one alpha pass with depth write off; glow/flames/embers/eyes stay
  in the existing additive pass with depth write off.
- Keep graceful fallback: if `platform_textures_init()` fails (including any
  new tile size mismatch), `platform_render_frame` uses the existing
  flat-colour `draw_flat_scene` and primitive overlay; no new code depends on
  unavailable textures.
- If captures show frame pressure, degrade presentation only in this order:
  decor count (144 → 112 → 88, keeping pine ring where possible), ground grid
  (16 → 12), ember count (24 → 12), smoke count (10 → 6), secondary glow
  layer. Never reduce gameplay entities or skip alive enemies.

**Rationale**: Fixed-function Wii geometry throughput is the main risk, and
M7's performance evidence showed emulation holds speed; bounded fixed counts
plus a documented degradation order keep 60 Hz achievable without touching
gameplay.

**Alternatives considered**:
- *Dynamic LOD/mesh caching*: rejected; adds state/complexity and potential
  heap; fixed counts are sufficient.
- *Drop smoke or dense pines*: rejected; they are core to the requested look.

---

## D11. Testing and verification strategy

**Decision**:

- Host tests (`tests/test_m8_reference_art.c` + updated M7 pin tests):
  - exact palette values/count/size for all 32 roles and unchanged first 17,
  - `visual_bundle_sticks()` endpoints, monotonicity, cap, zero-limit safety,
  - decor pins, determinism, bounds, keep-out, prop clearance, spacing, cap
    edge safety, menu (NULL props) full pine ring, fallen-log presence,
    inner-band kind restrictions.
  - existing EGM layout/behavior tests unchanged.
- Boundary guards unchanged and must stay PASS (3/3).
- Wii builds: `make all`, `make capture`, `make capture-showcase`; no new heap
  calls/headers.
- Dolphin deterministic captures: Stage 1 turnaround/close-up/gameplay set;
  Stage 2 campfire close-up, gameplay chase, mode select, pause, game over,
  low-fuel frame, fallback diagnostic; two cold-boot runs compared for
  byte-identical overlapping frames and frozen pause/game-over.
- Performance check with OSD on max-entity gameplay; record Dolphin version /
  backend / resolution and any frame drops.
- Real-Wii sign-off remains manual/pending if hardware is unavailable, as in
  M7.

**Rationale**: Matches M7's proven workflow and the constitution's host-
first/hardware-second gates. Core pin changes are deliberate and visible in
tests; visual quality still requires capture review.

**Alternatives considered**:
- *Add pixel-diff automation in host tests*: not feasible without GX host
  renderer; Dolphin frame captures + checksums are the established evidence.
- *Skip showcase captures*: rejected; FR-078/SC-038/SC-039 require explicit
  hero/enemy turnaround evidence.

---

## D12. Stage gates and documentation updates

**Decision**:

- **Stage 1 gate**: hero + enemy models, their palette/textures/mesh helper,
  bundle helper, updated pins/tests, showcase capture build, and Stage 1
  acceptance captures/tests pass. Stage 2 visual changes (campfire geometry,
  smoke, decor expansion, lighting/fog retune) are not required for Stage 1
  acceptance and must not block it.
- **Stage 2 gate**: campfire/environment/lighting/smoke additions and full
  acceptance/performance/fallback matrix pass. Stage 2 may be developed in
  increments but is accepted together as the second stage.
- Update `docs/art-direction.md` to clarify the procedural fixed-shape
  geometry guardrail and record the M8 stage order/phases.
- Update `assets/visual/CREDITS.md` for all new textures/geometry.
- Add a supersession note in this feature's contracts (and when touching the
  M7 visual-assets contract, reference that M8 supersedes its geometry-mesh
  wording only).
- Subsequent `/speckit.implement` must produce two separately committable
  increments corresponding to Stage 1 and Stage 2.

**Rationale**: Encodes the user's explicit ordering and FR-064/SC-040 so
tasks and implementation cannot accidentally mix stages into an unreviewable
drop.

**Alternatives considered**:
- *One combined visual pass*: rejected; violates the user's requested order
  and makes Stage 1 value depend on Stage 2.
