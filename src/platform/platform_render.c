/* platform_render.c — GRRLIB 3D scene + 2D HUD overlay from read-only core
 * state (contracts/platform-interface.md, research D7).
 *
 * Prohibited here: fuel/time arithmetic and MM:SS construction. Every HUD
 * string comes from the pure core formatter (HudSnapshot, stack local); the
 * only platform arithmetic is presentation scaling of core-derived values.
 */
#include "platform_render.h"

#include <grrlib.h>

#include "game_mode.h"
#include "hud_format.h"

#ifdef NF_DEBUG_INPUT
#include <wiiuse/wpad.h>
#endif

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

#ifdef NF_DEBUG_INPUT
/* ---- Diagnostic overlay: raw libogc WPAD state (NF_DEBUG_INPUT builds) ----
 * Built with: make all EXTRA_CFLAGS=-DNF_DEBUG_INPUT
 * Purpose: show on screen whether the host actually delivers Wiimote/Nunchuk/
 * IR data to libogc ("can't move" diagnosis). Platform-only, stack-only,
 * compiled out of the shipping build entirely. */

#define NF_DBG_FONT_SIZE 16
#define NF_DBG_LINE_H    20
#define NF_DBG_COLOR     0x7CFF7CFFu /* bright green: obviously diagnostic */
#define NF_DBG_Y0        (PLATFORM_HUD_Y + 4 * PLATFORM_HUD_LINE_H)

static char *dbg_itoa(char *buf, s32 v) {
    char tmp[14];
    int n = 0;
    u32 u;
    if (v < 0) {
        *buf++ = '-';
        u = (u32)(-(v + 1)) + 1u; /* INT32_MIN-safe */
    } else {
        u = (u32)v;
    }
    do {
        tmp[n++] = (char)('0' + (int)(u % 10u));
        u /= 10u;
    } while (u != 0u);
    while (n > 0)
        *buf++ = tmp[--n];
    *buf = '\0';
    return buf;
}

static char *dbg_hex(char *buf, u32 v) {
    static const char digits[] = "0123456789ABCDEF";
    char tmp[9];
    int n = 0;
    do {
        tmp[n++] = digits[v & 0xFu];
        v >>= 4;
    } while (v != 0u && n < 8);
    while (n > 0)
        *buf++ = tmp[--n];
    *buf = '\0';
    return buf;
}

static char *dbg_f2(char *buf, f32 v) {
    s32 ip;
    u32 fp;
    if (v < 0.0f) {
        *buf++ = '-';
        v = -v;
    }
    ip = (s32)v;
    fp = (u32)((v - (f32)ip) * 100.0f + 0.5f);
    if (fp >= 100u) {
        ip += 1;
        fp -= 100u;
    }
    buf = dbg_itoa(buf, ip);
    *buf++ = '.';
    *buf++ = (char)('0' + (int)(fp / 10u));
    *buf++ = (char)('0' + (int)(fp % 10u));
    *buf = '\0';
    return buf;
}

