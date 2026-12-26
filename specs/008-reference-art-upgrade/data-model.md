# Data Model: M8 — Reference Art Upgrade

**Feature**: `specs/008-reference-art-upgrade`
**Date**: 2026-12-26
**Status**: Planned

M8 adds **no fields** to `ElephantState` or `GoldfishContext` and changes **no
persisted format**. Everything below is either a pure value helper in
`src/core/`, `static const` asset data, or transient platform presentation
state in `src/platform/`. All geometry reads EGM state through `const`
pointers only.

---

## 1. Existing EGM State (unchanged, read-only inputs)

| Struct | Pin | Fields read by M8 presentation |
|--------|-----|--------------------------------|
| `ElephantState` | `sizeof == 1268` | `world_seed` (decor layout), `mode`/`balance.carry_limit` (bundle stick range), `static_props[].x/.z/.kind/.active` (pickup props + decor clearance), `enemies[].x/.z/.alive`, `enemy_count` |
| `GoldfishContext` | `sizeof == 5992` | `player.pos_x/.pos_z/.yaw` (hero position/facing, lamp anchor, enemy facing), `carried_count` + `carried_kinds[]` (carried wood bundle presentation only), `campfire_light.radius/.intensity` (fuel-driven fire visuals + lighting, gameplay screens), `flow.screen` (menu vs gameplay/pause/game-over), `sparks[]` (existing additive sparks) |
| `BalanceConfig` | `sizeof == 212` | `carry_limit` (read-only visual bundle scale), `campfire_light_radius_max`/`campfire_light_intensity_max` (menu diorama lighting only, as in M7) |

No M8 code assigns to any EGM field. No new core RNG calls. Host layout pins
and M1–M7 tests stay unchanged.

---

## 2. Palette Extension (`visual_theme.h`)

Existing 17 `VisualRole` values and their exact RGBA bytes are **unchanged**.
New roles are appended before `VISUAL_ROLE_COUNT` so existing enum values stay
stable.

```c
typedef enum VisualRole {
    /* 0..16: existing M7 roles, values unchanged */
    VISUAL_ROLE_NIGHT_VOID = 0,
    /* ... */
    VISUAL_ROLE_UI_TRACK,            /* 16 */

    /* M8 additions (17..31) */
    VISUAL_ROLE_HERO_PARKA,          /* 17 */
    VISUAL_ROLE_HERO_COLLAR,         /* 18 */
    VISUAL_ROLE_HERO_TROUSER,        /* 19 */
    VISUAL_ROLE_HERO_BOOT,           /* 20 */
    VISUAL_ROLE_HERO_PACK,           /* 21 */
    VISUAL_ROLE_HERO_BEDROLL,        /* 22 */
    VISUAL_ROLE_HERO_SKIN,           /* 23 */
    VISUAL_ROLE_HERO_CAP,            /* 24 */
    VISUAL_ROLE_ENEMY_STONE,         /* 25 */
    VISUAL_ROLE_ENEMY_STONE_DARK,    /* 26 */
    VISUAL_ROLE_PINE_LIGHT,          /* 27 */
    VISUAL_ROLE_PINE_DARK,           /* 28 */
    VISUAL_ROLE_BARK,                /* 29 */
    VISUAL_ROLE_ASH,                 /* 30 */
    VISUAL_ROLE_SMOKE,               /* 31 */
    VISUAL_ROLE_COUNT                /* 32 */
} VisualRole;
```

| Role | RGBA `u32` | Use |
|------|-----------|-----|
| `HERO_PARKA` | `0xD96B2BFF` | Orange parka body/sleeves |
| `HERO_COLLAR` | `0xE8B56AFF` | Fur/collar trim, cuffs accent |
| `HERO_TROUSER` | `0x4B4B33FF` | Olive trousers |
| `HERO_BOOT` | `0x2B1D14FF` | Boots, gloves, belt |
| `HERO_PACK` | `0x6E4B2AFF` | Canvas backpack |
| `HERO_BEDROLL` | `0xC9B48CFF` | Rolled bedroll |
| `HERO_SKIN` | `0xC98F6BFF` | Face/hands |
| `HERO_CAP` | `0x7E3A1CFF` | Cap crown/brim |
| `ENEMY_STONE` | `0x2A2E3AFF` | Golem lit/top stone faces |
| `ENEMY_STONE_DARK` | `0x161A24FF` | Golem undersides/crevices |
| `PINE_LIGHT` | `0x244230FF` | Upper pine tiers |
| `PINE_DARK` | `0x132A20FF` | Lower pine tiers / shadow foliage |
| `BARK` | `0x33241AFF` | Pine trunks, logs |
| `ASH` | `0x1E1B1DFF` | Campfire ash/coal bed |
| `SMOKE` | `0x6B707AFF` | Smoke billboard tint |

