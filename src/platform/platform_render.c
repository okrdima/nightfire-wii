/* platform_render.c — GRRLIB 3D scene + 2D HUD overlay from read-only core
 * state (contracts/platform-interface.md, research D7).
 *
 * Prohibited here: fuel/time arithmetic and MM:SS construction. Every HUD
 * string comes from the pure core formatter (HudSnapshot, stack local); the
 * only platform arithmetic is presentation scaling of core-derived values.
 */
#include "platform_render.h"

#include <grrlib.h>

#include "hud_format.h"

#define GROUND_COLOR  0x1D2A1EFFu /* low-poly night grass, RGBA */
#define PLAYER_COLOR  0xFF8A3CFFu /* warm player cube, RGBA     */
#define BRANCH_COLOR  0x8A5A32FFu /* wood prop kind 0, RGBA     */
#define LOG_COLOR     0x5C3A21FFu /* wood prop kind 1, RGBA     */
#define SPARK_COLOR   0xFFC040FFu /* stoke spark particle, RGBA */
#define AMBIENT_LIGHT 0x30343CFFu /* cool night ambient, RGBA   */
#define DIFFUSE_LIGHT 0xFFF4E0FFu /* campfire warm diffuse, RGBA */

/* Fallback fuel bar palette (used only when the system font is unavailable). */
#define HUD_BAR_BG    0x1A1A1AFFu
#define HUD_BAR_FILL  0xF2E6C8FFu

/* Set by main.c from GRRLIB_InitSystemFont()'s return code (0 = text OK). */
static bool g_hud_text_ok = true;

void platform_render_set_hud_text_ok(bool ok) {
    g_hud_text_ok = ok;
}

/* Solid axis-aligned rectangle in the current 2D projection. Uses the vertex
 * format GRRLIB_2dMode() leaves configured (position + colour, no texture
 * coords or normals) so the GX FIFO stays in sync. */
static void draw_rect_2d(f32 x, f32 y, f32 w, f32 h, u32 color) {
    if (w <= 0.0f || h <= 0.0f)
        return;
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4u);
    GX_Position3f32(x, y, 0.0f);
    GX_Color1u32(color);
    GX_Position3f32(x + w, y, 0.0f);
    GX_Color1u32(color);
    GX_Position3f32(x + w, y + h, 0.0f);
    GX_Color1u32(color);
    GX_Position3f32(x, y + h, 0.0f);
    GX_Color1u32(color);
    GX_End();
}

/* Fallback HUD (font unavailable): fuel-proportion bar at the HUD origin.
 * Width scales the core-derived light radius by its BalanceConfig maximum —
 * no fuel arithmetic lives in the platform layer (FR-013). */
static void draw_hud_fallback_bar(const ElephantState *es,
                                  const GoldfishContext *gc) {
    const f32 max_radius = es->balance.campfire_light_radius_max;
    f32 t = 0.0f;

    if (max_radius > 0.0f) {
        t = gc->campfire_light.radius / max_radius;
        if (t < 0.0f)
            t = 0.0f;
        else if (t > 1.0f)
            t = 1.0f;
    }

    draw_rect_2d((f32)PLATFORM_HUD_X, (f32)PLATFORM_HUD_Y,
                 (f32)PLATFORM_HUD_BAR_W, (f32)PLATFORM_HUD_BAR_H, HUD_BAR_BG);
    draw_rect_2d((f32)PLATFORM_HUD_X, (f32)PLATFORM_HUD_Y,
                 (f32)PLATFORM_HUD_BAR_W * t, (f32)PLATFORM_HUD_BAR_H,
                 HUD_BAR_FILL);
}

