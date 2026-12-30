/* platform_mesh.h — M8 fixed faceted primitive emitters (contract §1).
 *
 * Platform-only immediate-mode GX geometry helpers. Every emitter emits
 * POS/NRM/CLR0/TEX0 in the M7 vertex order with flat face normals and fixed
 * vertex counts. No heap, no retained mesh buffers, no external model files.
 */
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
    f32 player_x, player_z;    /* read-only player anchor for actor facing */
} PlatformDrawCtx;

/* Initialize ctx camera basis + tick + cache reset. */
void platform_mesh_ctx_init(PlatformDrawCtx *ctx, u32 anim_tick,
                            f32 cx, f32 cy, f32 cz,
                            f32 rx, f32 ry, f32 rz,
                            f32 ux, f32 uy, f32 uz);

/* Bind a texture through the one-entry cache (uses platform_textures_bind). */
void platform_mesh_bind(PlatformDrawCtx *ctx, PlatformTexture tex);

/* Shade multiplier applied to vertex color by face orientation (deterministic
 * integer/f32 local calculation; no state). Alpha is preserved. */
u32 platform_mesh_shade(u32 color, f32 normal_x, f32 normal_y, f32 normal_z);

/* Faceted box centred at (x,y,z) with dimensions (sx,sy,sz). */
void platform_mesh_box(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                       f32 yaw_deg, f32 sx, f32 sy, f32 sz, u32 color);

/* Tapered prism/frustum along local +Y, centred at (x,y,z).
 * bottom width/depth = (sx, sz), top scales by top_scale. sides: 4..8. */
void platform_mesh_frustum(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                           f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                           f32 top_scale, u8 sides, u32 color);

/* Pyramid/cone (top_scale == 0 frustum specialization). */
void platform_mesh_cone(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                        f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                        u8 sides, u32 color);

/* Horizontal prism: length along local X; cross-section radius in Y/Z. */
void platform_mesh_prism(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                         f32 yaw_deg, f32 length, f32 thickness,
                         u8 sides, u32 color);

/* Wedge: triangular prism (ramp descending toward local +Z). */
void platform_mesh_wedge(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                         f32 yaw_deg, f32 sx, f32 sy, f32 sz, u32 color);

/* Irregular faceted rock polyhedron from a fixed template with deterministic
 * hash-driven vertex jitter; flat normals; salt selects variation. */
void platform_mesh_rock(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                        f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                        u32 salt, u32 color);

/* Camera-facing additive/alpha quad using ctx camera basis. */
void platform_mesh_billboard(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                             f32 half, u32 color, u32 alpha_q8);

#endif /* NF_PLATFORM_MESH_H */
