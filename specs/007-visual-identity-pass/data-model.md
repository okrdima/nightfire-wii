# Data Model: M7 — Visual Identity Pass

**Feature**: `specs/007-visual-identity-pass`
**Date**: 2026-12-22
**Status**: Planned

M7 adds no fields to `ElephantState` or `GoldfishContext` and changes no
persisted format. Everything below is either a pure value type in
`src/core/` or transient platform presentation state in `src/platform/`.

---

## 1. Palette and Roles (`visual_theme.h`)

```c
typedef enum VisualRole {
    VISUAL_ROLE_NIGHT_VOID = 0,
    VISUAL_ROLE_GROUND_SHADOW,
    VISUAL_ROLE_AMBIENT_NIGHT,
    VISUAL_ROLE_FIRELIT_GROUND,
    VISUAL_ROLE_FIRE_ORANGE,
    VISUAL_ROLE_FIRE_AMBER,
    VISUAL_ROLE_FIRE_CORE,
    VISUAL_ROLE_WOOD,
    VISUAL_ROLE_WOOD_DARK,
    VISUAL_ROLE_STONE,
    VISUAL_ROLE_PLAYER,
    VISUAL_ROLE_ENEMY_BODY,
    VISUAL_ROLE_ENEMY_EYES,
    VISUAL_ROLE_UI_CREAM,
    VISUAL_ROLE_UI_ACCENT,
    VISUAL_ROLE_UI_PANEL,
    VISUAL_ROLE_UI_TRACK,
    VISUAL_ROLE_COUNT
} VisualRole;

typedef struct VisualPalette {
    u32 rgba[VISUAL_ROLE_COUNT];   /* 0xRRGGBBAA, exact values in research D2 */
} VisualPalette;
```

| Role | RGBA `u32` | Use |
|------|-----------|-----|
| `NIGHT_VOID` | `0x06090FFF` | Clear colour, fog, vignette base |
| `GROUND_SHADOW` | `0x0B1018FF` | Unlit ground tint |
| `AMBIENT_NIGHT` | `0x1B2430FF` | Cool ambient light / ground base |
| `FIRELIT_GROUND` | `0x7A3E1FFF` | Warm ground accent near fire |
| `FIRE_ORANGE` | `0xFF7A2FFF` | Outer flame, selection glow |
| `FIRE_AMBER` | `0xFFB347FF` | Mid flame, embers, bar fill |
| `FIRE_CORE` | `0xFFE08AFF` | Flame core, hot highlights |
| `WOOD` | `0x6B4226FF` | Branches, logs, backpack |
| `WOOD_DARK` | `0x3B2416FF` | Log shadow faces |
| `STONE` | `0x4A4F55FF` | Fire ring, rocks |
| `PLAYER` | `0xE7834FFF` | Player silhouette accent |
| `ENEMY_BODY` | `0x090A12FF` | Enemy silhouette |
| `ENEMY_EYES` | `0xFF5A2AFF` | Additive eye glow |
| `UI_CREAM` | `0xF2E6C8FF` | HUD/menu text |
| `UI_ACCENT` | `0xE7834FFF` | Selection, compass, warnings |
| `UI_PANEL` | `0x0B1018D9` | Translucent menu panels |
| `UI_TRACK` | `0x1B2430FF` | Fuel bar track, panel borders |

`sizeof(VisualPalette) == 68` bytes (17 × 4). The table is `static const` in
`.rodata`; `visual_palette()` returns a pointer to it.

### Palette helpers

```c
const VisualPalette *visual_palette(void);
u32 visual_color(VisualRole role);                 /* invalid -> NIGHT_VOID */
u32 visual_mix_rgba(u32 a, u32 b, u32 t_q8);       /* t=0 -> a, t=255 -> b */
u32 visual_scale_rgba(u32 rgba, u32 scale_q8);     /* scale=255 -> unchanged */
```

Mixing/scaling are integer-only so host and Wii produce identical bytes.

---

## 2. Presentation Math (`visual_motion.h`)

