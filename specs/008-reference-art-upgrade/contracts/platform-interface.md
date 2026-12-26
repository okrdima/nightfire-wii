# Platform Interface Contract: M8 — Reference Art Upgrade

**Feature**: `specs/008-reference-art-upgrade`
**Scope**: `src/platform/platform_mesh.*` (new),
`src/platform/platform_models.*` (new), `platform_render.*`,
`platform_textures.*`, `platform_textures_data.h`, `main.c`/`platform_capture.*`
(minimal capture hooks), and Makefile targets.

This contract layers on top of the M7 platform contract
(`specs/007-visual-identity-pass/contracts/platform-interface.md`) and M6
platform contract. All M7 contracts remain in force except the explicit
geometry clarification noted in `contracts/visual-assets.md` §4. All platform
code reads EGM through `const` pointers, never writes EGM state, never calls
heap allocation, and never reads a wall clock for presentation.

---

## 1. `platform_mesh.h` — Fixed Faceted Primitive Emitters (new)

```c
#ifndef NF_PLATFORM_MESH_H
#define NF_PLATFORM_MESH_H

#include <stdbool.h>

#include "core_types.h"
#include "platform_textures.h"

/* Per-frame read-only draw context assembled by platform_render_frame(). */
typedef struct PlatformDrawCtx {
    u32 anim_tick;
    f32 cam_right_x, cam_right_y, cam_right_z;
    f32 cam_up_x, cam_up_y, cam_up_z;
    f32 cam_fwd_x, cam_fwd_y, cam_fwd_z;
    PlatformTexture bound_tex; /* one-entry bind cache, reset each pass */
    bool textured;             /* false only in fallback (mesh path unused) */
    f32 walk_phase;            /* presentation-only step phase (radians) */
} PlatformDrawCtx;

/* Initialize ctx camera basis + tick + cache reset. */
void platform_mesh_ctx_init(PlatformDrawCtx *ctx, u32 anim_tick,
                            f32 cx, f32 cy, f32 cz,
                            f32 rx, f32 ry, f32 rz,
                            f32 ux, f32 uy, f32 uz);

/* Bind a texture through the one-entry cache (uses platform_textures_bind). */
void platform_mesh_bind(PlatformDrawCtx *ctx, PlatformTexture tex);

/* Shade multiplier applied to vertex color by face orientation (deterministic
 * integer/f32 local calculation; no state). */
u32 platform_mesh_shade(u32 color, f32 normal_x, f32 normal_y, f32 normal_z);

/* Faceted box with optional top/bottom inset (taper). sides: 4 (box). */
void platform_mesh_box(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                       f32 yaw_deg, f32 sx, f32 sy, f32 sz, u32 color);

/* Tapered prism/frustum along local +Y, centered at object-view origin.
 * sides: 4..8; bottom width/depth = (sx, sz), top scales by top_scale. */
void platform_mesh_frustum(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                           f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                           f32 top_scale, u8 sides, u32 color);

/* Pyramid/cone (top_scale == 0 frustum specialization). */
void platform_mesh_cone(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                        f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                        u8 sides, u32 color);

/* Horizontal/axis prism (logs, bedroll, lantern posts): length along local X
 * or Z via yaw_deg; octagonal cross-section radius = sx/sz. */
void platform_mesh_prism(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                         f32 yaw_deg, f32 length, f32 thickness,
                         u8 sides, u32 color);

/* Wedge: triangular prism for cap brims, noses, brow/jaw plates, spines. */
void platform_mesh_wedge(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                         f32 yaw_deg, f32 sx, f32 sy, f32 sz, u32 color);

/* Irregular faceted rock polyhedron from a fixed template with deterministic
 * hash-driven vertex jitter; flat normals; salt selects variation. */
void platform_mesh_rock(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                        f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                        u32 salt, u32 color);

/* Camera-facing additive/alpha quad using ctx camera basis (same geometry as
 * M7 draw_billboard; vertex color alpha scaled by alpha_q8). */
void platform_mesh_billboard(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                             f32 half, u32 color, u32 alpha_q8);

#endif
```