`VISUAL_ROLE_COUNT == 32`, `sizeof(VisualPalette) == 128` bytes. All existing
helpers (`visual_color`, `visual_mix_rgba`, `visual_scale_rgba`) continue to
operate over the extended table; invalid roles still return `NIGHT_VOID`.

---

## 3. Carried-Wood Presentation Helper (`visual_motion.h`)

```c
/* Number of visible stick segments (0..4) for a carried-wood bundle.
 * Pure: derived from read-only carried count and carry limit only. */
u32 visual_bundle_sticks(u32 carried_count, u32 carry_limit);
```

| Input condition | Output |
|-----------------|--------|
| `carried_count == 0` or `carry_limit == 0` | `0` |
| Clamp `carried = min(carried_count, carry_limit)` | — |
| `carry_limit == 1` and `carried == 1` | `1` |
| `carry_limit > 1` | `1 + ((carried - 1) * 3) / (carry_limit - 1)` → `1..4` |
| Any input | Always in `[0, 4]`; monotonic non-decreasing in `carried`; never exceeds 4 |

Examples for `carry_limit == 8`: `0→0, 1→1, 2→1, 3→1, 4→2, 5→2, 6→3, 7→3,
8→4`. Uses integer arithmetic only; identical on host and Wii.

Presentation rules:
- The bundle is hidden when the function returns 0.
- Stick count updates automatically on pickup/stoke/restart because it is
  derived each frame from `gc->carried_count` (no stored copy).
- `gc->carried_kinds[]` may select branch/log tint per visible stick; it never
  changes count or gameplay.

---

## 4. Decoration Layout Extension (`decor_layout.h`)

```c
#define MAX_DECOR 160
#define DECOR_TARGET_COUNT 144
#define DECOR_PINE_RING_COUNT 48
#define DECOR_PINE_RING_MIN_FRAC 0.68f
#define DECOR_PINE_RING_MAX_FRAC 0.94f
#define DECOR_INNER_CLEAR_RADIUS 6.0f
#define DECOR_PROP_CLEARANCE 2.5f
#define DECOR_MIN_SPACING 1.6f
#define DECOR_EDGE_MARGIN 1.0f
#define DECOR_MAX_ATTEMPTS 24

typedef enum DecorKind {
    DECOR_PINE = 0,
    DECOR_BUSH,
    DECOR_ROCK,
    DECOR_GRASS,
    DECOR_MUSHROOM,
    DECOR_LANTERN,
    DECOR_FALLEN_LOG,     /* M8 addition, appended after M7 kinds */
    DECOR_KIND_COUNT      /* == 7 */
} DecorKind;

typedef struct DecorInstance {
    f32 x, z;
    f32 yaw_deg;
    f32 scale;
    u8  kind;
    u8  variant;
    u8  active;
    u8  pad;
} DecorInstance;          /* sizeof == 20, unchanged */
```

### Layout algorithm contract

1. Zero-fill `out[0..cap)`; `target = min(cap, DECOR_TARGET_COUNT)`.
2. **Phase A — pine ring** (slots `0 .. min(DECOR_PINE_RING_COUNT, target)-1`):
   place pines in deterministic angular sectors around the clearing at radius
   `[0.68, 0.94] * world_half_size` with hash-jittered angle within sector,
   radius, yaw, scale, and variant. Each slot retries up to
   `DECOR_MAX_ATTEMPTS` against bounds, fire keep-out, prop clearance, and
   spacing. With `props == NULL` (menu diorama), all `DECOR_PINE_RING_COUNT`
   slots succeed for the project test seed and produce active `DECOR_PINE`
   instances all around the clearing.
3. **Phase B — mixed scatter** (remaining slots up to `target`): use the
   existing band/radius/retry method; kinds by band:
   - outer band: pines, bushes, boulders, fallen logs, grass, mushrooms,
     lantern posts (cap 4 total across layout),
   - mid band: bushes, boulders, fallen logs, grass, mushrooms, lantern posts
     (no pines),
   - inner band (radius 6..~11.4): grass, mushrooms, and low rock variants
     only (no pines, no fallen logs, no tall clutter on gameplay lanes).
4. Return the count of active instances placed.

### Invariants (unchanged or strengthened)