```c
typedef struct VisualCompass {
    f32 dir_x;       /* normalized X direction toward the fire */
    f32 dir_z;       /* normalized Z direction toward the fire */
    f32 intensity;   /* 0..1 fade */
    u8  visible;     /* 1 when beyond the near threshold */
    u8  pad[3];      /* zero-filled */
} VisualCompass;

u32 visual_hash32(u32 x);
u32 visual_hash2(u32 a, u32 b);
f32 visual_unit_f32(u32 h);                        /* [0,1), exact 24-bit */
f32 visual_flicker01(u32 tick, u32 salt);          /* [0,1], smooth keyframes */
s32 visual_sin_q15(u32 phase);                     /* -32767..32767 */
s32 visual_cos_q15(u32 phase);                     /* -32767..32767 */
void visual_orbit_xz(u32 tick, f32 radius, u32 phase_step,
                     f32 *out_x, f32 *out_z);
f32 visual_approach(f32 current, f32 target, u32 factor_q8);
VisualCompass visual_compass(f32 player_x, f32 player_z,
                             f32 fire_x, f32 fire_z,
                             f32 near_radius, f32 far_radius);
f32 visual_fade_in(u32 tick, u32 duration_ticks);
```

| Symbol | Contract |
|--------|----------|
| `visual_hash32` | Pure integer mix; same input → same output on every platform. |
| `visual_hash2` | Domain-separated pair hash; `visual_hash2(a,b) != visual_hash2(b,a)` in general. |
| `visual_unit_f32` | `(h >> 8) * 2^-24`; always `[0,1)`. |
| `visual_flicker01` | Keyframe interval 8 ticks; linear interpolation between hashed keyframes; range `[0,1]`; no wall clock. |
| `visual_sin_q15` | 256-entry table; `phase` is a full `u32` turn; `sin(0)=0`, `sin(π/2)=32767`. |
| `visual_cos_q15` | `visual_sin_q15(phase + 0x40000000u)`. |
| `visual_orbit_xz` | `phase = (u32)((u64)tick * phase_step)`; radius preserved; deterministic. |
| `visual_approach` | `current + (target-current) * factor_q8/256`; `factor_q8` clamped to `[0,256]`. |
| `visual_compass` | Hidden when `dist < near`; direction normalized; `intensity` ramps `near→far`; safe at zero distance. |
| `visual_fade_in` | `clamp(tick/duration, 0, 1)`; `duration == 0` → 1. |

`sizeof(VisualCompass) == 16` bytes.

---

## 3. Decoration (`decor_layout.h`)

```c
#define MAX_DECOR 96
#define DECOR_TARGET_COUNT 72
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
    DECOR_KIND_COUNT
} DecorKind;

typedef struct DecorInstance {
    f32 x, z;       /* ground-plane position */
    f32 yaw_deg;    /* 0..360, presentation rotation */
    f32 scale;      /* 0.5..1.4 */
    u8  kind;       /* DecorKind */
    u8  variant;    /* 0..3 texture/geometry variant */
    u8  active;     /* 1 = draw */
    u8  pad;        /* zero */
} DecorInstance;

u32 decor_layout_generate(DecorInstance *out, u32 cap,
                          u32 world_seed, f32 world_half_size,
                          const StaticProp *props, u32 prop_count);
```

| Property | Contract |
|----------|----------|
| Determinism | Same `(world_seed, world_half_size, props, prop_count, cap)` → byte-identical `out`. |
| Bounds | Every active instance is within `[-half+1, half-1]` on both axes. |
| Fire keep-out | Every active instance has `x²+z² ≥ 6.0²`. |
| Prop clearance | Every active instance is at least `2.5` from every active prop. |
| Spacing | Active instances are at least `1.6` apart. |
| Count | `≤ min(cap, DECOR_TARGET_COUNT)`; zero-fill first; `active=0` for unused. |
| Gameplay | Reads only `StaticProp`; never writes EGM; never calls `CoreRng`. |
| Menu use | `props=NULL, prop_count=0` yields the session-independent backdrop set. |

`sizeof(DecorInstance) == 20` bytes. `MAX_DECOR` storage in platform `.bss` is
`96 × 20 = 1920` bytes per set; M7 keeps one gameplay set and reuses it for the
menu (regenerated on screen entry), so total decor storage is 1920 bytes.

---

## 4. Pixel Font (`pixel_font.h`)

```c
#define PIXEL_FONT_GLYPH_W 5
#define PIXEL_FONT_GLYPH_H 7
#define PIXEL_FONT_FIRST 0x20
#define PIXEL_FONT_LAST 0x7E
#define PIXEL_FONT_GLYPH_COUNT 95
#define PIXEL_FONT_CELL_W 8
#define PIXEL_FONT_CELL_H 8
#define PIXEL_FONT_ATLAS_COLS 16
#define PIXEL_FONT_ATLAS_ROWS 6

const u8 *pixel_font_glyph(char c);       /* 7 bytes, low 5 bits per row */
u32 pixel_font_glyph_index(char c);       /* 0..94; unknown -> '?' */
u32 pixel_font_advance(u32 scale, u32 tracking);
u32 pixel_font_text_width(const char *text, u32 scale, u32 tracking);
u32 pixel_font_text_height(u32 scale);
```

