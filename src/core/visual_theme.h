/* visual_theme.h — Emberlight Low-Poly fixed palette and integer colour
 * helpers (M7, contracts/core-api.md §1, research D2).
 *
 * Hardware-free core: standard C11 only, no heap, no mutable globals, no wall
 * clock. Colours are 0xRRGGBBAA matching the platform renderer representation.
 */
#ifndef NF_CORE_VISUAL_THEME_H
#define NF_CORE_VISUAL_THEME_H

#include "core_types.h"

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
    /* M8 additions: hero, rock-golem, forest, ash, smoke. */
    VISUAL_ROLE_HERO_PARKA,
    VISUAL_ROLE_HERO_COLLAR,
    VISUAL_ROLE_HERO_TROUSER,
    VISUAL_ROLE_HERO_BOOT,
    VISUAL_ROLE_HERO_PACK,
    VISUAL_ROLE_HERO_BEDROLL,
    VISUAL_ROLE_HERO_SKIN,
    VISUAL_ROLE_HERO_CAP,
    VISUAL_ROLE_ENEMY_STONE,
    VISUAL_ROLE_ENEMY_STONE_DARK,
    VISUAL_ROLE_PINE_LIGHT,
    VISUAL_ROLE_PINE_DARK,
    VISUAL_ROLE_BARK,
    VISUAL_ROLE_ASH,
    VISUAL_ROLE_SMOKE,
    /* M9 additions: layered forest, understory, pickup cue, panel edge. */
    VISUAL_ROLE_FOREST_RIDGE,
    VISUAL_ROLE_UNDERSTORY,
    VISUAL_ROLE_PICKUP_CUE,
    VISUAL_ROLE_UI_PANEL_EDGE,
    VISUAL_ROLE_COUNT
} VisualRole;

typedef struct VisualPalette {
    u32 rgba[VISUAL_ROLE_COUNT];
} VisualPalette;

/* Returns the immutable .rodata palette; never NULL. */
const VisualPalette *visual_palette(void);

/* palette.rgba[role], or NIGHT_VOID for an out-of-range role. */
u32 visual_color(VisualRole role);

/* Integer-only 0xRRGGBBAA interpolation: t_q8 == 0 -> a, >= 255 -> b. */
u32 visual_mix_rgba(u32 a, u32 b, u32 t_q8);

/* Integer-only per-channel scale by scale_q8 / 255 (clamped at 255). */
u32 visual_scale_rgba(u32 rgba, u32 scale_q8);

#endif /* NF_CORE_VISUAL_THEME_H */