| Property | Contract |
|----------|----------|
| Determinism | Same `(world_seed, world_half_size, props, prop_count, cap)` → byte-identical `out`. |
| Bounds | Every active instance within `[-half+1, half-1]` on both axes. |
| Fire keep-out | Every active instance has `x² + z² ≥ 6.0²`. |
| Prop clearance | Every active instance is at least `2.5` from every active `StaticProp`. |
| Spacing | Every pair of active instances is at least `1.6` apart. |
| Count | `≤ min(cap, DECOR_TARGET_COUNT)`; unused entries zero/`active=0`; no write outside `out[0..cap)`. |
| Pine ring | Menu (`props == NULL`) produces `DECOR_PINE_RING_COUNT` active pines in the outer ring for the project seed; gameplay may skip only where props/bounds/spacing block. |
| Fallen logs | `DECOR_FALLEN_LOG` appears only outside the inner band, with deterministic hash selection for some mid/outer scatter slots across seeds. |
| Gameplay | Reads only `StaticProp`; never writes EGM; never calls `CoreRng`; no heap/wall clock. |

Platform storage: 160 × 20 = **3,200 bytes** in `.bss` inside
`PlatformVisualState`.

---

## 5. Texture Catalog (`platform_textures_data.h`)

All tiles remain original procedural RGBA8, GX 4×4 tiled, `static const`,
nearest filtered. Existing 11 entries keep their names/sizes/contents.

| Enum | Size | Stage | Purpose |
|------|------|-------|---------|
| `PLATFORM_TEX_PARKA` | 16×16 | 1 | Orange cloth weave for parka/sleeves |
| `PLATFORM_TEX_TROUSER` | 16×16 | 1 | Dark olive trouser weave |
| `PLATFORM_TEX_PACK` | 16×16 | 1 | Worn canvas pack grain |
| `PLATFORM_TEX_BARK` | 16×16 | 2 | Pine bark/trunks/logs |
| `PLATFORM_TEX_PINE` | 16×16 | 2 | Dark needle/facet grain |
| `PLATFORM_TEX_GOLEM` | 16×16 | 1 | Cool dark stone with sparse ember fissure pixels |
| `PLATFORM_TEX_ASH` | 16×16 | 2 | Charred ash/coal bed |
| `PLATFORM_TEX_FLAME` | 32×32 | 2 | Hard-edged angular flame silhouette (alpha) |
| `PLATFORM_TEX_SMOKE` | 32×32 | 2 | Soft wispy smoke (alpha) |

`PLATFORM_TEX_COUNT` grows from 11 to 20. Static texture bytes:
- existing: 52,288 bytes,
- new 16×16 tiles: 7 × 1,024 = 7,168 bytes,
- new 32×32 tiles: 2 × 4,096 = 8,192 bytes,
- total: **67,648 bytes** (~66 KiB).

`platform_textures_init()` validates every new array length and descriptor; a
mismatch returns false and the renderer uses the existing flat fallback.
`tools/bake_textures.c` self-checks each new tile's generated byte count and
keeps the generated font atlas unchanged.

---

## 6. Visual Part Catalog (platform models)

All models are original compositions from `platform_mesh` fixed primitives.
Local convention: +Y up, ground plane y=0, local +Z = actor forward.

### 6.1 Hero (Stage 1)

| Part | Geometry | Palette/material | Notes |
|------|----------|------------------|-------|
| Boots (×2) | Faceted tapered boxes | `HERO_BOOT`, trouser/leather tile | Slight toe wedge forward for facing |
| Legs (×2) | Tapered prisms + knee facet | `HERO_TROUSER` + trouser tile | Hip separation ~0.15 lateral |
| Parka torso | Faceted tapered prism/box, wider shoulders/hem | `HERO_PARKA` + parka tile | Layered hem/collar overhang |
| Collar/hood ring | 6–8 wedge/box segments | `HERO_COLLAR` | Reads as fur collar from all sides |
| Head | Faceted box/tapered cube + nose wedge | `HERO_SKIN` | Face direction cue |
| Cap | Tapered crown + forward wedge brim | `HERO_CAP` | Strong front/back silhouette cue |
| Arms/gloves (×2) | Tapered prisms + glove block | `HERO_PARKA`, `HERO_BOOT` | Right arm reaches lantern anchor |
| Backpack | Faceted pack + top flap | `HERO_PACK` + pack tile | Sits on back (-Z) |
| Bedroll | Horizontal octagonal prism on pack | `HERO_BEDROLL` | Reads from side/back |
| Carried bundle | 0–4 small tapered branch/log prisms | `WOOD`/`WOOD_DARK` | Count from `visual_bundle_sticks(carried_count, carry_limit)`; hidden at 0 |
| Lantern frame + core | Small faceted cage + bright core prism/glow | `WOOD_DARK` frame, `FIRE_AMBER` glow | World anchor from shared `player_lamp_world()` |

