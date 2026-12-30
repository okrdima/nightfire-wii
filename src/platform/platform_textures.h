/* platform_textures.h - M7 static texture set (Emberlight Low-Poly).
 *
 * Contract: specs/007-visual-identity-pass/contracts/platform-interface.md §2.
 * Static GRRLIB_texImg descriptors wrapping the baked GX-tiled RGBA8 arrays
 * in platform_textures_data.h. No heap, no GRRLIB loaders, no runtime
 * texture creation. */
#ifndef NF_PLATFORM_TEXTURES_H
#define NF_PLATFORM_TEXTURES_H

#include <stdbool.h>
#include <grrlib.h>

typedef enum PlatformTexture {
    PLATFORM_TEX_WHITE = 0,
    PLATFORM_TEX_GROUND,
    PLATFORM_TEX_GROUND_ALT,
    PLATFORM_TEX_WOOD,
    PLATFORM_TEX_WOOD_DARK,
    PLATFORM_TEX_STONE,
    PLATFORM_TEX_CLOTH,
    PLATFORM_TEX_ENEMY,
    PLATFORM_TEX_GLOW,
    PLATFORM_TEX_VIGNETTE,
    PLATFORM_TEX_FONT,
    /* M8 additions (Stage 1 hero + golem tiles). */
    PLATFORM_TEX_PARKA,
    PLATFORM_TEX_TROUSER,
    PLATFORM_TEX_PACK,
    PLATFORM_TEX_GOLEM,
    /* M8 additions (Stage 2 environment + campfire tiles). */
    PLATFORM_TEX_BARK,
    PLATFORM_TEX_PINE,
    PLATFORM_TEX_ASH,
    PLATFORM_TEX_FLAME,
    PLATFORM_TEX_SMOKE,
    PLATFORM_TEX_COUNT
} PlatformTexture;

bool platform_textures_init(void);
bool platform_textures_ready(void);
void platform_textures_shutdown(void);

/* Bind a static texture for the custom 3D/2D paths. rep = repeat wrapping. */
void platform_textures_bind(PlatformTexture tex, bool rep);

/* Font atlas descriptor for platform_ui (NULL when not ready). */
const GRRLIB_texImg *platform_textures_font_atlas(void);

#endif /* NF_PLATFORM_TEXTURES_H */