### Rules

- Emitters emit `POS/NRM/CLR0/TEX0` in the exact M7 order
  (`GX_Position3f32`, `GX_Normal3f32`, `GX_Color1u32`, `GX_TexCoord2f32`) with
  flat normals per face, `GX_QUADS`/`GX_TRIANGLES` as appropriate, fixed vertex
  counts per call, no heap, no persistent mesh buffers.
- All faces are visible with culling NONE; winding follows M7 convention.
- Texture must be bound by the caller via `platform_mesh_bind`; UVs span a face
  tile `0..1` (or planar cap mapping) so 16×16 grain never smears worse than
  M7 boxes.
- `platform_mesh_shade` applies a deterministic top/side/underside multiplier
  to RGB (alpha preserved); it is combined with GX lighting, not a substitute.
- `platform_mesh_rock` uses `visual_hash2`/`visual_hash32` from core (already
  tested) with its `salt` so identical inputs are byte-identical across runs.
- No `ogc`/hardware code in core; `platform_mesh` is platform-only.

---

## 2. `platform_models.h` — Scene Models (new)

```c
#ifndef NF_PLATFORM_MODELS_H
#define NF_PLATFORM_MODELS_H

#include "core_types.h"
#include "elephant_state.h"
#include "goldfish_ctx.h"
#include "platform_mesh.h"

/* Shared world anchor for GX_LIGHT1, lantern mesh, and additive lamp glow.
 * Same math/side/fwd/y conventions as M7 player_lamp_world(); callers must use
 * this single function so light and visuals cannot drift. */
void platform_models_player_lamp_world(f32 player_x, f32 player_z, f32 yaw,
                                       f32 *out_x, f32 *out_y, f32 *out_z);

/* Opaque 3D geometry passes (lighting/fog active, texture bound internally). */
void platform_models_campfire_opaque(PlatformDrawCtx *ctx);
void platform_models_decor_opaque(PlatformDrawCtx *ctx,
                                  const DecorInstance *decor, u32 count);
void platform_models_props(PlatformDrawCtx *ctx, const ElephantState *es);
void platform_models_hero_opaque(PlatformDrawCtx *ctx, const ElephantState *es,
                                 const GoldfishContext *gc);
void platform_models_enemies_opaque(PlatformDrawCtx *ctx,
                                    const ElephantState *es);

/* Alpha-blended smoke pass (depth test on, depth write off). */
void platform_models_campfire_smoke(PlatformDrawCtx *ctx, f32 intensity);

/* Additive emissive pass (lighting disabled, TEX_GLOW/TEX_FLAME bound by
 * models module as needed). */
void platform_models_campfire_additive(PlatformDrawCtx *ctx, f32 intensity);
void platform_models_decor_glows(PlatformDrawCtx *ctx,
                                 const DecorInstance *decor, u32 count);
void platform_models_hero_glow(PlatformDrawCtx *ctx, const GoldfishContext *gc);
void platform_models_enemy_eyes(PlatformDrawCtx *ctx, const ElephantState *es,
                                const GoldfishContext *gc);
void platform_models_sparks(PlatformDrawCtx *ctx, const GoldfishContext *gc);

#endif
```

### Rules

- All model functions read EGM inputs as `const`; they never assign to
  `ElephantState`, `GoldfishContext`, or `PlatformVisualState`.
- Draw order is fixed (see §5) and respects `alive`/`active` flags exactly:
  - enemies skipped when `!e->alive` (opaque and eyes).
  - props skipped when `!p->active`.
  - hero/eyes/glow/sparks are not drawn in menu mode (renderer skips calls).
- Hero:
  - reads `gc->player.*`, `gc->carried_count`, `gc->carried_kinds`, and
    `es->balance.carry_limit`;
  - visible bundle sticks via `visual_bundle_sticks()`;
  - lantern frame/glow/lamp world anchor all use
    `platform_models_player_lamp_world()`;
  - walk/idle animation derives only from `ctx->anim_tick` and the
    presentation only `ctx->walk_phase` supplied by the renderer; no EGM
    mutation.