Presentation fields: walk phase/bob derived from read-only movement (platform
tick accumulator) and `anim_tick`; idle micro-sway from `visual_sin_q15`.
Facing from `gc->player.yaw`. Lantern anchor shared with `GX_LIGHT1` and the
additive lamp glow; brightness rule unchanged (radius 6.5, fraction 0.55,
clamped below campfire flickered brightness, black on menu).

### 6.2 Enemy rock golem (Stage 1)

| Part | Geometry | Palette/material | Notes |
|------|----------|------------------|-------|
| Legs/feet (×2) | Short irregular rock/tapered blocks | `ENEMY_STONE_DARK` + golem tile | Ground contact at y=0, stance width varies |
| Torso | Large irregular rock polyhedron (hash-jittered template) | `ENEMY_STONE` + golem tile | Hunched, wider at shoulders |
| Head | Faceted rock + heavy brow wedge + jaw plane | `ENEMY_STONE`, `ENEMY_STONE_DARK` | Brow overhangs eye anchors |
| Shoulders (×2) | Asymmetric rock boulders | `ENEMY_STONE` | Hash-varied scale/offset |
| Arms (×2) | Upper + forearm tapered/rock prisms | `ENEMY_STONE_DARK`/`ENEMY_STONE` | One arm lean variant from hash |
| Back plates | 2–3 wedge/rock shards | `ENEMY_STONE_DARK` | Silhouette from back/side |
| Ember eyes (×2) | Additive billboards + optional small glow | `ENEMY_EYES` | Positioned on head front along player-facing vector; always drawn when alive |

Per-slot variation: derived from `visual_hash2(slot_index, salt)` for scale
(about `0.90..1.12`), shoulder asymmetry, plate offsets/yaw, and arm lean.
Body yaw faces player `(dx,dz)` using the same direction as eyes, with a safe
default when coincident. Destroyed slots draw nothing (opaque or additive).

### 6.3 Campfire (Stage 2)

| Element | Geometry/pass | Notes |
|---------|---------------|-------|
| Ash bed | Low faceted octagonal disc, opaque | `ASH` + ash tile; y≈0.03 |
| Stone ring (10–12) | Irregular rock polyhedra ring radius ~1.05–1.25 | Hash-varied size/yaw/height, `STONE`/golem-ish stone tile |
| Logs (4–5) | Chunky tapered faceted logs crossed/leaned, dark/charred end faces + small coal faces | `BARK`/`WOOD_DARK`/`WOOD` + bark/wood tiles |
| Flame (3–4 layers) | Angular flame cutout billboards + faceted core | Additive, `TEX_FLAME`/`TEX_GLOW`, palette orange/amber/core; flicker from `anim_tick` hash |
| Embers (24) | Additive billboards rising on deterministic loops | `FIRE_AMBER`; dim with intensity |
| Smoke (~10) | Alpha-blended billboards rising slowly/fading | `TEX_SMOKE`, `SMOKE` tint; dim with intensity; separate alpha pass |
| Halo (1–2 layers) | Radial additive glow billboard(s) | `TEX_GLOW`, `FIRE_ORANGE`; alpha scaled by intensity |

All flame/ember/smoke/glow animation derives from `anim_tick` and read-only
`light_intensity` (`gc->campfire_light.intensity`, or mode-max on menu). Fuel
response: flames/glow/embers/smoke shrink/dim as intensity falls; low ember/
coal floor keeps a coherent game-over fire; campfire remains brightest when
lit.

### 6.4 Environment dressing and props (Stage 2)

| Kind | Geometry | Material |
|------|----------|----------|
| `DECOR_PINE` | Trunk prism + 3–4 tiered conical frustums with per-tier yaw offset; height scaled by instance | `BARK`/`PINE_DARK`/`PINE_LIGHT` |
| `DECOR_BUSH` | 2–3 faceted foliage lumps | Ground/pine tints |
| `DECOR_ROCK` | 1–3 faceted irregular boulders | `STONE`/`ENEMY_STONE` tones |
| `DECOR_FALLEN_LOG` | Tapered horizontal faceted log + cut end | `BARK`/`WOOD_DARK` |
| `DECOR_GRASS` | 3–4 crossed angled blade fins | Dark green tint |
| `DECOR_MUSHROOM` | Stem prism + faceted cone cap | Cream/green + orange-tinted cap |
| `DECOR_LANTERN` | Post prism + bracket + faceted cage + additive glow | `WOOD_DARK` + `FIRE_AMBER` glow aligned to cage |
| Pickup branch/log (`StaticProp`) | Faceted tapered stick/log segment, pale cut end | `WOOD`/`WOOD_DARK` |