| Property | Contract |
|----------|----------|
| Coverage | Every printable ASCII `0x20..0x7E` has a non-empty glyph. |
| Fallback | Unknown/control chars map to the `?` glyph; never NULL. |
| Atlas | `128×48` RGBA8, 16×6 cells of 8×8, 1 px padding; generated from the same table. |
| Metrics | `advance = (5 + tracking) * scale`; height `7 * scale`; `text_width` sums advances, no trailing tracking. |
| Source | Original glyphs; no reference-project font or OFL file. |

---

## 5. Platform Presentation State (`platform_render.c`, internal)

`PlatformVisualState` is a file-static struct in `src/platform/platform_render.c`.
It is never exposed, never persisted, and never written into EGM state.

```c
typedef struct PlatformVisualState {
    u32 anim_tick;                 /* advanced once per fixed tick */
    u32 last_screen;               /* GameScreen value last tick */
    u32 decor_seed;                /* world_seed used for current decor */
    u32 decor_screen;              /* screen the decor was generated for */
    u32 decor_count;
    DecorInstance decor[MAX_DECOR];

    bool cam_initialized;
    f32 cam_x, cam_y, cam_z;       /* smoothed camera position */
    f32 look_x, look_y, look_z;    /* smoothed look target */

    bool textures_ok;              /* platform_textures_init() result */
    bool ui_ok;                    /* atlas + quad path ready */
} PlatformVisualState;
```

| Field | Mutated by | Read by |
|-------|-----------|---------|
| `anim_tick` | `platform_render_tick` | render frame, flicker, orbit, embers |
| `last_screen` | `platform_render_tick` | transition detection |
| `decor_*` | `platform_render_tick` on screen/seed change | render frame |
| `cam_*`, `look_*` | `platform_render_tick` | render frame |
| `textures_ok`, `ui_ok` | `platform_render_init` | render frame / UI fallback |

`platform_render_frame` only reads this struct. It may write local stack
snapshots (`HudSnapshot`) but never the EGM state or the presentation state.

---

## 6. Screen Composition

| Screen | 3D scene | Camera | Overlay |
|--------|----------|--------|---------|
| `MODE_SELECT` | Dedicated campfire diorama: ground, campfire, deterministic decor. **No** session props/player/enemies/sparks/HUD. | Slow orbit around fire (radius 11, height 5.5, 20 s/rev). | Title, subtitle, three mode cards, selection highlight, per-mode best. |
| `PLAYING` | Full session scene: ground, campfire, decor, props, player, enemies, sparks. | Soft 3/4 chase, fixed world offset, ~12%/tick smoothing. | Pixel HUD: fuel bar top-center, timer/best top-right, carried bottom-left, compass when far. |
| `PAUSED` | Frozen session scene at the pause pose. | Frozen. | Dim + `PAUSED` panel + four pause items with highlight. |
| `GAME_OVER` | Frozen session scene at the game-over pose. | Frozen. | Dim + `GAME OVER`, final time, mode, best, `NEW RECORD!` when set, two items with highlight. |

All strings come from M6 core formatters/metadata:
`hud_snapshot_build_gc()`, `hud_format_best()`, `game_mode_info()`,
`game_flow_pause_item_label()`, `game_flow_gameover_item_label()`.

---

## 7. Texture Catalog

All textures are RGBA8, GX-tiled, `static const` in
`platform_textures_data.h`. Nearest filtering.

| Texture | Size | Use |
|---------|------|-----|
| `PLATFORM_TEX_WHITE` | 1×1 | Solid-colour quads via vertex colour |
| `PLATFORM_TEX_GROUND` | 16×16 | Ground tile A |
| `PLATFORM_TEX_GROUND_ALT` | 16×16 | Ground tile B (deterministic variation) |
| `PLATFORM_TEX_WOOD` | 16×16 | Branches, logs, backpack |
| `PLATFORM_TEX_WOOD_DARK` | 16×16 | Log ends, dark wood faces |
| `PLATFORM_TEX_STONE` | 16×16 | Fire ring, rocks |
| `PLATFORM_TEX_CLOTH` | 16×16 | Player body, cloth accents |
| `PLATFORM_TEX_ENEMY` | 16×16 | Enemy silhouette grain |
| `PLATFORM_TEX_GLOW` | 32×32 | Fire halo, embers, eyes, lanterns |
| `PLATFORM_TEX_VIGNETTE` | 64×64 | Full-screen edge darkening |
| `PLATFORM_TEX_FONT` | 128×48 | 5×7 glyph atlas |

