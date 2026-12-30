/* platform_models.h — M8 scene model compositions (contract §2).
 *
 * Platform-only faceted model builders on top of platform_mesh primitives.
 * Every function reads EGM state through const pointers, never mutates
 * ElephantState/GoldfishContext/PlatformVisualState, and never allocates heap.
 */
#ifndef NF_PLATFORM_MODELS_H
#define NF_PLATFORM_MODELS_H

#include "core_types.h"
#include "decor_layout.h"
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
void platform_models_props(PlatformDrawCtx *ctx, const ElephantState *es,
                           const GoldfishContext *gc);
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
/* M9 additive: one warm glint per active prop + at most one target ring. */
void platform_models_prop_additive(PlatformDrawCtx *ctx,
                                   const ElephantState *es,
                                   const GoldfishContext *gc);
void platform_models_sparks(PlatformDrawCtx *ctx, const GoldfishContext *gc);

#endif /* NF_PLATFORM_MODELS_H */
