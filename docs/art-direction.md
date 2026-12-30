# Art Direction — Night Fire Wii

## Reference

- Reference game: [emeraldpowder/NightFire](https://github.com/emeraldpowder/NightFire) (Unity).
- Reference screenshots inspected: `Screenshots/poster.png`, `0.png`, `2.png`, `4.png`, `5.png`, `8.png`.
- **Licensing note (2026-12-22):** the reference repository has no `LICENSE` or
  `README` granting reuse rights, so its code, models, textures, shaders, audio,
  font (`runescape_uf.ttf`), and UI assets are treated as all-rights-reserved.
  We borrow **high-level visual language and UX ideas only** and build all Night
  Fire Wii assets ourselves (or from clearly licensed CC0/OFL sources).

## Target Look: "Emberlight Low-Poly"

> A tiny hand-made diorama of a forest clearing at night, lit almost entirely by
> one warm campfire, with chunky pixels, deep blue-black shadows, and a minimal
> cream-on-dark HUD.

What makes the reference screenshots work:

1. **Warm/cool contrast is the whole image.** Orange firelight owns the center;
   everything outside its falloff falls into cool near-black. The ground is
   visible mainly where the fire touches it.
2. **Chunky, readable silhouettes.** Blocky low-poly forms with flat-shaded
   faces, slight texture grain, and strong value separation. Nothing is
   high-detail; every object reads at a glance.
3. **The campfire is the hero prop.** A ring of stones, crossed logs, a bright
   flame core, and embers. It is the brightest thing on screen and the visual
   anchor for both gameplay and camera.
4. **Pixel texture + nearest filtering.** Small tiled textures (ground, wood,
   stone, cloth) with hard texels give the "retro 3D" feel without heavy
   geometry.
5. **Atmosphere through cheap tricks.** Warm glow halo, vignette, dark distance
   fog, flickering firelight, floating embers, and tiny glowing eyes on shadow
   creatures sell the mood more than raw polygon count.
6. **Minimal, legible UI.** Chunky pixel typography, cream/amber text, thin
   bars, small panels, and one clear accent color (`#E7834F`-like orange).
7. **A living frame.** The camera has soft follow lag; the menu can sit on a
   slow orbit around the lit campfire; firelight never sits still.

## Palette

Use these as the starting palette; tune on real hardware with TV gamma in mind.

| Role | Hex | Notes |
|---|---|---|
| Night void / clear color | `#06090F` | Almost black, slight blue |
| Deep ground shadow | `#0B1018` | Cool blue-black |
| Ambient night light | `#1B2430` | Keep cool; never gray |
| Firelit ground / warm mid | `#7A3E1F` | Ground under fire falloff |
| Fire orange | `#FF7A2F` | Core warm accent |
| Fire amber | `#FFB347` | Flame body / embers |
| Fire hot core | `#FFE08A` | Flame center / highlight |
| Wood mid | `#6B4226` | Logs, branches |
| Wood dark | `#3B2416` | Log shadow faces |
| Stone | `#4A4F55` | Fire ring, rocks |
| Player accent | `#E7834F` | Readable warm silhouette |
| Enemy body | `#090A12` | Near-black silhouette |
| Enemy eyes / embers | `#FF5A2A` | Additive glow, presentation only |
| UI cream | `#F2E6C8` | Existing HUD color, keep |
| UI accent | `#E7834F` | Selection, highlights, warnings |

## Scene Translation to Wii / GRRLIB / GX

### Campfire (hero prop)

- Stone ring: 8–10 low blocks arranged around `(0, 0, 0)`, with slight
  deterministic rotation/scale variation.
- Crossed logs inside the ring: 3–5 angled blocks.
- Flame: 3–5 layered camera-facing quads or small stacked blocks using
  additive/alpha blending, animated from a deterministic tick counter.
- Glow halo: one large soft additive quad around the fire; subtle embers as
  tiny bright quads/cubes rising on a fixed loop.
- **Gameplay source of truth stays in core:** `gc->campfire_light.radius` and
  `.intensity` drive the actual light. Visual flicker (slight position/color
  wobble) is presentation-only and must never alter core radius/intensity or
  consume the core RNG.

### Player and enemies

- Player: layered blocky silhouette — body, head, shoulder/arm blocks, and a
  small carried warm lantern in the right hand — so facing direction reads from
  above. The lantern emits a small additive amber core glow and casts a local
  `GX_LIGHT1` pool of light that is always dimmer than the campfire. Keep the
  existing warm orange identity.
- Enemies: near-black stacked blocks with two small glowing ember eyes. Eyes
  are a presentation-only accent; every alive enemy is still drawn regardless
  of light radius (FR-026), so gameplay readability is unchanged.
- Keep primitives cheap and fixed-count. Deterministic fixed-count procedural
  GX vertex emission is allowed (direct successor of the M7 box/quad
  emitters); dynamic mesh buffers, external model loaders, heap allocation,
  and retained mutable mesh banks remain banned.

### Environment dressing

- Add deterministic, non-gameplay decoration around the 60×60 clearing:
  blocky pine trees, bushes, rocks, grass tufts, mushrooms, and occasional
  lantern posts.
- Decoration must **not** affect collision, spawns, fuel, or gameplay RNG. It
  can be derived from `world_seed` with a presentation-local hash or, if it
  needs to be testable/shared, a small pure core decor list added later.
- Keep the playable ring readable: denser silhouettes at the edge, open
  ground near the fire.
- Lantern posts use additive glow sprites rather than extra hardware lights.

### Camera

- Playing: 3/4 chase camera with soft follow lag (platform presentation only),
  slightly closer and lower than the current fixed camera so the fire and
  silhouettes fill the frame.
- Mode select / pause / game over: slower, cinematic framing around the
  campfire (slow orbit or gentle push-in). This makes the boot screen feel like
  the reference poster rather than a debug overlay.
- Camera motion uses tick-derived timing for reproducible frame dumps; no
  wall-clock calls.

### Lighting, fog, and post-look

- Keep `GX_LIGHT0` (campfire) and `GX_LIGHT1` (player lantern/flashlight).
  `GX_LIGHT1` follows the player with a radius capped below the campfire's and
  brightness clamped strictly below the campfire's flickered `GX_LIGHT0`
  output every frame (black/off on the player-less menu). Extra lantern glow
  is faked with additive sprites, not extra hardware lights.
- Use cool ambient light and a dark blue-black clear color; let unlit ground
  and props fall off into darkness.
- Fake "post-processing" with what fixed-function GX can do cheaply:
  - dark depth fog or distance darkening,
  - a 2D vignette overlay drawn after the 3D pass,
  - additive glow quads around fire/embers/eyes,
  - warm/cool vertex-color or texture variation on faces.
- If we want a stronger pixel look, consider a low-resolution render target
  upscaled with nearest filtering, but only after measuring the Wii frame cost
  and confirming GX render-to-texture works cleanly with GRRLIB. Start with
  nearest-filtered pixel textures; that gets most of the look for much less
  risk.

### Materials and textures

- Small hand-made tiles: 16×16 or 32×32 pixels, `GX_NEAR` filtering, repeat
  wrapping. Ground tile with 2–3 variants; wood grain; stone; cloth.
- Prefer baked/static texture data or clearly bounded boot-time loading. Do not
  add heap calls in `src/core/` or `src/platform/`; verify any GRRLIB texture
  loader behavior before adopting it.
- Keep face colors driven by the palette above; avoid pure white/gray.

### UI and typography

- Replace the system-font look with a chunky pixel font from an OFL/CC0 source
  (for example Silkscreen or Press Start 2P) or a small custom bitmap glyph
  atlas. Do **not** copy the reference's font.
- Keep the existing warm cream HUD text and accent orange. Style:
  - top-center fuel bar with dark track and amber fill,
  - top-right timer + best time,
  - bottom-left carried wood icons/count,
  - mode select as stacked warm cards on a dark translucent panel,
  - pause/game-over panels with large titles, selected item highlighted in
    orange, and subtle fade-in.
- Add a small compass/arrow toward the campfire when the player is far away
  (reference UX idea; presentation only, derived from read-only player/fire
  positions).
- All HUD strings still come from pure core formatters; platform only draws.

### Audio direction (optional polish)

- Warm, sparse night ambience/music bed and soft UI click sounds would complete
  the mood. Use CC0 recordings only and extend the existing offline WAV → C
  array pipeline; do not copy reference audio.

## M8 Delivery Order and Guardrail Clarification

M8 (reference art upgrade) is delivered in two fixed, ordered stages:

1. **Stage 1 — Hero + enemies.** Faceted lantern-carrying woodsman and
   rock-golem enemies with ember eyes, plus shared mesh/model foundations.
   Stage 1 is independently reviewed, captured, and accepted first.
2. **Stage 2 — Campfire + lighting + environment.** Faceted campfire with
   smoke, dense pine forest perimeter and dressing, and tuned lighting/fog/
   atmosphere. Stage 2 starts only after Stage 1 acceptance.

M8 guardrail clarification (supersedes only M7's wording "no runtime mesh
 generation"): deterministic fixed-count procedural GX vertex emission from
 original primitive helpers is allowed, using stack locals and compile-time
 loop bounds. Still banned: dynamic mesh buffers, heap allocation of vertex/
 index arrays, external model/file loaders, runtime mesh decoders, cached
 mutable mesh banks, and any geometry from outside the project. All textures/
 geometry remain original; `assets/inspirations/*.jpeg` are aesthetic
 reference only and are never loaded, shipped, or copied.

## M8 Implementation Notes (Reference Art Upgrade)

### Palette roles

The M7 roles `0..16` (`NIGHT_VOID` through `UI_TRACK`) are unchanged. M8
appends 15 roles (`17..31`, `VISUAL_ROLE_COUNT == 32`):

| Role | Hex | Use |
|---|---|---|
| `HERO_PARKA` | `#D96B2BFF` | Layered parka torso/sleeves |
| `HERO_COLLAR` | `#E8B56AFF` | Collar ring/trim |
| `HERO_TROUSER` | `#4B4B33FF` | Olive trousers |
| `HERO_BOOT` | `#2B1D14FF` | Boots/gloves dark accents |
| `HERO_PACK` | `#6E4B2AFF` | Backpack canvas/leather |
| `HERO_BEDROLL` | `#C9B48CFF` | Horizontal bedroll |
| `HERO_SKIN` | `#C98F6BFF` | Face/nose cue |
| `HERO_CAP` | `#7E3A1CFF` | Cap crown/brim |
| `ENEMY_STONE` | `#2A2E3AFF` | Golem lit stone planes |
| `ENEMY_STONE_DARK` | `#161A24FF` | Golem shadowed rock planes |
| `PINE_LIGHT` | `#244230FF` | Pine tier highlights |
| `PINE_DARK` | `#132A20FF` | Pine tier shadow |
| `BARK` | `#33241AFF` | Trunks/logs/bark |
| `ASH` | `#1E1B1DFF` | Ash bed/charred log ends |
| `SMOKE` | `#6B707AFF` | Alpha smoke tint |

### Faceted model families

All M8 geometry is emitted per frame from fixed-count immediate-mode helpers
in `src/platform/platform_mesh.c` (`box`, tapered `frustum`, `cone`, horizontal
`prism`, `wedge`, hash-varied `rock`, camera-facing `billboard`) using flat
face normals, deterministic local shades, and the M7 vertex order
POS/NRM/CLR0/TEX0 (`src/platform/platform_models.c` composes the models):

- **Hero:** stocky woodsman — boots, legs, tapered parka torso, collar, head
  and nose cue, cap crown/brim, arms/gloves, backpack/flap, bedroll prism,
  0–4 carried bundle sticks, lantern cage/core; lantern mesh, additive glow,
  and `GX_LIGHT1` share `platform_models_player_lamp_world()`.
- **Rock golem:** legs/feet, irregular torso, head/brow/jaw, asymmetric
  shoulders, upper/forearm limbs, back plates, and additive ember eyes, with
  deterministic per-slot variation from integer hashes; dead slots emit no
  geometry.
- **Campfire:** low faceted ash disc, 12 hash-varied stone-ring boulders,
  5 crossed tapered logs with bark/charred ends and coal faces; separate smoke
  pass (~10 rising alpha billboards), additive pass (4 layered angular
  `FLAME` billboards, faceted hot core, 24 ember billboards, 2 halo billboards).
  Fuel-driven intensity comes read-only from `gc->campfire_light`; animation
  is derived from `anim_tick` and integer hashes.
- **Environment dressing:** 144 deterministic decor instances — tiered pines
  (48-instance outer ring), boulders, fallen logs, bushes, grass tufts,
  mushrooms, and lantern posts (cap 4, additive cage glow); pickup props are
  faceted branch/log segments with pale cut ends.

### Stage order and pass order

Stage 1 (hero + rock golems) was implemented, captured, and accepted before
Stage 2 (campfire + environment + lighting/atmosphere) began. The themed 3D
frame is drawn in strict pass order: **opaque** (ground, campfire, decor,
non-menu props/hero/enemies, lit + fogged) → **alpha smoke** (`GX_BM_BLEND`,
`SRCALPHA`/`INVSRCALPHA`, depth `LEQUAL`, depth write off, unlit) →
**additive** (campfire flame/core/embers/halo, lantern glows, hero glow, enemy
eyes, sparks; unlit, depth write off) → **2D UI** (fog disabled). Fog is linear
from 14 to 44 world units with warm orange/amber `GX_LIGHT0` (`#FFA85AFF`) and
cool blue-black ambient; exactly two hardware lights exist (`GX_LIGHT0`
campfire, `GX_LIGHT1` lantern with radius `6.5` / fraction `0.55`, clamped
below campfire flicker and black/off on the menu). The `textures_ok == false`
path still uses only the flat-colour scene and primitive overlay, with no M8
textured model calls.

### Reference-inspiration-only provenance

Everything above is original procedural/project work: textures are baked
offline by `tools/bake_textures.c` into
`src/platform/platform_textures_data.h` (20 entries, 67,648 static bytes);
geometry is fixed-count code in `src/platform/platform_mesh.c` and
`platform_models.c`. `assets/inspirations/*.jpeg` (six images) and the
reference repository are aesthetic reference only — never loaded by the game,
never shipped, and never copied into `src/`, `assets/visual/`, generated
headers, or build outputs. `assets/visual/CREDITS.md` records every M8 texture
and geometry class, with **Third-party assets: None**.

### M8 Guardrail Clarification

Matches `specs/008-reference-art-upgrade/contracts/visual-assets.md` §4:

- **Still banned:** dynamic mesh buffers, heap allocation of vertex/index
  arrays, external model/file loaders, runtime mesh decoders, cached mutable
  mesh banks, or any geometry source from outside the project.
- **Allowed:** deterministic fixed-count procedural vertex emission from
  original primitive helpers (the direct successor of M7's box/quad emission),
  using stack locals and GX immediate mode with compile-time loop bounds.

This supersedes only M7's wording "no runtime mesh generation". M7's texture,
font, credits, fallback, and no-copy provenance rules remain in force.

## Implementation Phases (proposed M7)

1. **Style lock:** finalize palette, texture set, font license, and three
   target screenshots (campfire close-up, gameplay chase view, mode-select).
2. **Hero pass:** campfire ring/flame/embers/glow, player silhouette, enemy
   eyes, fog/vignette, and lighting/flicker tuning. Biggest visual win.
3. **Environment pass:** deterministic trees/rocks/grass/mushrooms/lanterns
   and edge silhouettes.
4. **UI pass:** pixel font, HUD skin, mode-select/pause/game-over panels,
   menu camera, compass.
5. **Polish and hardware pass:** frame budget on real Wii, TV gamma check,
   deterministic frame-dump check, optional low-res render target experiment.

## M9 Delivery Order and Guardrails (Inspiration Mood, UI, Gameplay & View Polish)

M9 is delivered in three ordered, independently acceptable stages:

1. **Stage 1 — Visual mood, layers, atmosphere, framing.** Gap review first,
   then layered forest composition (distant ridge, mid pine wall, outer pines,
   ferns/understory), deeper cool night vs stronger warm firelight, richer
   embers/smoke/glow, varied menu/gameplay/showcase framing.
2. **Stage 2 — Cohesive ember-lit UI, current-mode indicator, carried bundle.**
   One pixel-interface language across mode select/HUD/pause/game-over with
   clear hierarchy and hints; `MODE: <name>` from `game_mode_info(es->mode)`
   on HUD/pause/game-over; readable carried-wood bundle hidden at zero and
   exact for the default carry limit.
3. **Stage 3 — Balance, enemy stick theft, interaction clarity, feedback, full
   evidence.** Retuned mode pacing, deterministic catch theft with protection
   window, pickable-vs-decoration cues, range target highlight and exact
   prompts (`A: PICK UP`, `A: STOKE`, `CARRY FULL`), immediate HUD feedback
   (`+1 WOOD`, `STOKED`, `STOLEN!`), and complete capture/determinism/
   performance/fallback/provenance validation.

M9 guardrails (remain in force alongside M7/M8):

- Fixed-count deterministic procedural GX only; compile-time/fixed loop bounds
  and stack locals. No heap, no dynamic vertex/index buffers, no runtime
  loaders/models/textures.
- Two hardware lights unchanged (`GX_LIGHT0` campfire, `GX_LIGHT1` lantern);
  lantern strictly subordinate to a lit campfire and off on the menu.
- Presentation reads EGM through `const` pointers only; no EGM writes, no
  `CoreRng`/wall clock in presentation; 60 Hz fixed tick unchanged.
- Existing screens, labels, item counts, controls, flow, 4:3 layout and pixel
  font preserved; fallback path stays primitive and playable.
- `assets/inspirations/*.jpeg` remain aesthetic-only: never loaded, shipped,
  or copied; no third-party visual assets added; provenance/credits updated
  per stage and recorded in `specs/009-mood-ui-gameplay-polish/evidence.md`.

### M9 Stage 1 Implementation Notes (recorded at Stage 1 acceptance)

- **Layered forest composition:** deterministic phases generate 48 outer-ring
  pines (`0.68..0.94*half`), a 36-pine mid wall (`0.42..0.68*half`) in 40
  angular sectors with cardinal sectors 0/10/20/30 skipped as open lanes,
  24 `DECOR_RIDGE` conifer silhouettes in `[0.98,1.35]*half` with 3.0 pair
  spacing, and mixed scatter up to 180 total decor instances including
  `DECOR_FERN` (inner-band still restricted to grass/fern/mushroom/low rock;
  lantern cap 4; 1.6 spacing, 6.0 fire keep-out, 2.5 prop clearance, 1.0 edge
  margin unchanged).
- **4 new palette roles:** `FOREST_RIDGE` for ridge silhouettes/fog depth,
  `UNDERSTORY` for fern/misted low cover, `PICKUP_CUE` reserved for Stage 3
  pickable cues (palette landed in Stage 1), and `UI_PANEL_EDGE` reserved for
  Stage 2 ember UI (palette landed in Stage 1); 36 roles total, 144 bytes.
- **Night/fire atmosphere:** clear backdrop `0x05/0x08/0x12`, fog
  `0x05080FFF`, linear fog `12.0..38.0`, ambient `AMBIENT_NIGHT` scaled
  `190/256`; campfire `DIFFUSE_LIGHT 0xFFB066FF`, gain `0.90f` (max channel
  `0.90`, no white clip), flicker salt/min unchanged. Exactly two lights:
  `GX_LIGHT0` campfire, `GX_LIGHT1` lantern at radius `6.5`, fraction `0.55`,
  min `0.94`, strictly clamped below campfire and loaded black on menu.
- **Campfire counts:** stones 12, logs 5, flame layers 4, embers **32**,
  smoke puffs **12**, additive halo/glow retained and scaled by read-only
  `campfire_light.intensity`.
- **Ground/composition:** visual ground/backdrop `±44.0` via fixed 16×16
  deterministic textured grid; playable `world_half_size=30` unchanged.
  Ridge bases sit on visual ground; no collision/spawn/fuel/telemetry change.
- **Framing:** menu orbit radius `10.2`, height `4.7`, look `1.35`, shift
  `6.0`; gameplay chase height `7.2`, back `10.8`, look `0.65`, smoothing
  `31q8`; showcase windows keep hero 150/60, enemy 420/30, campfire 540/60
  and add wider forest framing start 600, span 90, radius `7.8`, height `3.4`,
  look `1.2` (paused 600–659 per standard timeline; visible playing from 660).
- **Fallback:** flat palette blocks added for ridge/fern/fallen-log; new
  textured helpers never called on fallback; no heap/dynamic buffers/wall
  clock/`CoreRng`.

### M9 Stage 2 Implementation Notes (recorded at Stage 2 acceptance)

- **Ember-lit UI language:** one pixel-interface skin across mode select, HUD,
  pause and game-over using existing palette roles: `UI_PANEL` fill,
  `UI_PANEL_EDGE` warm border (unselected) / `UI_ACCENT` selected border,
  2 px inner top accent strip and bottom corner ticks, accent selected left
  bars (6 px menu cards, 4 px pause/game-over rows), cream primary text,
  muted descriptions/hints, accent selection/record/emphasis. Static and
  deterministic; no new atlas, font, or texture.
- **Screen layout (640×480 textured):**
  - Menu panel `(120,72,400,336)`; title `"NIGHT FIRE"` centered `y=92`
    scale 4; subtitle `"SELECT MODE"` `y=132` scale 1 muted; cards
    `x=150, y=148+m*82, w=340, h=72` with name `(cx+24, cy+10)` scale 2,
    description `(cx+24, cy+34)` scale 1 muted, best `(cx+24, cy+52)` scale 1;
    hint `"D-Pad: Select   A: Start"` centered `y=436` scale 1 muted.
  - HUD: mode text `(16,16)` scale 2 + accent underline; bordered fuel bar
    `(200,18,240,14)` with inset amber fill and centered fuel value `y=4`;
    timer/best right-aligned to `x=624` at `y=16/30`; `"WOOD"` caption
    `(16,434)` + carried `(16,448)` bottom-left; compass unchanged centered
    `(320,432)`; prompt (`y=392`) and feedback (`y=366`) slots reserved clear
    for Stage 3.
  - Pause panel `(170,120,300,240)`; title `y=136` scale 3; mode line
    centered `y=168` scale 2 + accent underline; four rows `x=190`,
    `w=260`, `y=192+i*34`, `h=28`; hint `"D-Pad: Select   A: Confirm"`
    centered `y=338`.
  - Game-over panel `(150,84,340,312)`; title `y=128` scale 3; rows
    `label_x=174`, `value_x=300`: TIME `y=176` scale 2, MODE `y=210` scale 2
    (`info->name`), BEST `y=244` scale 2 (existing `"Best: --:--"` string);
    `NEW RECORD!` centered `y=280` scale 2 accent when flagged; two item rows
    `x=170, w=300, y=312+i*34, h=28`; hint centered `y=380`.
- **Current-mode indicator:** derived read-only every frame from
  `game_mode_info(es->mode)->name` (invalid mode falls back Survival) on HUD
  top-left, pause line, and game-over MODE row; longest `"MODE: HARDCORE"`
  ends at `x=182 < 200` (fuel bar left).
- **Carried bundle:** `visual_bundle_sticks(carried_count, carry_limit)` in
  core maps `0..4` sticks (exact `min(carried,4)` for limits ≤4; `1..4`
  proportional for larger limits); hero bundle draws `0` sticks as no
  geometry, back-left cluster of up to 4 faceted sticks with per-kind body
  tint and `PICKUP_CUE` cut-end caps, readable from chase and close-up,
  updated every frame from read-only `gc->carried_count`/`carried_kinds[]`.
- **Fallback:** primitive menu/pause/game-over panel geometry/colors retained
  at M8 sizes (game-over panel stays `y=100,h=280`); HUD retains M6 flat
  proportional bar; no textured UI helper invoked on fallback. New Stage 2
  textured helpers fill only the textured path.

### M9 Stage 3 Implementation Notes (recorded at Stage 3 acceptance)

- **Pickable-vs-decor cue:** only active wood props read as collectable.
  Props render a brighter wood tint with pale cut-end accents
  (`VISUAL_ROLE_PICKUP_CUE`, first Stage 3 use of the Stage 1 role) on the
  existing white tile; decorative fallen logs switched to dark `BARK` cut
  ends so nothing decorative carries the pickable signal. Verified in
  `m9_s3_target_pickup_prompt_frame10250.png` /
  `m9_s3_pickable_vs_decor_frame10315.png`.
- **Ranged highlight:** one warm pulsing 12-segment target ring at the
  in-range prop or the campfire (`A: STOKE`), plus one glint quad per active
  prop, drawn in the additive pass from the read-only pure
  `wood_interact_target()` result — fixed-count, `anim_tick`-driven
  (`visual_cos_q15`/`visual_sin_q15`/`visual_flicker01`), no heap or
  dynamic buffers, decor never highlighted.
- **Prompt/feedback language:** two reserved centered pixel-font slots —
  prompt `(320, 392)` (`A: PICK UP` / `A: STOKE` / `CARRY FULL`) and
  feedback `(320, 366)` with priority `STOLEN!` > `STOKED` > `+1 WOOD`;
  pickup/stoke feedback is cream, theft and cap states use the accent
  (`CARRY FULL`/`STOLEN!`), carried text flashes accent on pickup. Strings
  land same-frame with the state change; timers (30 ticks) freeze on
  pause/game-over and reset on restart.
- **Theft shrink:** the Stage 2 bundle geometry shrinks purely from the
  read-only carried count (`3→2→1→0` in `m9_s3_theft_*` /
  `m9_s3_bundle_hidden_after_theft_frame11200.png`); no cached or EGM
  display field.
- **Atmosphere at low fuel:** firelight remains the brightest anchor at
  low fuel (pixel-verified: global max luminance stays in the campfire
  region in `m9_s3_chill_near_low_fuel_frame18360.png`) with coherent
  dimming (frame mean luminance 14.7 near-normal → 6.4 near-low) and the
  HUD staying readable — matching the Stage 1 guardrails and
  `contracts/visual-assets.md` wording.
- **Provenance:** all Stage 3 geometry is original deterministic
  fixed-count procedural GX; the only new asset is the derived CC0
  `theft.wav` (`assets/audio/CREDITS.md`); the texture catalog is
  unchanged; `assets/inspirations/*.jpeg` remain aesthetic-only — never
  loaded, shipped, or copied (see also the M9 delivery-order guardrails
  above and the reference-inspiration-only provenance section).

## Guardrails and Acceptance

- No gameplay/balance changes from art work; M1–M6 rules and EGM boundaries
  stay intact.
- No heap calls, no nondeterminism in core, no hardware headers in core.
- Platform reads core state only; no writes back into `ElephantState` or
  `GoldfishContext`.
- All assets original or clearly licensed (CC0/OFL); record credits.
- Visual acceptance: a screenshot at gameplay start should immediately read as
  "night forest campfire" — warm lit center, dark blue edges, readable player
  and wood, minimal cream HUD — and remain recognizable at 640×480.
- Performance acceptance: stable 60 Hz tick with the visual pass enabled on
  Dolphin and real Wii; no regression in existing host tests or boundary
  guards.