static void dbg_draw_wpad(void) {
    const WPADData *pad = WPAD_Data(0);
    char line[96];
    char *p;
    int y = NF_DBG_Y0;

    if (pad == NULL) {
        GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, y, "WPAD: no data on chan 0",
                                NF_DBG_FONT_SIZE, NF_DBG_COLOR);
        return;
    }

    /* Line 1: libogc error / WPAD subsystem state (2 = enabled) / data mask.
     * err -1 = WPAD_ERR_NO_CONTROLLER: libogc sees no Wiimote at all. */
    p = line;
    p = dbg_itoa(p, (s32)pad->err);
    *p++ = '/';
    p = dbg_itoa(p, (s32)WPAD_GetStatus());
    *p++ = '/';
    p = dbg_hex(p, pad->data_present);
    GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, y, line, NF_DBG_FONT_SIZE,
                            NF_DBG_COLOR);
    y += NF_DBG_LINE_H;

    /* Line 2: extension type (0=none, 1=nunchuk, 255=unknown), then raw
     * stick pos and center (u8 0..255, rest ~128) when a Nunchuk is seen. */
    p = line;
    p = dbg_itoa(p, (s32)pad->exp.type);
    *p++ = ' ';
    if (pad->exp.type == WPAD_EXP_NUNCHUK) {
        const joystick_t *js = &pad->exp.nunchuk.js;
        p = dbg_itoa(p, (s32)js->pos.x);
        *p++ = ',';
        p = dbg_itoa(p, (s32)js->pos.y);
        *p++ = ' ';
        p = dbg_itoa(p, (s32)js->center.x);
        *p++ = ',';
        p = dbg_itoa(p, (s32)js->center.y);
    }
    GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, y, line, NF_DBG_FONT_SIZE,
                            NF_DBG_COLOR);
    y += NF_DBG_LINE_H;

    /* Line 3: normalized move vector (same formula as platform_input.c —
     * this is what the core deadzone/movement sees), buttons held in hex
     * (A = 0x0008, + = 0x1000, Home = 0x0080, Nunchuk Z = 0x00010000),
     * then IR valid flag and x,y. */
    {
        f32 mx = 0.0f;
        f32 mz = 0.0f;
        if (pad->exp.type == WPAD_EXP_NUNCHUK) {
            const joystick_t *js = &pad->exp.nunchuk.js;
            const u8 cx = (js->center.x != 0u) ? js->center.x : 128u;
            const u8 cy = (js->center.y != 0u) ? js->center.y : 128u;
            mx = ((f32)js->pos.x - (f32)cx) / 128.0f;
            mz = ((f32)js->pos.y - (f32)cy) / 128.0f;
            if (mx < -1.0f)
                mx = -1.0f;
            else if (mx > 1.0f)
                mx = 1.0f;
            if (mz < -1.0f)
                mz = -1.0f;
            else if (mz > 1.0f)
                mz = 1.0f;
        }
        p = line;
        p = dbg_f2(p, mx);
        *p++ = ',';
        p = dbg_f2(p, mz);
        *p++ = ' ';
        p = dbg_hex(p, WPAD_ButtonsHeld(0));
        *p++ = ' ';
        p = dbg_itoa(p, pad->ir.valid ? 1 : 0);
        *p++ = ' ';
        p = dbg_itoa(p, (s32)pad->ir.x);
        *p++ = ',';
        p = dbg_itoa(p, (s32)pad->ir.y);
        GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, y, line, NF_DBG_FONT_SIZE,
                                NF_DBG_COLOR);
    }
}
#endif /* NF_DEBUG_INPUT */

/* ---- M6 menu overlays (read-only core state + core-provided strings) ----- */

static void draw_menu_title(const char *title, const char *subtitle) {
    if (!g_hud_text_ok)
        return;
    GRRLIB_PrintfSystemFont(220.0f, 54.0f, title, PLATFORM_MENU_TITLE_SIZE,
                            PLATFORM_HUD_COLOR);
    if (subtitle != NULL) {
        GRRLIB_PrintfSystemFont(232.0f, 96.0f, subtitle,
                                PLATFORM_MENU_SMALL_SIZE,
                                PLATFORM_OVERLAY_MUTED_COLOR);
    }
}

static void draw_menu_item(f32 x, f32 y, bool selected, const char *label,
                           int size) {
    if (selected) {
        draw_rect_2d(x - 26.0f, y - 4.0f, 420.0f, (f32)size + 12.0f,
                     PLATFORM_OVERLAY_PANEL_COLOR);
    }
    if (!g_hud_text_ok)
        return;
    if (selected) {
        GRRLIB_PrintfSystemFont(x - 20.0f, y, ">", size,
                                PLATFORM_OVERLAY_SELECT_COLOR);
    }
    GRRLIB_PrintfSystemFont(x, y, label, size,
                            selected ? PLATFORM_OVERLAY_SELECT_COLOR
                                     : PLATFORM_HUD_COLOR);
}

static void draw_mode_select_overlay(const ElephantState *es,
                                     const GoldfishContext *gc) {
    draw_menu_title("NIGHT FIRE", "SELECT MODE");

    const u32 selected = gc->flow.mode_index;
    for (u32 m = 0u; m < (u32)GAME_MODE_COUNT; m++) {
        const GameModeInfo *info = game_mode_info((GameMode)m);
        const bool sel = (selected == m);
        const f32 y = 150.0f + (f32)m * 100.0f;
        char best[HUD_TEXT_BEST];

        hud_format_best(es->best_times[m], best, HUD_TEXT_BEST);
        if (sel) {
            draw_rect_2d(76.0f, y - 6.0f, 488.0f, 88.0f,
                         PLATFORM_OVERLAY_PANEL_COLOR);
        }
        if (g_hud_text_ok) {
            if (sel) {
                GRRLIB_PrintfSystemFont(86.0f, y, ">", 24,
                                        PLATFORM_OVERLAY_SELECT_COLOR);
            }
            GRRLIB_PrintfSystemFont(112.0f, y, info->name, 24,
                                    sel ? PLATFORM_OVERLAY_SELECT_COLOR
                                        : PLATFORM_HUD_COLOR);
            GRRLIB_PrintfSystemFont(112.0f, y + 30.0f, info->description,
                                    PLATFORM_MENU_SMALL_SIZE,
                                    PLATFORM_OVERLAY_MUTED_COLOR);
            GRRLIB_PrintfSystemFont(112.0f, y + 50.0f, best,
                                    PLATFORM_MENU_SMALL_SIZE,
                                    PLATFORM_HUD_COLOR);
        }
    }
    if (g_hud_text_ok) {
        GRRLIB_PrintfSystemFont(168.0f, 446.0f, "D-Pad: Select   A: Start",
                                PLATFORM_MENU_SMALL_SIZE,
                                PLATFORM_OVERLAY_MUTED_COLOR);
    }
}