---

## 7. Presentation State and EGM Classification

`PlatformVisualState` (file-static in `platform_render.c`, `.bss`) grows with
transient animation fields only:

```c
typedef struct PlatformVisualState {
    /* existing M7 fields unchanged: anim_tick, last_screen, decor_*,
     * decor_count, DecorInstance decor[MAX_DECOR] (now 160 entries), camera */
    /* M8 presentation-only additions */
    f32 walk_phase;        /* accumulated step phase from read-only movement */
    f32 last_player_x;     /* previous tick player pos for movement delta */
    f32 last_player_z;
    bool walk_valid;       /* reset on screen/session change */
} PlatformVisualState;
```

| Entity | Classification | Persisted? | Notes |
|--------|----------------|------------|-------|
| Extended `VisualPalette` | Pure constant | No | `.rodata`, 128 bytes |
| `visual_bundle_sticks()` | Pure helper | No | Stateless integer mapping |
| `DecorInstance[160]` | Platform presentation | No | Regenerated on seed/screen change |
| `PlatformVisualState` | Platform presentation | No | Camera, tick, decor, walk phase |
| Texture data header | Pure constant | No | `.rodata`, 67,648 bytes |
| Mesh emitters / part transforms | Stack/locals per frame | No | Fixed-size loops, no retained mesh bank |
| `ElephantState` / `GoldfishContext` / `BalanceConfig` | Existing EGM | Unchanged | **No M8 fields or writes** |

**Validation rules**
- Hero bundle: `0 <= sticks <= 4`; `0` when `carried_count == 0`; updates on
  pickup/stoke/restart; reset on new session because `gc->carried_count` resets.
- Enemy: only `alive` slots draw opaque + eye geometry; variation deterministic
  per slot; facing uses player position read-only; no gameplay mutation.
- Campfire: all visual levels clamp `intensity` to `[0,1]`; no write to
  `gc->campfire_light`; no extra hardware lights; smoke/glow never draw over
  2D UI (2D pass comes after).
- Decor: bounds/keep-out/clearance/spacing/kind rules hold for every active
  instance; no writes outside output capacity.
- Determinism: no wall-clock reads; presentation clock is `anim_tick`;
  changing seed changes decor deterministically only.

---

## 8. Struct / Constant Pins for Tests

| Pin | Expected | Change |
|-----|----------|--------|
| `VISUAL_ROLE_COUNT` | `32` | was 17 |
| `sizeof(VisualPalette)` | `128` | was 68 |
| First 17 palette entries | M7 values | unchanged |
| New 15 palette entries | values in §2 | new |
| `MAX_DECOR` | `160` | was 96 |
| `DECOR_TARGET_COUNT` | `144` | was 72 |
| `DECOR_PINE_RING_COUNT` | `48` | new |
| `DECOR_PINE_RING_MIN_FRAC/MAX_FRAC` | `0.68f` / `0.94f` | new |
| `DECOR_KIND_COUNT` | `7` | was 6 |
| `sizeof(DecorInstance)` | `20` | unchanged |
| `DECOR_INNER_CLEAR_RADIUS` | `6.0f` | unchanged |
| `DECOR_PROP_CLEARANCE` | `2.5f` | unchanged |
| `DECOR_MIN_SPACING` | `1.6f` | unchanged |
| `DECOR_EDGE_MARGIN` | `1.0f` | unchanged |
| `DECOR_MAX_ATTEMPTS` | `24` | unchanged |
| `PLATFORM_TEX_COUNT` | `20` | was 11 |
| `sizeof(ElephantState)` | `1268` | unchanged (M6 pin) |
| `sizeof(GoldfishContext)` | `5992` | unchanged (M6 pin) |
| `sizeof(BalanceConfig)` | `212` | unchanged (M6 pin) |
| `PLATFORM_LAMP_RADIUS` | `6.5f` | unchanged |
| `PLAYER_LAMP_INTENSITY_FRAC` | `0.55f` | unchanged |