- Enemies:
  - deterministic per-slot variation from slot index hash;
  - body yaw and eye anchors face player `(dx,dz)` via the same vector; safe
    default when `dx²+dz²` tiny;
  - ember eyes drawn for every alive enemy regardless of light radius;
  - destroyed slots produce zero geometry/glow.
- Campfire:
  - visual levels clamp `intensity` to `[0,1]`; never write back;
  - flames/embers/smoke/glow derive from `anim_tick` and `intensity`;
  - additive emissive pass is unlit (vertex colours pass through).
- Decor:
  - all seven `DecorKind` values map to faceted geometry; unknown kinds are
    skipped safely;
  - `DECOR_LANTERN` glow anchor matches its cage world height;
  - pines/logs/rocks never affect gameplay (presentation only).
- Fallback (`textures_ok == false`): none of these textured functions are
  called; the existing flat `draw_flat_scene` runs instead.

---

## 3. `platform_render.h` / `platform_render.c` — Orchestration Changes

Public API is unchanged (`platform_render_set_hud_text_ok`,
`platform_render_init`, `platform_render_tick`, `platform_render_frame`,
`platform_render_shutdown`). Internal changes:

- `PlatformVisualState` keeps M7 fields and adds transient walk phase/tracking
  (`walk_phase`, `last_player_x`, `last_player_z`, `walk_valid`). Decor array
  size follows `MAX_DECOR` (160).
- `platform_render_init` resets walk fields and initializes textures (now
  validating 20 entries) + UI as before.
- `platform_render_tick`:
  - advances `anim_tick` only on `MODE_SELECT`/`PLAYING` (unchanged);
  - updates camera (unchanged);
  - regenerates decor on seed/screen change via extended
    `decor_layout_generate` (unchanged mechanism);
  - accumulates presentation-only walk phase from read-only player position
    delta on `PLAYING`; resets on screen/session change; paused/game-over
    freeze.
- `platform_render_frame`:
  1. Computes menu/playing light radius/intensity as M7 (menu uses balance
     max; other screens use `gc->campfire_light`).
  2. Refreshes camera basis, sets up `PlatformDrawCtx`.
  3. **3D opaque pass**: ground (existing) + campfire opaque + decor opaque +
     props + hero + enemies (skip session entities on menu).
  4. **Smoke alpha pass**: depth test on/depth write off;
     `GX_BM_BLEND` with `SRCALPHA`/`INVSRCALPHA`; draw campfire smoke only
     (skip on menu? menu diorama may include smoke since campfire is backdrop —
     include smoke on menu too, animated by menu `anim_tick`).
  5. **Additive pass** (existing `begin_additive_pass`): campfire flames/
     embers/glow + decor lantern glows + (non-menu) hero lamp glow + enemy
     eyes + sparks.
  6. Fog disabled; 2D UI overlay pass (unchanged layout/skin).
- **Lighting**: keep `GX_LIGHT0` campfire + `GX_LIGHT1` player lantern exactly
  as M7 (ambient cool, flicker salt/range, lantern radius 6.5, fraction 0.55,
  clamp strictly below campfire flickered brightness, black/off on menu,
  refreshed every frame). Stage 2 may retune light/diffuse/fog color and
  ambient/fire constants for the reference mood within these rules, but must
  not change the number of hardware lights or the lantern subordination rule.
- **Fog**: keep linear fog; Stage 2 may tune start/end distance for deeper
  night falloff; disabled before 2D UI.
- **Fallback**: if `textures_ok == false`, keep existing `draw_flat_scene` +
  primitive HUD path; no new textured calls and no crash/garbage output.
- **Showcase capture hook** (compile-time only):
  ```c
  #ifdef NF_CAPTURE_SHOWCASE
  /* Presentation-only camera override for deterministic turnaround captures.
   * Compiled out of shipping (`make all`) and standard capture (`make capture`)
   * builds. Overrides camera position/look only; never touches EGM. */
  #endif
  ```
  Exact tick windows/poses are constants in `platform_render.c` and documented
  in the evidence file. `NF_CAPTURE` behavior itself stays one tick per frame
  and deterministic.