static void draw_pause_overlay(const GoldfishContext *gc) {
    draw_rect_2d(0.0f, 0.0f, (f32)PLATFORM_SCREEN_W,
                 (f32)PLATFORM_SCREEN_H, PLATFORM_OVERLAY_DIM_COLOR);
    draw_menu_title("PAUSED", NULL);
    for (u32 i = 0u; i < GAME_PAUSE_ITEM_COUNT; i++) {
        const f32 y = 170.0f + (f32)i * (f32)PLATFORM_MENU_LINE_H;
        draw_menu_item(180.0f, y, gc->flow.pause_index == i,
                       game_flow_pause_item_label(i),
                       PLATFORM_MENU_ITEM_SIZE);
    }
}

static void draw_game_over_overlay(const ElephantState *es,
                                   const GoldfishContext *gc) {
    HudSnapshot snap;
    hud_snapshot_build_gc(es, gc, &snap);

    draw_rect_2d(0.0f, 0.0f, (f32)PLATFORM_SCREEN_W,
                 (f32)PLATFORM_SCREEN_H, PLATFORM_OVERLAY_DIM_COLOR);
    draw_menu_title("GAME OVER", NULL);

    if (g_hud_text_ok) {
        GRRLIB_PrintfSystemFont(210.0f, 130.0f, "TIME",
                                PLATFORM_MENU_SMALL_SIZE,
                                PLATFORM_OVERLAY_MUTED_COLOR);
        GRRLIB_PrintfSystemFont(290.0f, 128.0f, snap.timer_text, 22,
                                PLATFORM_HUD_COLOR);
        GRRLIB_PrintfSystemFont(210.0f, 162.0f, "MODE",
                                PLATFORM_MENU_SMALL_SIZE,
                                PLATFORM_OVERLAY_MUTED_COLOR);
        GRRLIB_PrintfSystemFont(290.0f, 160.0f,
                                game_mode_info(es->mode)->name, 22,
                                PLATFORM_HUD_COLOR);
        GRRLIB_PrintfSystemFont(210.0f, 198.0f, snap.best_text, 18,
                                PLATFORM_HUD_COLOR);
        if (gc->flow.new_record != 0u) {
            GRRLIB_PrintfSystemFont(210.0f, 226.0f, "NEW RECORD!", 22,
                                    PLATFORM_OVERLAY_SELECT_COLOR);
        }
    }

    for (u32 i = 0u; i < GAME_GAMEOVER_ITEM_COUNT; i++) {
        const f32 y = 296.0f + (f32)i * (f32)PLATFORM_MENU_LINE_H;
        draw_menu_item(180.0f, y, gc->flow.gameover_index == i,
                       game_flow_gameover_item_label(i),
                       PLATFORM_MENU_ITEM_SIZE);
    }
}

void platform_render_frame(const ElephantState *es, const GoldfishContext *gc) {
    const u32 screen = gc->flow.screen;

    /* ---- 1. 3D scene (hidden on MODE_SELECT so stale sessions never show) */
    if (screen != (u32)GAME_SCREEN_MODE_SELECT && gc->visible_count != 0u) {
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

    /* ---- 3. Screen overlay selected by transient flow state (M6) -------- */
    if (screen == (u32)GAME_SCREEN_PLAYING) {
        /* HUD: pure core formatting of read-only ElephantState. */
        HudSnapshot snap; /* stack local, never stored in either EGM struct */
        hud_snapshot_build_gc(es, gc, &snap);

        if (g_hud_text_ok) {
            GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, PLATFORM_HUD_Y,
                                    snap.fuel_text, PLATFORM_HUD_FONT_SIZE,
                                    PLATFORM_HUD_COLOR);
            GRRLIB_PrintfSystemFont(PLATFORM_HUD_X,
                                    PLATFORM_HUD_Y + PLATFORM_HUD_LINE_H,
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
    } else if (screen == (u32)GAME_SCREEN_PAUSED) {
        draw_pause_overlay(gc);
    } else if (screen == (u32)GAME_SCREEN_GAME_OVER) {
        draw_game_over_overlay(es, gc);
    } else {
        draw_mode_select_overlay(es, gc);
    }

#ifdef NF_DEBUG_INPUT
    dbg_draw_wpad();
#endif
}
