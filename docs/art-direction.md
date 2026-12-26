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
- Keep primitives cheap and fixed-count; no runtime mesh generation or heap.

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