---

## 4. `platform_textures.h` / `.c` — Texture Enum Extension

`PlatformTexture` appends new entries before `PLATFORM_TEX_COUNT`:

```c
PLATFORM_TEX_PARKA,
PLATFORM_TEX_TROUSER,
PLATFORM_TEX_PACK,
PLATFORM_TEX_BARK,
PLATFORM_TEX_PINE,
PLATFORM_TEX_GOLEM,
PLATFORM_TEX_ASH,
PLATFORM_TEX_FLAME,
PLATFORM_TEX_SMOKE,
PLATFORM_TEX_COUNT /* 20 */
```

- `platform_textures_init()` validates all 20 tiled array sizes (including the
  new 16×16 and 32×32 tiles), fills static `GRRLIB_texImg` descriptors with
  `GX_TF_RGBA8`, and returns false on any mismatch.
- `platform_textures_bind`, `platform_textures_font_atlas`, shutdown semantics
  unchanged. No loaders/heap.
- `platform_textures_data.h` is regenerated by `make textures`; generated
  header stays checked in.

---

## 5. Pass / Blend State Contract

| Order | Pass | Blend / depth | Lighting | Contents |
|-------|------|---------------|----------|----------|
| 1 | Opaque | `GX_BM_NONE`, depth test LEQUAL, depth write on | On (fog on) | Ground, campfire opaque, decor, props, hero, enemies |
| 2 | Smoke alpha | `GX_BM_BLEND` (`SRCALPHA`, `INVSRCALPHA`), depth test LEQUAL, depth write off | Off or tint-only (implementation choice within contract; deterministic unlit tint recommended) | Campfire smoke billboards |
| 3 | Additive | `GX_BM_BLEND` (`SRCALPHA`, `ONE`), depth test LEQUAL, depth write off | Off (unlit vertex colours) | Flames/embers/glow, decor glows, lantern glow, enemy eyes, sparks |
| 4 | 2D UI | Existing M7 UI pipeline | n/a | Vignette, HUD/menu/pause/game-over, debug overlay |

- Smoke pass runs after opaque so it is occluded by geometry; additive pass
  runs last within the 3D scene so emissive elements read over smoke.
- 2D UI always renders after 3D; smoke/glow never obscure HUD text or panels.

---

## 6. Capture Builds and Makefile Targets

- `make all` — shipping `build/nightfire_wii.dol`; no showcase/capture code.
- `make capture` — existing diagnostic `build-capture/nightfire_wii_capture.dol`
  (`-DNF_CAPTURE`); timeline unchanged, deterministic one tick/frame.
- `make capture-showcase` — new diagnostic
  `build-showcase/nightfire_wii_showcase.dol` with `-DNF_CAPTURE` and
  `-DNF_CAPTURE_SHOWCASE`; same scripted input/timing, camera override only for
  turnaround/close-up captures. Never part of shipping build.
- `make textures` — unchanged host clang baker target, regenerates
  `platform_textures_data.h` with new tiles.
- `make test` / `make check-boundary` — unchanged gates; boundary guard 2
  scans all `src/platform/` including new modules for heap calls.

---

## 7. Determinism, EGM, and Boundary Rules

1. No wall-clock/`rand`/`time` calls in presentation; animation is `anim_tick`
   + presentation walk phase derived from read-only movement.
2. No `CoreRng` calls; all variation uses `visual_hash*`/salt.
3. No heap calls in `src/core/` or `src/platform/` (guard 2).
4. No hardware headers in `src/core/`.
5. EGM read-only in platform; no EGM layout changes (pins §data-model).
6. Paused/game-over scenes freeze animation/camera/smoke/embers; menu animates
   backdrop only; two cold-boot runs with identical input produce identical
   frames.
7. Lantern brightness subordination to campfire held every frame; lantern off
   on menu.
8. Enemy readability: alive enemies always drawn with eyes; destroyed slots no
   remnants.
9. Fallback path playable with no crash/garbage when textures unavailable.