void platform_render_frame(const ElephantState *es, const GoldfishContext *gc) {
    /* ---- 1. 3D scene ---------------------------------------------------- */
    if (gc->visible_count != 0u) {
        const f32 px = gc->player.pos_x;
        const f32 pz = gc->player.pos_z;
        const f32 yaw = gc->player.yaw;
        const f32 ground_size = PLATFORM_GROUND_HALF_EXTENT * 2.0f;

        /* Chase camera fixed behind/above the player, looking at the player. */
        GRRLIB_Camera3dSettings(px, PLATFORM_CAMERA_HEIGHT, pz + PLATFORM_CAMERA_BACK,
                                0.0f, 1.0f, 0.0f,
                                px, PLATFORM_CAMERA_LOOK_Y, pz);

        /* GRRLIB_3dMode() rebuilds _GRR_view from the camera set above and
         * enables the normal attribute that GRRLIB's primitives always emit
         * (GX_Normal3f32). normalmode=true is mandatory: leaving it off
         * desyncs the GX vertex stream -> FIFO corruption (M1 fix, kept). */
        GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, true);

        /* Campfire-origin lighting (FR-011, research D3): radius and
         * intensity are core-computed per tick — no literals in draw code. */
        GRRLIB_SetLightAmbient(AMBIENT_LIGHT);
        GRRLIB_SetLightDiff(0u, (guVector){0.0f, 1.0f, 0.0f},
                            gc->campfire_light.radius,
                            gc->campfire_light.intensity,
                            DIFFUSE_LIGHT);

        /* Ground plane at y=0 (60x60 clearing): DrawTessPanel emits an XY
         * panel, so rotate it -90 deg about X to lay it flat (+Y normal). */
        GRRLIB_ObjectView(0.0f, 0.0f, 0.0f, -90.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
        GRRLIB_DrawTessPanel(ground_size, 1.0f, ground_size, 1.0f, true, GROUND_COLOR);

        /* M3 wood props: read-only static_props, active slots only. */
        for (u32 i = 0u; i < (u32)MAX_PROPS; i++) {
            const StaticProp *p = &es->static_props[i];
            if (!p->active)
                continue;
            const bool is_log = (p->kind == 1u);
            const f32 size = is_log ? PLATFORM_PROP_LOG_SIZE
                                    : PLATFORM_PROP_BRANCH_SIZE;
            GRRLIB_ObjectView(p->x, size * 0.5f, p->z, 0.0f, 0.0f, 0.0f,
                              1.0f, 1.0f, 1.0f);
            GRRLIB_DrawCube(size, true, is_log ? LOG_COLOR : BRANCH_COLOR);
        }

        /* M4 enemy shadow silhouettes (FR-026): read-only core state, every
         * alive enemy is drawn regardless of light radius (never culled).
         * No gameplay math or state writes in the renderer. */
        for (u32 i = 0u; i < (u32)MAX_ENEMIES && i < es->enemy_count; i++) {
            const Enemy *e = &es->enemies[i];
            if (!e->alive)
                continue;
            GRRLIB_ObjectView(e->x, PLATFORM_ENEMY_BODY_Y, e->z, 0.0f, 0.0f,
                              0.0f, 1.0f, 1.0f, 1.0f);
            GRRLIB_DrawCube(PLATFORM_ENEMY_BODY_SIZE, true,
                            PLATFORM_ENEMY_COLOR);
            GRRLIB_ObjectView(e->x, PLATFORM_ENEMY_HEAD_Y, e->z, 0.0f, 0.0f,
                              0.0f, 1.0f, 1.0f, 1.0f);
            GRRLIB_DrawCube(PLATFORM_ENEMY_HEAD_SIZE, true,
                            PLATFORM_ENEMY_COLOR);
        }

        /* Player cube: M1 visible set is the player (entity id 0) only. */
        GRRLIB_ObjectView(px, PLATFORM_PLAYER_Y, pz, 0.0f, yaw, 0.0f, 1.0f, 1.0f, 1.0f);
        GRRLIB_DrawCube(PLATFORM_PLAYER_CUBE_SIZE, true, PLAYER_COLOR);

        /* M3 sparks: active ring-pool particles, read-only Goldfish state. */
        for (u32 i = 0u; i < (u32)MAX_PARTICLES; i++) {
            const Spark *s = &gc->sparks[i];
            if (!s->active)
                continue;
            GRRLIB_ObjectView(s->x, s->y, s->z, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
            GRRLIB_DrawCube(PLATFORM_SPARK_SIZE, true, SPARK_COLOR);
        }
    }

    /* ---- 2. Restore 2D projection for the overlay (research D7) --------- */
    GRRLIB_2dMode();

    /* ---- 3. HUD: pure core formatting of read-only ElephantState --------- */
    HudSnapshot snap; /* stack local, never stored in either EGM struct */
    hud_snapshot_build_gc(es, gc, &snap);

    if (g_hud_text_ok) {
        GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, PLATFORM_HUD_Y,
                                snap.fuel_text, PLATFORM_HUD_FONT_SIZE,
                                PLATFORM_HUD_COLOR);
        GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, PLATFORM_HUD_Y + PLATFORM_HUD_LINE_H,
                                snap.timer_text, PLATFORM_HUD_FONT_SIZE,
                                PLATFORM_HUD_COLOR);
        GRRLIB_PrintfSystemFont(PLATFORM_HUD_X,
                                PLATFORM_HUD_Y + 2 * PLATFORM_HUD_LINE_H,
                                snap.best_text, PLATFORM_HUD_FONT_SIZE,
                                PLATFORM_HUD_COLOR);
        GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, PLATFORM_HUD_CARRIED_Y,
                                snap.carried_text, PLATFORM_HUD_FONT_SIZE,
                                PLATFORM_HUD_COLOR);
    } else {
        draw_hud_fallback_bar(es, gc);
    }
}