Total static texture bytes: `4 + 7×1024 + 4096 + 16384 + 24576 = 52,228` bytes
(~51 KiB).

---

## 8. Layout Constants (640×480 reference)

| Constant | Value | Notes |
|----------|-------|-------|
| `PLATFORM_SCREEN_W` | 640 | 4:3 reference |
| `PLATFORM_SCREEN_H` | 480 | 4:3 reference |
| HUD fuel bar | x=200, y=18, w=240, h=14 | Top-center |
| HUD fuel text | x=200, y=4, scale 1 | Centered above bar |
| HUD timer | x=624−width, y=16, scale 1 | Top-right |
| HUD best | x=624−width, y=30, scale 1 | Top-right |
| HUD carried | x=16, y=448, scale 1 | Bottom-left |
| Compass | cx=320, cy=432, size=10 | Bottom-center, above carried |
| Menu panel | x=120, y=72, w=400, h=336 | Centered |
| Menu title | x=320, y=92, scale 4, centered | `NIGHT FIRE` |
| Mode card | x=150, y=148 + i×82, w=340, h=72 | i = 0..2 |
| Pause panel | x=170, y=120, w=300, h=240 | Centered |
| Game-over panel | x=150, y=100, w=340, h=280 | Centered |
| Vignette | full screen | 64×64 stretched |

Text is centered by computing `pixel_font_text_width()` and subtracting half.

---

## 9. EGM Classification

| Entity | Classification | Persisted? | Notes |
|--------|----------------|------------|-------|
| `VisualPalette` | Pure constant | No | `.rodata`, no state |
| `DecorInstance[]` | Platform presentation | No | Regenerated on screen/seed change |
| `PlatformVisualState` | Platform presentation | No | Camera, tick, decor, flags |
| `VisualCompass` | Stack value | No | Derived per frame/tick |
| `PIXEL_FONT` table | Pure constant | No | `.rodata` |
| `platform_textures_data.h` | Pure constant | No | `.rodata` |
| `ElephantState` | Elephant | Existing | **Unchanged by M7** |
| `GoldfishContext` | Goldfish | Never | **Unchanged by M7** |

M7 introduces no new EGM fields and no new persisted data.

---

## 10. Determinism and Boundary Rules

1. Presentation time is `anim_tick`, advanced only in `platform_render_tick`
   while the screen is `MODE_SELECT` or `PLAYING`; paused/game-over freeze.
2. No wall-clock calls in core or platform presentation code.
3. Decoration and flicker use `visual_hash*`, never `CoreRng`.
4. `visual_sin_q15`/`visual_cos_q15` are integer table lookups, bit-identical
   across host and Wii.
5. `platform_render_tick`/`platform_render_frame` take `const` EGM pointers and
   perform no EGM writes.
6. No `malloc/calloc/realloc/free(` in `src/core/` or `src/platform/`; textures
   and fonts are static data.
7. No hardware headers in `src/core/`; the four visual modules build with
   native clang and standard C11 only.

---

## 11. Struct/Constant Pins for Tests

| Pin | Expected |
|-----|----------|
| `VISUAL_ROLE_COUNT` | `17` |
| `sizeof(VisualPalette)` | `68` |
| `sizeof(VisualCompass)` | `16` |
| `MAX_DECOR` | `96` |
| `DECOR_TARGET_COUNT` | `72` |
| `sizeof(DecorInstance)` | `20` |
| `PIXEL_FONT_GLYPH_COUNT` | `95` |
| `PIXEL_FONT_GLYPH_W/H` | `5/7` |
| `PIXEL_FONT_ATLAS_COLS/ROWS` | `16/6` |
| Palette `NIGHT_VOID` | `0x06090FFF` |
| Palette `UI_CREAM` | `0xF2E6C8FF` |
| `sizeof(ElephantState)` | `1268` (M6, unchanged) |
| `sizeof(GoldfishContext)` | `5992` (M6, unchanged) |
| `sizeof(BalanceConfig)` | `212` (M6, unchanged) |

The last three pins are regression guards: M7 must not change the M6 layout.
