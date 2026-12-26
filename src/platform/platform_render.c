/* platform_render.c — M7 Emberlight Low-Poly renderer (presentation only).
 *
 * Contract: specs/007-visual-identity-pass/contracts/platform-interface.md.
 * Owns the GX pipeline for the Wii frame path: cinematic camera, fog, hero
 * campfire lighting, deterministic decor, pixel UI overlays, vignette.
 * Reads ElephantState/GoldfishContext only; never writes EGM state.
 */
#include "platform_render.h"

#include <gccore.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "decor_layout.h"
#include "elephant_state.h"
#include "game_flow.h"
#include "game_mode.h"
#include "goldfish_ctx.h"
#include "hud_format.h"
#include "platform_textures.h"
#include "platform_ui.h"
#include "sim.h"
#include "visual_motion.h"
#include "visual_theme.h"

#ifdef NF_DEBUG_INPUT
#include <wiiuse/wpad.h>
#endif

/* M6 fallback HUD constants (contract §8) — kept for the font/texture
 * unavailable path. */
#define HUD_MARGIN 24.0f
#define HUD_BAR_W 240.0f
#define HUD_BAR_H 12.0f
#define HUD_BAR_BG 0x1A1A1AFFu

/* Menu/overlay geometry not covered by platform_render.h (data-model §8). */
#define MENU_TITLE_SCALE 4u
#define MENU_HINT_Y 436.0f
#define PAUSE_TITLE_Y 148.0f
#define PAUSE_ITEM_Y0 196.0f
#define PAUSE_ITEM_GAP 34.0f
#define OVER_TITLE_Y 128.0f
#define OVER_TIME_Y 176.0f
#define OVER_MODE_Y 210.0f
#define OVER_BEST_Y 244.0f
#define OVER_RECORD_Y 280.0f
#define OVER_ITEM_Y0 316.0f
#define OVER_ITEM_GAP 34.0f

/* M7 presentation state (data-model §5). File-static, never exposed. */
typedef struct PlatformVisualState {
    u32 anim_tick;          /* advanced once per fixed tick (D3) */
    u32 last_screen;        /* GameScreen value last tick */
    u32 decor_seed;         /* world_seed the current decor was baked for */
    u32 decor_screen;       /* GameScreen the current decor was baked for */
    u32 decor_count;
    DecorInstance decor[MAX_DECOR];

    bool cam_initialized;
    f32 cam_x, cam_y, cam_z;    /* smoothed camera position */
    f32 look_x, look_y, look_z; /* smoothed look target */

    bool textures_ok;           /* platform_textures_init() result */
    bool ui_ok;                 /* pixel font atlas ready */
} PlatformVisualState;

static PlatformVisualState s_v;

/* HUD text path (M6 contract §8): false = GRRLIB system font unavailable. */
static bool g_hud_text_ok = true;

void platform_render_set_hud_text_ok(bool ok) { g_hud_text_ok = ok; }

bool platform_render_init(void) {
    memset(&s_v, 0, sizeof(s_v));
    s_v.last_screen = GAME_SCREEN_PLAYING;
    s_v.decor_count = 0;
    s_v.decor_seed = 0xFFFFFFFFu; /* force first bake */
    s_v.textures_ok = platform_textures_init();
    s_v.ui_ok = platform_ui_init();
    return s_v.textures_ok && s_v.ui_ok;
}

void platform_render_shutdown(void) {
    platform_ui_shutdown();
    platform_textures_shutdown();
    memset(&s_v, 0, sizeof(s_v));
}

/* ---------------------------------------------------------------------- */
/* Presentation tick (contract §1: the only mutating renderer entry point). */

/* Decor bakes only when the screen or world seed changes (data-model §5).
 * The menu diorama regenerates with no props (contract §2 note); gameplay
 * screens respect active-prop clearance. */
static void decor_ensure(const ElephantState *es, u32 screen) {
    if (s_v.decor_screen == screen && s_v.decor_seed == es->world_seed &&
        s_v.decor_count > 0) {
        return;
    }
    if (screen == GAME_SCREEN_MODE_SELECT) {
        s_v.decor_count = decor_layout_generate(
            s_v.decor, MAX_DECOR, es->world_seed, PLATFORM_GROUND_HALF_EXTENT,
            NULL, 0);
    } else {
        s_v.decor_count = decor_layout_generate(
            s_v.decor, MAX_DECOR, es->world_seed, PLATFORM_GROUND_HALF_EXTENT,
            es->static_props, MAX_PROPS);
    }
    s_v.decor_screen = screen;
    s_v.decor_seed = es->world_seed;
}

/* Camera model (research D11, contract §5). */
#define CAMERA_ORBIT_RADIUS 11.0f
#define CAMERA_ORBIT_HEIGHT 5.5f
#define CAMERA_ORBIT_LOOK_Y 1.5f
#define CAMERA_ORBIT_STEP   3579139u /* ~2^32/1200: one orbit per 20 s @ 60 Hz */
#define CAMERA_SMOOTH_Q8    31u      /* ~12% per tick soft chase */

/* Snap or smoothly approach the screen's camera target. Runs in the tick
 * (contract §1: the only mutating renderer entry point), so the frame path
 * only reads the pose. */
static void camera_update(const GoldfishContext *gc, u32 screen) {
    if (screen == (u32)GAME_SCREEN_MODE_SELECT) {
        f32 ox, oz;
        visual_orbit_xz(s_v.anim_tick, CAMERA_ORBIT_RADIUS, CAMERA_ORBIT_STEP,
                        &ox, &oz);
        s_v.cam_x = ox;
        s_v.cam_y = CAMERA_ORBIT_HEIGHT;
        s_v.cam_z = oz;
        s_v.look_x = 0.0f;
        s_v.look_y = CAMERA_ORBIT_LOOK_Y;
        s_v.look_z = 0.0f;
        s_v.cam_initialized = true;
        return;
    }

    if (screen == (u32)GAME_SCREEN_PLAYING) {
        const f32 px = gc->player.pos_x;
        const f32 pz = gc->player.pos_z;
        const f32 tx = px;
        const f32 ty = PLATFORM_CAMERA_HEIGHT;
        const f32 tz = pz + PLATFORM_CAMERA_BACK;
        const f32 lx = px;
        const f32 ly = PLATFORM_CAMERA_LOOK_Y;
        const f32 lz = pz;
        /* Resume keeps the pose; any other entry snaps (no cross-scene sweep). */
        const bool keep_pose =
            s_v.cam_initialized &&
            (s_v.last_screen == (u32)GAME_SCREEN_PLAYING ||
             s_v.last_screen == (u32)GAME_SCREEN_PAUSED);

        if (!keep_pose) {
            s_v.cam_x = tx;
            s_v.cam_y = ty;
            s_v.cam_z = tz;
            s_v.look_x = lx;
            s_v.look_y = ly;
            s_v.look_z = lz;
            s_v.cam_initialized = true;
            return;
        }
        s_v.cam_x = visual_approach(s_v.cam_x, tx, CAMERA_SMOOTH_Q8);
        s_v.cam_y = visual_approach(s_v.cam_y, ty, CAMERA_SMOOTH_Q8);
        s_v.cam_z = visual_approach(s_v.cam_z, tz, CAMERA_SMOOTH_Q8);
        s_v.look_x = visual_approach(s_v.look_x, lx, CAMERA_SMOOTH_Q8);
        s_v.look_y = visual_approach(s_v.look_y, ly, CAMERA_SMOOTH_Q8);
        s_v.look_z = visual_approach(s_v.look_z, lz, CAMERA_SMOOTH_Q8);
        return;
    }

    /* PAUSED / GAME_OVER (and unknown screens): freeze the presentation pose. */
    if (!s_v.cam_initialized) {
        s_v.cam_x = gc->player.pos_x;
        s_v.cam_y = PLATFORM_CAMERA_HEIGHT;
        s_v.cam_z = gc->player.pos_z + PLATFORM_CAMERA_BACK;
        s_v.look_x = gc->player.pos_x;
        s_v.look_y = PLATFORM_CAMERA_LOOK_Y;
        s_v.look_z = gc->player.pos_z;
        s_v.cam_initialized = true;
    }
}

void platform_render_tick(const ElephantState *es, const GoldfishContext *gc) {
    if (es == NULL || gc == NULL)
        return;
    const u32 screen = gc->flow.screen;

    /* Animation clock advances only while the diorama is alive: mode select
     * and playing. Paused and game over freeze the scene (D3). */
    if (screen == GAME_SCREEN_MODE_SELECT || screen == GAME_SCREEN_PLAYING) {
        s_v.anim_tick++;
    }

    camera_update(gc, screen);
    decor_ensure(es, screen);
    s_v.last_screen = screen;
}

/* ---------------------------------------------------------------------- */
/* GX 3D pipeline (contract §4, research D7).                              */

/* Install the M7 3D vertex format: POS + NRM + CLR0 + TEX0, all DIRECT,
 * texgen TEX0->identity, TEV stage0 MODULATE (tex * vertex colour).
 *
 * Must run after every GRRLIB_3dMode(): the disassembly shows 3dMode calls
 * GX_ClearVtxDesc and reinstalls only POS/CLR0(/NRM), never touches TEX0,
 * blend, texgen or NumTexGens, and GRRLIB_SetTexture sets the TEX0 VtxDesc
 * but no VtxAttrFmt/texgen. Vertex attribute order per vertex is the VA
 * index order: POS(9) -> NRM(10) -> CLR0(11) -> TEX0(13). */
static void install_3d_format(void) {
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_NRM, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GX_SetNumTexGens(1u);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
}

/* One box face: four corners (ccw seen from outside), shared normal, one
 * colour, UVs spanning the full 0..1 tile. GX requires every vertex's
 * attributes emitted in ascending VA-index order:
 * POS(9) -> NRM(10) -> CLR0(11) -> TEX0(13). */
static void box_face(f32 nx, f32 ny, f32 nz, u32 color,
                     f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1,
                     f32 x2, f32 y2, f32 z2, f32 x3, f32 y3, f32 z3) {
    GX_Position3f32(x0, y0, z0);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(color); GX_TexCoord2f32(0.0f, 0.0f);
    GX_Position3f32(x1, y1, z1);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(color); GX_TexCoord2f32(1.0f, 0.0f);
    GX_Position3f32(x2, y2, z2);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(color); GX_TexCoord2f32(1.0f, 1.0f);
    GX_Position3f32(x3, y3, z3);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(color); GX_TexCoord2f32(0.0f, 1.0f);
}

/* Textured low-poly box centred at the object-view origin. `size` scales the
 * unit cube; `sy` scales Y independently (logs/flames). Winding is ccw seen
 * from outside; 3dMode leaves culling NONE so any flip is harmless.
 * Texture must already be bound (platform_textures_bind) by the caller. */
static void draw_textured_box(f32 size, f32 sy, u32 color) {
    const f32 h = size * 0.5f;
    const f32 hy = h * sy;
    GX_Begin(GX_QUADS, GX_VTXFMT0, 24u);
    /* +Y top */
    box_face(0.0f, 1.0f, 0.0f, color,
             -h, hy, -h, h, hy, -h, h, hy, h, -h, hy, h);
    /* -Y bottom */
    box_face(0.0f, -1.0f, 0.0f, color,
             -h, -hy, h, h, -hy, h, h, -hy, -h, -h, -hy, -h);
    /* +Z front */
    box_face(0.0f, 0.0f, 1.0f, color,
             -h, -hy, h, h, -hy, h, h, hy, h, -h, hy, h);
    /* -Z back */
    box_face(0.0f, 0.0f, -1.0f, color,
             h, -hy, -h, -h, -hy, -h, -h, hy, -h, h, hy, -h);
    /* +X right */
    box_face(1.0f, 0.0f, 0.0f, color,
             h, -hy, h, h, -hy, -h, h, hy, -h, h, hy, h);
    /* -X left */
    box_face(-1.0f, 0.0f, 0.0f, color,
             -h, -hy, -h, -h, -hy, h, -h, hy, h, -h, hy, -h);
    GX_End();
}

/* Camera basis for billboards, refreshed once per frame before the scene
 * draws (see platform_render_frame). GX exposes no view-matrix accessors and
 * GRRLIB hides the view matrix, so derive it from the look-at pair the camera
 * code stores in s_v, matching a standard right-handed gluLookAt view:
 *   forward = normalize(look - eye)
 *   right   = normalize(cross(forward, worldUp)) = normalize(-fz, 0, fx)
 *   up      = cross(right, forward)  (unit automatically: right ⟂ forward) */
static f32 s_cam_fwd_x, s_cam_fwd_y, s_cam_fwd_z;
static f32 s_cam_right_x, s_cam_right_y, s_cam_right_z;
static f32 s_cam_up_x, s_cam_up_y, s_cam_up_z;

static void camera_basis_refresh(void) {
    f32 fx = s_v.look_x - s_v.cam_x;
    f32 fy = s_v.look_y - s_v.cam_y;
    f32 fz = s_v.look_z - s_v.cam_z;
    f32 len = sqrtf(fx * fx + fy * fy + fz * fz);
    if (len < 1e-4f) { /* degenerate eye==look: default to facing -Z */
        fx = 0.0f; fy = 0.0f; fz = -1.0f;
        len = 1.0f;
    }
    fx /= len; fy /= len; fz /= len;
    s_cam_fwd_x = fx; s_cam_fwd_y = fy; s_cam_fwd_z = fz;

    f32 rx = -fz, rz = fx; /* cross(forward, (0,1,0)) */
    f32 rlen = sqrtf(rx * rx + rz * rz);
    if (rlen < 1e-4f) {   /* looking straight up/down: any perpendicular */
        rx = 1.0f; rz = 0.0f;
        rlen = 1.0f;
    }
    rx /= rlen; rz /= rlen;
    s_cam_right_x = rx; s_cam_right_y = 0.0f; s_cam_right_z = rz;

    /* up = cross(right, forward) */
    s_cam_up_x = s_cam_right_y * fz - s_cam_right_z * fy;
    s_cam_up_y = s_cam_right_z * fx - s_cam_right_x * fz;
    s_cam_up_z = s_cam_right_x * fy - s_cam_right_y * fx;
}

/* Camera-facing quad (flames, embers, glow, sparks). The billboard axes are
 * the cached camera right/up vectors; the normal points at the camera
 * (-forward) so the campfire diffuse light shades it consistently.
 * `alpha_q8` scales the colour's A channel. */
static void draw_billboard(f32 x, f32 y, f32 z, f32 half, u32 color,
                           u32 alpha_q8) {
    const f32 rx = s_cam_right_x, ry = s_cam_right_y, rz = s_cam_right_z;
    const f32 ux = s_cam_up_x, uy = s_cam_up_y, uz = s_cam_up_z;
    const f32 nx = -s_cam_fwd_x, ny = -s_cam_fwd_y, nz = -s_cam_fwd_z;
    u32 c = color;
    if (alpha_q8 < 255u)
        c = (color & 0xFFFFFF00u) | (alpha_q8 & 0xFFu);
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4u);
    GX_Position3f32(x - rx * half - ux * half, y - ry * half - uy * half,
                    z - rz * half - uz * half);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(c); GX_TexCoord2f32(0.0f, 0.0f);
    GX_Position3f32(x + rx * half - ux * half, y + ry * half - uy * half,
                    z + rz * half - uz * half);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(c); GX_TexCoord2f32(1.0f, 0.0f);
    GX_Position3f32(x + rx * half + ux * half, y + ry * half + uy * half,
                    z + rz * half + uz * half);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(c); GX_TexCoord2f32(1.0f, 1.0f);
    GX_Position3f32(x - rx * half + ux * half, y - ry * half + uy * half,
                    z - rz * half + uz * half);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(c); GX_TexCoord2f32(0.0f, 1.0f);
    GX_End();
}

/* Opaque pass: 3dMode never touches blend and the previous frame's 2D UI
 * left blending enabled, so the opaque path must force GX_BM_NONE (D13). */
static void begin_opaque_pass(void) {
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GX_SetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
}

/* Additive effects: src*alpha + dst, depth test on, depth write off (D13). */
static void begin_additive_pass(void) {
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_OR);
}

/* ---------------------------------------------------------------------- */
/* Scene draws (contract §4 steps 4-7; research D9, D10, D13, D14).        */

/* Atmosphere / hero campfire constants (presentation-only). */
#define FOG_START_DIST        18.0f
#define FOG_END_DIST          55.0f
#define FOG_NEAR_Z            0.5f
#define FOG_FAR_Z             60.0f
#define DIFFUSE_LIGHT         0xFFF4E0FFu /* warm campfire diffuse (M6) */
#define LIGHT_FLICKER_SALT    0x51A7F1E3u
#define LIGHT_FLICKER_MIN     0.90f       /* flicker multiplier [0.90, 1.00] */

/* Player lantern flashlamp (GX_LIGHT1, presentation only). Its brightness is
 * a fixed fraction of the campfire's derived intensity and is defensively
 * clamped below the campfire's flickered brightness every frame, so it can
 * never outshine GX_LIGHT0 (FR-011 source of truth remains read-only). */
#define PLAYER_LAMP_RADIUS        6.5f
#define PLAYER_LAMP_INTENSITY_FRAC 0.55f
#define PLAYER_LAMP_FLICKER_SALT  0x6C62272Eu
#define PLAYER_LAMP_FLICKER_MIN   0.94f
#define PLAYER_LAMP_COLOR         0xFFE2B4FFu /* warm lantern glow */
#define PLAYER_LAMP_OFF_COLOR     0x000000FFu /* black: neutralizes GX_LIGHT1 */
#define PLAYER_LAMP_GLOW_HALF     0.48f
#define PLAYER_LAMP_SIDE          0.46f /* right-hand lantern offset */
#define PLAYER_LAMP_FWD           0.10f
#define PLAYER_LAMP_Y             0.72f
#define PLAYER_LAMP_W             0.16f
#define PLAYER_LAMP_H             0.24f

#define CAMPFIRE_X            0.0f
#define CAMPFIRE_Z            0.0f
#define CAMPFIRE_STONE_COUNT  10u
#define CAMPFIRE_STONE_RADIUS 1.10f
#define CAMPFIRE_STONE_BASE   0.34f
#define CAMPFIRE_STONE_SALT   0x3C6EF372u
#define CAMPFIRE_LOG_COUNT    4u
#define CAMPFIRE_LOG_Y        0.22f
#define CAMPFIRE_LOG_LEN      1.15f
#define CAMPFIRE_LOG_THICK    0.26f
#define CAMPFIRE_LOG_SALT     0xA54FF53Au
#define CAMPFIRE_FLAME_LAYERS 3u
#define CAMPFIRE_FLAME_SALT   0x510E527Fu
#define CAMPFIRE_EMBER_COUNT  16u
#define CAMPFIRE_EMBER_SALT   0x9B05688Cu
#define CAMPFIRE_GLOW_HALF    4.0f

#define GROUND_GRID           16u /* D14: 16x16 textured ground quads */
#define GROUND_ALT_SALT       0x6A09E667u
#define GROUND_TINT_SALT      0xBB67AE85u

static GXColor rgba_to_gxcolor(u32 rgba) {
    GXColor c;
    c.r = (u8)((rgba >> 24) & 0xFFu);
    c.g = (u8)((rgba >> 16) & 0xFFu);
    c.b = (u8)((rgba >> 8) & 0xFFu);
    c.a = (u8)(rgba & 0xFFu);
    return c;
}

/* Fixed-function fog during the 3D pass (research D13); disabled before the
 * 2D UI pass so overlays stay crisp. */
static void scene_fog_enable(void) {
    GX_SetFog(GX_FOG_LIN, FOG_START_DIST, FOG_END_DIST, FOG_NEAR_Z, FOG_FAR_Z,
              rgba_to_gxcolor(visual_color(VISUAL_ROLE_NIGHT_VOID)));
}

static void scene_fog_disable(void) {
    GX_SetFog(GX_FOG_NONE, 0.0f, 0.0f, FOG_NEAR_Z, FOG_FAR_Z,
              rgba_to_gxcolor(visual_color(VISUAL_ROLE_NIGHT_VOID)));
}

/* Player lantern world position (shared by the GX_LIGHT1 point light, the
 * opaque lantern body and the additive glow billboard). */
static void player_lamp_world(f32 player_x, f32 player_z, f32 yaw,
                              f32 *out_x, f32 *out_y, f32 *out_z) {
    const f32 fx = sinf(yaw);
    const f32 fz = cosf(yaw);
    const f32 rx = cosf(yaw);
    const f32 rz = -sinf(yaw);
    *out_x = player_x + rx * PLAYER_LAMP_SIDE + fx * PLAYER_LAMP_FWD;
    *out_y = PLAYER_LAMP_Y;
    *out_z = player_z + rz * PLAYER_LAMP_SIDE + fz * PLAYER_LAMP_FWD;
}

/* Hero lighting (contract §4): cool ambient + campfire diffuse scaled by a
 * presentation-only flicker in [0.90, 1.00]. Core radius/intensity remain
 * authoritative and are never written back (FR-053). GX_LIGHT1 is the
 * player's lantern lamp: refreshed every frame (including menu, where it is
 * loaded as black because GRRLIB's light mask bit is sticky once set). */
static void scene_lighting(f32 radius, f32 intensity, bool player_lamp_on,
                           f32 player_x, f32 player_z, f32 player_yaw) {
    const f32 f01 = visual_flicker01(s_v.anim_tick, LIGHT_FLICKER_SALT);
    const f32 flicker = LIGHT_FLICKER_MIN + (1.0f - LIGHT_FLICKER_MIN) * f01;
    const f32 campfire_brightness = intensity * flicker;

    GRRLIB_SetLightAmbient(visual_color(VISUAL_ROLE_AMBIENT_NIGHT));
    GRRLIB_SetLightDiff(0u, (guVector){0.0f, 1.0f, 0.0f},
                        radius, campfire_brightness, DIFFUSE_LIGHT);

    if (player_lamp_on && intensity > 0.0f && radius > 0.0f) {
        f32 lx, ly, lz;
        player_lamp_world(player_x, player_z, player_yaw, &lx, &ly, &lz);
        const f32 lf = visual_flicker01(s_v.anim_tick,
                                        PLAYER_LAMP_FLICKER_SALT);
        const f32 lamp_flicker =
            PLAYER_LAMP_FLICKER_MIN + (1.0f - PLAYER_LAMP_FLICKER_MIN) * lf;
        f32 lamp_brightness =
            intensity * PLAYER_LAMP_INTENSITY_FRAC * lamp_flicker;
        if (lamp_brightness >= campfire_brightness)
            lamp_brightness = campfire_brightness * 0.75f;
        const f32 lamp_radius =
            (radius < PLAYER_LAMP_RADIUS) ? radius : PLAYER_LAMP_RADIUS;
        GRRLIB_SetLightDiff(1u, (guVector){lx, ly, lz}, lamp_radius,
                            lamp_brightness, PLAYER_LAMP_COLOR);
    } else {
        GRRLIB_SetLightDiff(1u, (guVector){0.0f, 0.0f, 0.0f}, 1.0f, 1.0f,
                            PLAYER_LAMP_OFF_COLOR);
    }
}

/* Emissive/additive effects are self-lit: pass the vertex colour through
 * unlit, mirroring the GX_COLOR0A0 channel state GRRLIB_2dMode leaves
 * behind. The next frame's scene_lighting() re-enables both point lights. */
static void scene_lighting_off(void) {
    GX_SetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_VTX, GX_SRC_VTX,
                   0u, GX_DF_NONE, GX_AF_NONE);
}

/* Deterministic polar -> XZ (same convention as visual_orbit_xz): `phase`
 * wraps a full turn. */
static void polar_xz(u32 phase, f32 radius, f32 *out_x, f32 *out_z) {
    *out_x = radius * (f32)visual_cos_q15(phase) / 32768.0f;
    *out_z = radius * (f32)visual_sin_q15(phase) / 32768.0f;
}

/* Ground: 16x16 quads over the clearing; a deterministic hash subset uses
 * TEX_GROUND_ALT for patchwork variation. Each texture is bound once and
 * vertices are batched into one GX_Begin per texture. */
static bool ground_cell_alt(u32 gx, u32 gz) {
    return (visual_hash2(gz * GROUND_GRID + gx, GROUND_ALT_SALT) & 3u) == 0u;
}

static u32 ground_cell_tint(u32 gx, u32 gz) {
    const u32 t = (visual_hash2(gz * GROUND_GRID + gx, GROUND_TINT_SALT) >> 24) &
                  0x3Fu;
    return visual_mix_rgba(0xFFFFFFFFu, visual_color(VISUAL_ROLE_GROUND_SHADOW),
                           t);
}

static void ground_quad_emit(f32 x0, f32 z0, f32 x1, f32 z1, u32 color) {
    GX_Position3f32(x0, 0.0f, z0); GX_Normal3f32(0.0f, 1.0f, 0.0f);
    GX_Color1u32(color); GX_TexCoord2f32(0.0f, 0.0f);
    GX_Position3f32(x1, 0.0f, z0); GX_Normal3f32(0.0f, 1.0f, 0.0f);
    GX_Color1u32(color); GX_TexCoord2f32(1.0f, 0.0f);
    GX_Position3f32(x1, 0.0f, z1); GX_Normal3f32(0.0f, 1.0f, 0.0f);
    GX_Color1u32(color); GX_TexCoord2f32(1.0f, 1.0f);
    GX_Position3f32(x0, 0.0f, z1); GX_Normal3f32(0.0f, 1.0f, 0.0f);
    GX_Color1u32(color); GX_TexCoord2f32(0.0f, 1.0f);
}

/* Bound-texture cache for the textured 3D pass; reset at the start of each
 * frame's scene so it never trusts the previous frame's 2D end state. */
static PlatformTexture s_bound_3d = PLATFORM_TEX_COUNT;

static void scene_bind(PlatformTexture tex) {
    if (s_bound_3d != tex) {
        platform_textures_bind(tex, false);
        s_bound_3d = tex;
    }
}

static void draw_ground(void) {
    const f32 half = PLATFORM_GROUND_HALF_EXTENT;
    const f32 step = (2.0f * half) / (f32)GROUND_GRID;
    u32 gx, gz, alt_count = 0u;

    for (gz = 0u; gz < GROUND_GRID; gz++) {
        for (gx = 0u; gx < GROUND_GRID; gx++) {
            if (ground_cell_alt(gx, gz))
                alt_count++;
        }
    }

    GRRLIB_ObjectView(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                      1.0f, 1.0f, 1.0f);

    scene_bind(PLATFORM_TEX_GROUND);
    GX_Begin(GX_QUADS, GX_VTXFMT0,
             (u16)((GROUND_GRID * GROUND_GRID - alt_count) * 4u));
    for (gz = 0u; gz < GROUND_GRID; gz++) {
        for (gx = 0u; gx < GROUND_GRID; gx++) {
            f32 x0, z0;
            if (ground_cell_alt(gx, gz))
                continue;
            x0 = -half + (f32)gx * step;
            z0 = -half + (f32)gz * step;
            ground_quad_emit(x0, z0, x0 + step, z0 + step,
                             ground_cell_tint(gx, gz));
        }
    }
    GX_End();

    if (alt_count > 0u) {
        scene_bind(PLATFORM_TEX_GROUND_ALT);
        GX_Begin(GX_QUADS, GX_VTXFMT0, (u16)(alt_count * 4u));
        for (gz = 0u; gz < GROUND_GRID; gz++) {
            for (gx = 0u; gx < GROUND_GRID; gx++) {
                f32 x0, z0;
                if (!ground_cell_alt(gx, gz))
                    continue;
                x0 = -half + (f32)gx * step;
                z0 = -half + (f32)gz * step;
                ground_quad_emit(x0, z0, x0 + step, z0 + step,
                                 ground_cell_tint(gx, gz));
            }
        }
        GX_End();
    }
}

/* One textured box via the object view: position, yaw (degrees) and a
 * non-uniform scale applied to the unit cube. Caller binds the texture. */
static void draw_unit_box(f32 x, f32 y, f32 z, f32 yaw_deg,
                          f32 sx, f32 sy, f32 sz, u32 color) {
    GRRLIB_ObjectView(x, y, z, 0.0f, yaw_deg, 0.0f, sx, sy, sz);
    draw_textured_box(1.0f, 1.0f, color);
}

/* Campfire stone ring: 10 hash-jittered stone boxes at radius 1.1 (D9). */
static void draw_campfire_stones(void) {
    const u32 step = (u32)(4294967296ULL / (u64)CAMPFIRE_STONE_COUNT);
    u32 i;

    scene_bind(PLATFORM_TEX_STONE);
    for (i = 0u; i < CAMPFIRE_STONE_COUNT; i++) {
        const u32 h = visual_hash2(i, CAMPFIRE_STONE_SALT);
        const f32 size = CAMPFIRE_STONE_BASE *
                         (0.80f + 0.40f * visual_unit_f32(
                              visual_hash2(i, CAMPFIRE_STONE_SALT + 1u)));
        const f32 height = size *
                           (0.70f + 0.30f * visual_unit_f32(
                                visual_hash2(i, CAMPFIRE_STONE_SALT + 2u)));
        const f32 yaw = visual_unit_f32(
                            visual_hash2(i, CAMPFIRE_STONE_SALT + 3u)) * 90.0f;
        const u32 jitter = (u32)(visual_unit_f32(h) * 0x10000000f);
        const f32 radius = CAMPFIRE_STONE_RADIUS +
                           (visual_unit_f32(visual_hash2(
                                i, CAMPFIRE_STONE_SALT + 4u)) - 0.5f) * 0.16f;
        f32 x, z;

        polar_xz(i * step + jitter, radius, &x, &z);
        draw_unit_box(CAMPFIRE_X + x, height * 0.5f, CAMPFIRE_Z + z, yaw,
                      size, height, size * 0.85f, 0xFFFFFFFFu);
    }
}

/* Crossed logs: 4 wood boxes at y=0.22, yaw 0/45/90/135 deg + jitter (D9). */
static void draw_campfire_logs(void) {
    u32 i;

    scene_bind(PLATFORM_TEX_WOOD);
    for (i = 0u; i < CAMPFIRE_LOG_COUNT; i++) {
        const u32 h = visual_hash2(i, CAMPFIRE_LOG_SALT);
        const u32 h2 = visual_hash2(i, CAMPFIRE_LOG_SALT + 1u);
        const u32 h3 = visual_hash2(i, CAMPFIRE_LOG_SALT + 2u);
        const u32 h4 = visual_hash2(i, CAMPFIRE_LOG_SALT + 3u);
        const f32 yaw = (f32)i * 45.0f + (visual_unit_f32(h) - 0.5f) * 16.0f;
        const f32 ox = (visual_unit_f32(h2) - 0.5f) * 0.22f;
        const f32 oz = (visual_unit_f32(h3) - 0.5f) * 0.22f;
        const f32 len = CAMPFIRE_LOG_LEN * (0.88f + 0.24f * visual_unit_f32(h4));

        draw_unit_box(CAMPFIRE_X + ox, CAMPFIRE_LOG_Y, CAMPFIRE_Z + oz, yaw,
                      len, CAMPFIRE_LOG_THICK, CAMPFIRE_LOG_THICK, 0xFFFFFFFFu);
    }
}

/* Fuel-driven presentation dimming: keeps flames/embers visible for the
 * whole session while letting them dim with the core light intensity. */
static f32 flame_dim(f32 inten) {
    if (inten < 0.0f)
        inten = 0.0f;
    else if (inten > 1.0f)
        inten = 1.0f;
    return 0.55f + 0.45f * inten;
}

/* Flame: 3 layered camera-facing additive billboards (D9), each flickering
 * on its own hash salt. Called with TEX_GLOW bound and lighting off. */
static void draw_campfire_flames(f32 inten) {
    static const VisualRole k_roles[CAMPFIRE_FLAME_LAYERS] = {
        VISUAL_ROLE_FIRE_ORANGE, VISUAL_ROLE_FIRE_AMBER, VISUAL_ROLE_FIRE_CORE
    };
    const f32 dim = flame_dim(inten);
    u32 i;

    for (i = 0u; i < CAMPFIRE_FLAME_LAYERS; i++) {
        const f32 f = visual_flicker01(s_v.anim_tick, CAMPFIRE_FLAME_SALT + i);
        const f32 half = (0.88f - 0.24f * (f32)i) * (0.85f + 0.30f * f);
        const f32 y = 0.82f + 0.06f * (f32)i + 0.16f * f;
        const u32 alpha = (u32)((175.0f + 75.0f * f) * dim);

        draw_billboard(CAMPFIRE_X, y, CAMPFIRE_Z, half,
                       visual_color(k_roles[i]), alpha);
    }
}

/* Embers: 16 additive billboards rising on deterministic 16-bit loops and
 * fading with height (D9); no gameplay state involved. */
static void draw_campfire_embers(f32 inten) {
    const f32 dim = 0.50f + 0.50f * (flame_dim(inten) - 0.55f) / 0.45f;
    u32 i;

    for (i = 0u; i < CAMPFIRE_EMBER_COUNT; i++) {
        const u32 h = visual_hash2(i, CAMPFIRE_EMBER_SALT);
        const u32 h2 = visual_hash2(i, CAMPFIRE_EMBER_SALT + 1u);
        const u32 h3 = visual_hash2(i, CAMPFIRE_EMBER_SALT + 2u);
        const u32 rate = 300u + (u32)(visual_unit_f32(h3) * 340.0f);
        const u32 phase = ((u32)(visual_unit_f32(h) * 65535.0f) +
                           s_v.anim_tick * rate) & 0xFFFFu;
        const f32 life = (f32)phase / 65536.0f;
        const f32 radius = 0.18f + 0.52f * visual_unit_f32(h2);
        const f32 y = 0.25f + life * 3.1f;
        const f32 fade = 1.0f - life;
        const u32 alpha = (u32)(fade * fade * 255.0f * dim);
        f32 x, z;

        polar_xz(h, radius, &x, &z);
        draw_billboard(CAMPFIRE_X + x, y, CAMPFIRE_Z + z,
                       0.08f + 0.07f * fade,
                       visual_color(VISUAL_ROLE_FIRE_AMBER), alpha);
    }
}

/* Glow halo: one large camera-facing billboard; alpha scales with the core
 * campfire light intensity (read-only). Called with TEX_GLOW bound and
 * lighting off. */
static void draw_campfire_glow(f32 inten) {
    u32 alpha;

    if (inten <= 0.0f)
        return;
    if (inten > 1.0f)
        inten = 1.0f;
    alpha = (u32)(inten * 190.0f);
    if (alpha == 0u)
        return;
    draw_billboard(CAMPFIRE_X, 0.95f, CAMPFIRE_Z, CAMPFIRE_GLOW_HALF,
                   visual_color(VISUAL_ROLE_FIRE_ORANGE), alpha);
}

/* ---------------------------------------------------------------------- */
/* Environment decor, props, characters and additive glows (D9/D10/D14).   */

#define PROP_YAW_SALT      0x1F83D9ABu
#define DECOR_LANTERN_SALT 0x5BE0CD19u
#define ENEMY_YAW_SALT     0x3D8F1A2Bu
#define ENEMY_EYE_SALT     0x7F4A7C15u
#define RAD_TO_DEG         57.2957795f

/* Subtle per-variant darkening toward the cool ground shadow so repeated
 * foliage shapes read as distinct without leaving the palette. */
static u32 decor_tint(u32 base_extra, u8 variant) {
    return visual_mix_rgba(0xFFFFFFFFu, visual_color(VISUAL_ROLE_GROUND_SHADOW),
                           base_extra + (u32)variant * 12u);
}

/* Opaque decor: one deterministic low-poly cluster per active instance.
 * Shapes stay below the menu orbit height (D11) to avoid camera clipping. */
static void draw_decor_opaque(void) {
    u32 i;

    for (i = 0u; i < s_v.decor_count; i++) {
        const DecorInstance *d = &s_v.decor[i];
        const f32 x = d->x;
        const f32 z = d->z;
        const f32 s = d->scale;
        const f32 yaw = d->yaw_deg;
        const u8 v = d->variant;

        if (!d->active)
            continue;

        switch (d->kind) {
        case DECOR_PINE: {
            const u32 foliage = decor_tint(24u, v);
            scene_bind(PLATFORM_TEX_WOOD_DARK);
            draw_unit_box(x, 0.45f * s, z, yaw, 0.30f * s, 0.90f * s,
                          0.30f * s, 0xFFFFFFFFu);
            scene_bind(PLATFORM_TEX_GROUND);
            draw_unit_box(x, 0.92f * s, z, yaw, 1.05f * s, 0.62f * s,
                          1.05f * s, foliage);
            draw_unit_box(x, 1.40f * s, z, yaw + 25.0f, 0.80f * s, 0.58f * s,
                          0.80f * s, foliage);
            draw_unit_box(x, 1.86f * s, z, yaw + 50.0f, 0.52f * s, 0.50f * s,
                          0.52f * s, foliage);
            break;
        }
        case DECOR_BUSH: {
            const u32 foliage = decor_tint(34u, v);
            const f32 ox = (v & 1u) ? 0.18f * s : -0.18f * s;
            const f32 oz = (v & 2u) ? 0.14f * s : -0.14f * s;
            scene_bind(PLATFORM_TEX_GROUND);
            draw_unit_box(x, 0.23f * s, z, yaw, 0.68f * s, 0.46f * s,
                          0.60f * s, foliage);
            draw_unit_box(x + ox, 0.36f * s, z + oz, yaw + 30.0f,
                          0.42f * s, 0.34f * s, 0.42f * s, foliage);
            break;
        }
        case DECOR_ROCK:
            scene_bind(PLATFORM_TEX_STONE);
            draw_unit_box(x, 0.24f * s, z, yaw, 0.64f * s, 0.48f * s,
                          0.54f * s, decor_tint(10u, v));
            break;
        case DECOR_GRASS: {
            const u32 blade = decor_tint(32u, v);
            scene_bind(PLATFORM_TEX_GROUND);
            draw_unit_box(x, 0.19f * s, z, yaw, 0.40f * s, 0.38f * s,
                          0.07f * s, blade);
            draw_unit_box(x, 0.19f * s, z, yaw + 90.0f, 0.40f * s, 0.38f * s,
                          0.07f * s, blade);
            break;
        }
        case DECOR_MUSHROOM: {
            const u32 stem = visual_mix_rgba(
                0xFFFFFFFFu, visual_color(VISUAL_ROLE_UI_CREAM), 140u);
            const u32 cap = visual_mix_rgba(
                0xFFFFFFFFu, visual_color(VISUAL_ROLE_FIRE_ORANGE),
                150u + (u32)v * 20u);
            scene_bind(PLATFORM_TEX_WOOD);
            draw_unit_box(x, 0.17f * s, z, yaw, 0.13f * s, 0.34f * s,
                          0.13f * s, stem);
            scene_bind(PLATFORM_TEX_CLOTH);
            draw_unit_box(x, 0.39f * s, z, yaw, 0.44f * s, 0.18f * s,
                          0.44f * s, cap);
            break;
        }
        case DECOR_LANTERN:
            scene_bind(PLATFORM_TEX_WOOD_DARK);
            draw_unit_box(x, 0.65f * s, z, yaw, 0.16f * s, 1.30f * s,
                          0.16f * s, 0xFFFFFFFFu);
            draw_unit_box(x, 1.42f * s, z, yaw, 0.28f * s, 0.24f * s,
                          0.28f * s, 0xFFFFFFFFu);
            draw_unit_box(x, 1.58f * s, z, yaw, 0.40f * s, 0.08f * s,
                          0.40f * s, 0xFFFFFFFFu);
            break;
        default:
            break;
        }
    }
}

/* Active M3 wood pickups (read-only static_props); deterministic yaw from the
 * slot index, branch = lighter and thinner, log = darker and chunkier. */
static void draw_props(const ElephantState *es) {
    u32 i;

    for (i = 0u; i < (u32)MAX_PROPS; i++) {
        const StaticProp *p = &es->static_props[i];
        const f32 yaw =
            visual_unit_f32(visual_hash2(i, PROP_YAW_SALT)) * 360.0f;

        if (!p->active)
            continue;
        if (p->kind == 1u) {
            const f32 len = PLATFORM_PROP_LOG_SIZE * 1.15f;
            scene_bind(PLATFORM_TEX_WOOD_DARK);
            draw_unit_box(p->x, 0.15f, p->z, yaw, len, 0.30f, 0.34f,
                          0xFFFFFFFFu);
        } else {
            const f32 len = PLATFORM_PROP_BRANCH_SIZE * 1.20f;
            scene_bind(PLATFORM_TEX_WOOD);
            draw_unit_box(p->x, 0.09f, p->z, yaw, len, 0.18f, 0.20f,
                          0xFFFFFFFFu);
        }
    }
}

/* Player: 7-box low-poly silhouette (torso, head, 2 legs, 2 arms, carried
 * lantern) facing the core yaw (radians; local +Z = player forward). */
static void draw_player(const GoldfishContext *gc) {
    const f32 px = gc->player.pos_x;
    const f32 pz = gc->player.pos_z;
    const f32 yaw = gc->player.yaw;
    const f32 yaw_deg = yaw * RAD_TO_DEG;
    const f32 fx = sinf(yaw);
    const f32 fz = cosf(yaw);
    const f32 rx = cosf(yaw);
    const f32 rz = -sinf(yaw);
    const u32 coat = visual_mix_rgba(
        0xFFFFFFFFu, visual_color(VISUAL_ROLE_PLAYER), 72u);
    const u32 sleeve = visual_mix_rgba(
        0xFFFFFFFFu, visual_color(VISUAL_ROLE_PLAYER), 110u);
    const u32 skin = visual_mix_rgba(
        0xFFFFFFFFu, visual_color(VISUAL_ROLE_UI_CREAM), 160u);
    const u32 pants = visual_mix_rgba(
        0xFFFFFFFFu, visual_color(VISUAL_ROLE_WOOD_DARK), 130u);

    scene_bind(PLATFORM_TEX_CLOTH);
    /* left leg / right leg */
    draw_unit_box(px - rx * 0.15f, 0.30f, pz - rz * 0.15f, yaw_deg,
                  0.22f, 0.52f, 0.24f, pants);
    draw_unit_box(px + rx * 0.15f, 0.30f, pz + rz * 0.15f, yaw_deg,
                  0.22f, 0.52f, 0.24f, pants);
    /* torso */
    draw_unit_box(px, 0.88f, pz, yaw_deg, 0.56f, 0.62f, 0.38f, coat);
    /* head */
    draw_unit_box(px, 1.38f, pz, yaw_deg, 0.40f, 0.38f, 0.40f, skin);
    /* left arm / right arm, slightly forward */
    draw_unit_box(px - rx * 0.37f + fx * 0.02f, 0.92f,
                  pz - rz * 0.37f + fz * 0.02f, yaw_deg,
                  0.16f, 0.48f, 0.22f, sleeve);
    draw_unit_box(px + rx * 0.37f + fx * 0.02f, 0.92f,
                  pz + rz * 0.37f + fz * 0.02f, yaw_deg,
                  0.16f, 0.48f, 0.22f, sleeve);

    /* Carried lantern frame in the right hand; the additive pass adds its
     * warm core glow and GX_LIGHT1 casts its local pool of light. */
    {
        f32 lx, ly, lz;
        player_lamp_world(px, pz, yaw, &lx, &ly, &lz);
        scene_bind(PLATFORM_TEX_WOOD_DARK);
        draw_unit_box(lx, ly, lz, yaw_deg, PLAYER_LAMP_W, PLAYER_LAMP_H,
                      PLAYER_LAMP_W, 0xFFFFFFFFu);
    }
}

/* Enemy silhouettes (FR-026): body + head for every alive enemy, never culled
 * by light radius; eyes are additive billboards in the additive pass. */
static void draw_enemies(const ElephantState *es) {
    u32 i;
    u32 count = es->enemy_count;

    if (count > (u32)MAX_ENEMIES)
        count = (u32)MAX_ENEMIES;
    scene_bind(PLATFORM_TEX_ENEMY);
    for (i = 0u; i < count; i++) {
        const Enemy *e = &es->enemies[i];
        const f32 yaw =
            visual_unit_f32(visual_hash2(i, ENEMY_YAW_SALT)) * 360.0f;

        if (!e->alive)
            continue;
        draw_unit_box(e->x, PLATFORM_ENEMY_BODY_Y, e->z, yaw,
                      PLATFORM_ENEMY_BODY_SIZE, PLATFORM_ENEMY_BODY_SIZE,
                      PLATFORM_ENEMY_BODY_SIZE, 0xFFFFFFFFu);
        draw_unit_box(e->x, PLATFORM_ENEMY_HEAD_Y, e->z, yaw,
                      PLATFORM_ENEMY_HEAD_SIZE, PLATFORM_ENEMY_HEAD_SIZE,
                      PLATFORM_ENEMY_HEAD_SIZE, 0xFFFFFFFFu);
    }
}

/* Lantern glow billboards (additive pass; visual only). */
static void draw_decor_glows(void) {
    u32 i;

    for (i = 0u; i < s_v.decor_count; i++) {
        const DecorInstance *d = &s_v.decor[i];
        f32 f, half;
        u32 alpha;

        if (!d->active || d->kind != (u8)DECOR_LANTERN)
            continue;
        f = visual_flicker01(s_v.anim_tick, DECOR_LANTERN_SALT + i);
        half = 0.42f * d->scale * (0.90f + 0.20f * f);
        alpha = (u32)(140.0f + 80.0f * f);
        draw_billboard(d->x, 1.44f * d->scale, d->z, half,
                       visual_color(VISUAL_ROLE_FIRE_AMBER), alpha);
    }
}

/* Enemy ember eyes: always drawn for alive enemies regardless of light
 * radius, offset toward the player so they read as a face. */
static void draw_enemy_eyes(const ElephantState *es,
                            const GoldfishContext *gc) {
    u32 i;
    u32 count = es->enemy_count;

    if (count > (u32)MAX_ENEMIES)
        count = (u32)MAX_ENEMIES;
    for (i = 0u; i < count; i++) {
        const Enemy *e = &es->enemies[i];
        f32 dx, dz, len, px, pz, ex, ez, ey, f;
        u32 alpha;

        if (!e->alive)
            continue;
        dx = gc->player.pos_x - e->x;
        dz = gc->player.pos_z - e->z;
        len = sqrtf(dx * dx + dz * dz);
        if (len < 1e-4f) {
            dx = 0.0f;
            dz = 1.0f;
            len = 1.0f;
        }
        dx /= len;
        dz /= len;
        px = -dz;
        pz = dx;
        ex = e->x + dx * 0.24f;
        ez = e->z + dz * 0.24f;
        ey = PLATFORM_ENEMY_HEAD_Y + 0.02f;
        f = visual_flicker01(s_v.anim_tick, ENEMY_EYE_SALT + i);
        alpha = (u32)(190.0f + 65.0f * f);
        draw_billboard(ex + px * 0.10f, ey, ez + pz * 0.10f, 0.075f,
                       visual_color(VISUAL_ROLE_ENEMY_EYES), alpha);
        draw_billboard(ex - px * 0.10f, ey, ez - pz * 0.10f, 0.075f,
                       visual_color(VISUAL_ROLE_ENEMY_EYES), alpha);
    }
}

/* Player lantern core: small warm additive billboard at the lamp position
 * so the lamp source itself reads visibly brighter, still dimmer/smaller
 * than the campfire halo. Called with TEX_GLOW bound and lighting off. */
static void draw_player_lamp_glow(const GoldfishContext *gc) {
    f32 lx, ly, lz;
    player_lamp_world(gc->player.pos_x, gc->player.pos_z, gc->player.yaw,
                      &lx, &ly, &lz);
    const f32 f = visual_flicker01(s_v.anim_tick, PLAYER_LAMP_FLICKER_SALT);
    draw_billboard(lx, ly, lz,
                   PLAYER_LAMP_GLOW_HALF * (0.94f + 0.12f * f),
                   visual_color(VISUAL_ROLE_FIRE_AMBER),
                   (u32)(120.0f + 70.0f * f));
}

/* M3 stoke sparks: active, still-living ring-pool particles as additive
 * embers (read-only Goldfish state). */
static void draw_sparks(const GoldfishContext *gc) {
    u32 i;

    for (i = 0u; i < (u32)MAX_PARTICLES; i++) {
        const Spark *s = &gc->sparks[i];
        if (!s->active || !(s->life_sec > 0.0f))
            continue;
        draw_billboard(s->x, s->y, s->z, PLATFORM_SPARK_SIZE,
                       visual_color(VISUAL_ROLE_FIRE_AMBER), 255u);
    }
}

/* Full textured 3D scene (contract §4 steps 4-7). `menu` draws the dedicated
 * campfire diorama only (no session entities; D16). */
static void draw_textured_scene(const ElephantState *es,
                                const GoldfishContext *gc, bool menu,
                                f32 light_intensity) {
    s_bound_3d = PLATFORM_TEX_COUNT;

    /* Opaque geometry. */
    draw_ground();
    draw_campfire_stones();
    draw_campfire_logs();
    draw_decor_opaque();
    if (!menu) {
        draw_props(es);
        draw_player(gc);
        draw_enemies(es);
    }

    /* Emissive/additive effects: unlit, depth-write off, TEX_GLOW bound.
     * Reset the object view to identity: billboards carry world-space
     * vertices and must not inherit the last box's modelview. */
    scene_lighting_off();
    begin_additive_pass();
    GRRLIB_ObjectView(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                      1.0f, 1.0f, 1.0f);
    scene_bind(PLATFORM_TEX_GLOW);
    draw_campfire_flames(light_intensity);
    draw_campfire_embers(light_intensity);
    draw_campfire_glow(light_intensity);
    draw_decor_glows();
    if (!menu) {
        draw_player_lamp_glow(gc);
        draw_enemy_eyes(es, gc);
        draw_sparks(gc);
    }
}

/* ---------------------------------------------------------------------- */
/* Flat-colour fallback scene (texture/UI path unavailable, contract §8).  */

static void flat_box(f32 x, f32 y, f32 z, f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                     u32 color) {
    GRRLIB_ObjectView(x, y, z, 0.0f, yaw_deg, 0.0f, sx, sy, sz);
    GRRLIB_DrawCube(1.0f, true, color);
}

static void draw_flat_scene(const ElephantState *es,
                            const GoldfishContext *gc, bool menu) {
    const u32 foliage = visual_mix_rgba(
        visual_color(VISUAL_ROLE_GROUND_SHADOW),
        visual_color(VISUAL_ROLE_FIRELIT_GROUND), 80u);
    u32 i;

    /* Ground: M6 tessellated panel rotated flat. */
    GRRLIB_ObjectView(0.0f, 0.0f, 0.0f, -90.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
    GRRLIB_DrawTessPanel(PLATFORM_GROUND_HALF_EXTENT * 2.0f, 1.0f,
                         PLATFORM_GROUND_HALF_EXTENT * 2.0f, 1.0f, true,
                         visual_mix_rgba(
                             visual_color(VISUAL_ROLE_AMBIENT_NIGHT),
                             visual_color(VISUAL_ROLE_FIRELIT_GROUND), 72u));

    /* Campfire: flat stone ring, crossed logs, one warm flame block. */
    for (i = 0u; i < CAMPFIRE_STONE_COUNT; i++) {
        const u32 step = (u32)(4294967296ULL / (u64)CAMPFIRE_STONE_COUNT);
        f32 x, z;
        polar_xz(i * step, CAMPFIRE_STONE_RADIUS, &x, &z);
        flat_box(x, 0.17f, z, 0.0f, 0.34f, 0.34f, 0.30f,
                 visual_color(VISUAL_ROLE_STONE));
    }
    for (i = 0u; i < CAMPFIRE_LOG_COUNT; i++) {
        flat_box(0.0f, CAMPFIRE_LOG_Y, 0.0f, (f32)i * 45.0f,
                 CAMPFIRE_LOG_LEN, CAMPFIRE_LOG_THICK, CAMPFIRE_LOG_THICK,
                 visual_color(VISUAL_ROLE_WOOD));
    }
    flat_box(0.0f, 0.78f, 0.0f, 0.0f, 0.55f, 0.90f, 0.55f,
             visual_color(VISUAL_ROLE_FIRE_ORANGE));

    /* Deterministic decor as one/two flat palette blocks per instance. */
    for (i = 0u; i < s_v.decor_count; i++) {
        const DecorInstance *d = &s_v.decor[i];
        const f32 x = d->x;
        const f32 z = d->z;
        const f32 s = d->scale;
        const f32 yaw = d->yaw_deg;

        if (!d->active)
            continue;
        switch (d->kind) {
        case DECOR_PINE:
            flat_box(x, 0.45f * s, z, yaw, 0.30f * s, 0.90f * s, 0.30f * s,
                     visual_color(VISUAL_ROLE_WOOD_DARK));
            flat_box(x, 1.35f * s, z, yaw, 0.90f * s, 1.40f * s, 0.90f * s,
                     foliage);
            break;
        case DECOR_BUSH:
            flat_box(x, 0.25f * s, z, yaw, 0.70f * s, 0.50f * s, 0.70f * s,
                     foliage);
            break;
        case DECOR_ROCK:
            flat_box(x, 0.24f * s, z, yaw, 0.64f * s, 0.48f * s, 0.54f * s,
                     visual_color(VISUAL_ROLE_STONE));
            break;
        case DECOR_GRASS:
            flat_box(x, 0.19f * s, z, yaw, 0.40f * s, 0.38f * s, 0.10f * s,
                     foliage);
            break;
        case DECOR_MUSHROOM:
            flat_box(x, 0.20f * s, z, yaw, 0.20f * s, 0.40f * s, 0.20f * s,
                     visual_color(VISUAL_ROLE_WOOD));
            flat_box(x, 0.42f * s, z, yaw, 0.44f * s, 0.18f * s, 0.44f * s,
                     visual_color(VISUAL_ROLE_FIRE_ORANGE));
            break;
        case DECOR_LANTERN:
            flat_box(x, 0.65f * s, z, yaw, 0.16f * s, 1.30f * s, 0.16f * s,
                     visual_color(VISUAL_ROLE_WOOD_DARK));
            flat_box(x, 1.45f * s, z, yaw, 0.34f * s, 0.30f * s, 0.34f * s,
                     visual_color(VISUAL_ROLE_FIRE_AMBER));
            break;
        default:
            break;
        }
    }

    if (menu)
        return;

    /* Props, player, enemies and sparks: flat palette silhouettes. */
    for (i = 0u; i < (u32)MAX_PROPS; i++) {
        const StaticProp *p = &es->static_props[i];
        if (!p->active)
            continue;
        if (p->kind == 1u) {
            flat_box(p->x, PLATFORM_PROP_LOG_SIZE * 0.35f, p->z, 0.0f,
                     PLATFORM_PROP_LOG_SIZE * 1.15f,
                     PLATFORM_PROP_LOG_SIZE * 0.45f, PLATFORM_PROP_LOG_SIZE,
                     visual_color(VISUAL_ROLE_WOOD_DARK));
        } else {
            flat_box(p->x, PLATFORM_PROP_BRANCH_SIZE * 0.35f, p->z, 0.0f,
                     PLATFORM_PROP_BRANCH_SIZE * 1.2f,
                     PLATFORM_PROP_BRANCH_SIZE * 0.45f, PLATFORM_PROP_BRANCH_SIZE,
                     visual_color(VISUAL_ROLE_WOOD));
        }
    }
    flat_box(gc->player.pos_x, PLATFORM_PLAYER_Y, gc->player.pos_z,
             gc->player.yaw * RAD_TO_DEG, PLATFORM_PLAYER_CUBE_SIZE,
             PLATFORM_PLAYER_CUBE_SIZE, PLATFORM_PLAYER_CUBE_SIZE,
             visual_color(VISUAL_ROLE_PLAYER));
    {
        u32 count = es->enemy_count;
        if (count > (u32)MAX_ENEMIES)
            count = (u32)MAX_ENEMIES;
        for (i = 0u; i < count; i++) {
            const Enemy *e = &es->enemies[i];
            if (!e->alive)
                continue;
            flat_box(e->x, PLATFORM_ENEMY_BODY_Y, e->z, 0.0f,
                     PLATFORM_ENEMY_BODY_SIZE, PLATFORM_ENEMY_BODY_SIZE,
                     PLATFORM_ENEMY_BODY_SIZE,
                     visual_color(VISUAL_ROLE_ENEMY_BODY));
            flat_box(e->x, PLATFORM_ENEMY_HEAD_Y, e->z, 0.0f,
                     PLATFORM_ENEMY_HEAD_SIZE, PLATFORM_ENEMY_HEAD_SIZE,
                     PLATFORM_ENEMY_HEAD_SIZE,
                     visual_color(VISUAL_ROLE_ENEMY_BODY));
        }
    }
    for (i = 0u; i < (u32)MAX_PARTICLES; i++) {
        const Spark *s = &gc->sparks[i];
        if (!s->active || !(s->life_sec > 0.0f))
            continue;
        flat_box(s->x, s->y, s->z, 0.0f, PLATFORM_SPARK_SIZE, PLATFORM_SPARK_SIZE,
                 PLATFORM_SPARK_SIZE, visual_color(VISUAL_ROLE_FIRE_AMBER));
    }
}

/* ---------------------------------------------------------------------- */
/* Pixel UI overlays (contract §3/§5, data-model §8).                      */

#define COMPASS_NEAR_RADIUS  8.0f
#define COMPASS_FAR_RADIUS   18.0f
#define UI_RIGHT_X           624 /* 640 - 16 px right margin */
#define MENU_SUBTITLE_Y      132
#define UI_ROW_H             28

/* Fallback fuel bar fill (M6 palette, used only on the primitive path). */
#define HUD_BAR_FILL 0xF2E6C8FFu

static void ui_text_centered(int cx, int y, const char *text, u32 scale,
                             u32 color) {
    const u32 w = platform_ui_text_width(text, scale);
    platform_ui_text(cx - (int)(w / 2u), y, text, scale, color);
}

/* Food-service? no: shared row panel for pause/game-over items. */
static void ui_item_row(int x, int y, int w, bool selected, const char *label) {
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const u32 panel = visual_color(VISUAL_ROLE_UI_PANEL);
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);

    platform_ui_panel(x, y, w, UI_ROW_H, panel, selected ? accent : track);
    if (selected)
        platform_ui_panel(x, y, 4, UI_ROW_H, accent, accent);
    ui_text_centered(x + w / 2, y + 7, label, 2u, selected ? accent : cream);
}

/* PLAYING HUD: fuel bar top-center, timer/best top-right, carried
 * bottom-left, compass bottom-center when far from the fire. */
static void draw_ui_hud(const ElephantState *es, const GoldfishContext *gc) {
    HudSnapshot snap;
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const u32 amber = visual_color(VISUAL_ROLE_FIRE_AMBER);
    VisualCompass compass;
    f32 bar_t = 0.0f;
    u32 w;
    int x;

    hud_snapshot_build_gc(es, gc, &snap);

    if (es->balance.campfire_light_intensity_max > 0.0f) {
        bar_t = gc->campfire_light.intensity /
                es->balance.campfire_light_intensity_max;
    }
    platform_ui_bar(PLATFORM_HUD_FUEL_BAR_X, PLATFORM_HUD_FUEL_BAR_Y,
                    PLATFORM_HUD_BAR_W, PLATFORM_HUD_FUEL_BAR_H, bar_t,
                    track, amber);

    w = platform_ui_text_width(snap.fuel_text, 1u);
    x = PLATFORM_HUD_FUEL_BAR_X + (PLATFORM_HUD_BAR_W - (int)w) / 2;
    platform_ui_text(x, 4, snap.fuel_text, 1u, cream);

    w = platform_ui_text_width(snap.timer_text, 1u);
    platform_ui_text(UI_RIGHT_X - (int)w, 16, snap.timer_text, 1u, cream);

    w = platform_ui_text_width(snap.best_text, 1u);
    platform_ui_text(UI_RIGHT_X - (int)w, 30, snap.best_text, 1u, cream);

    platform_ui_text(16, 448, snap.carried_text, 1u, cream);

    compass = visual_compass(gc->player.pos_x, gc->player.pos_z,
                             0.0f, 0.0f,
                             COMPASS_NEAR_RADIUS, COMPASS_FAR_RADIUS);
    platform_ui_compass(PLATFORM_COMPASS_CX, PLATFORM_COMPASS_CY,
                        PLATFORM_COMPASS_SIZE, compass);
}

/* MODE_SELECT overlay: title, subtitle, three mode cards, highlight, bests. */
static void draw_ui_menu(const ElephantState *es, const GoldfishContext *gc) {
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const u32 panel = visual_color(VISUAL_ROLE_UI_PANEL);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const u32 muted = PLATFORM_OVERLAY_MUTED_COLOR;
    const u32 mode_sel = gc->flow.mode_index;
    u32 m;

    platform_ui_panel(PLATFORM_MENU_PANEL_X, PLATFORM_MENU_PANEL_Y,
                      PLATFORM_MENU_PANEL_W, PLATFORM_MENU_PANEL_H,
                      panel, track);
    ui_text_centered(PLATFORM_SCREEN_W / 2, PLATFORM_MENU_TITLE_Y,
                     "NIGHT FIRE", MENU_TITLE_SCALE, cream);
    ui_text_centered(PLATFORM_SCREEN_W / 2, MENU_SUBTITLE_Y,
                     "SELECT MODE", 1u, muted);

    for (m = 0u; m < (u32)GAME_MODE_COUNT; m++) {
        const GameModeInfo *info = game_mode_info((GameMode)m);
        const bool sel = (mode_sel == m);
        const int cx = PLATFORM_MENU_CARD_X;
        const int cy = PLATFORM_MENU_CARD_Y0 + (int)m * PLATFORM_MENU_CARD_STEP;
        char best[HUD_TEXT_BEST];

        hud_format_best(es->best_times[m], best, HUD_TEXT_BEST);
        platform_ui_panel(cx, cy, PLATFORM_MENU_CARD_W, PLATFORM_MENU_CARD_H,
                          panel, sel ? accent : track);
        if (sel) {
            platform_ui_panel(cx, cy, 6, PLATFORM_MENU_CARD_H, accent, accent);
        }
        platform_ui_text(cx + 24, cy + 10, info->name, 2u,
                         sel ? accent : cream);
        platform_ui_text(cx + 24, cy + 34, info->description, 1u, muted);
        platform_ui_text(cx + 24, cy + 52, best, 1u, cream);
    }

    ui_text_centered(PLATFORM_SCREEN_W / 2, (int)MENU_HINT_Y,
                     "D-Pad: Select   A: Start", 1u, muted);
}

/* PAUSED overlay: dim + panel + four items with highlight. */
static void draw_ui_pause(const GoldfishContext *gc) {
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 panel = visual_color(VISUAL_ROLE_UI_PANEL);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const int row_x = PLATFORM_PAUSE_PANEL_X + 20;
    const int row_w = PLATFORM_PAUSE_PANEL_W - 40;
    u32 i;

    platform_ui_panel(0, 0, PLATFORM_SCREEN_W, PLATFORM_SCREEN_H,
                      PLATFORM_OVERLAY_DIM_COLOR, PLATFORM_OVERLAY_DIM_COLOR);
    platform_ui_panel(PLATFORM_PAUSE_PANEL_X, PLATFORM_PAUSE_PANEL_Y,
                      PLATFORM_PAUSE_PANEL_W, PLATFORM_PAUSE_PANEL_H,
                      panel, track);
    ui_text_centered(PLATFORM_SCREEN_W / 2, (int)PAUSE_TITLE_Y,
                     "PAUSED", 3u, cream);

    for (i = 0u; i < GAME_PAUSE_ITEM_COUNT; i++) {
        const int y = (int)PAUSE_ITEM_Y0 + (int)i * (int)PAUSE_ITEM_GAP;
        const bool sel = (gc->flow.pause_index == i);
        ui_item_row(row_x, y - 4, row_w, sel, game_flow_pause_item_label(i));
    }
}

/* GAME_OVER overlay: dim + panel + final time/mode/best + NEW RECORD + items. */
static void draw_ui_game_over(const ElephantState *es,
                              const GoldfishContext *gc) {
    HudSnapshot snap;
    const GameModeInfo *info = game_mode_info(es->mode);
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const u32 panel = visual_color(VISUAL_ROLE_UI_PANEL);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const u32 muted = PLATFORM_OVERLAY_MUTED_COLOR;
    const int label_x = PLATFORM_GAMEOVER_PANEL_X + 24;
    const int value_x = PLATFORM_GAMEOVER_PANEL_X + 150;
    const int row_x = PLATFORM_GAMEOVER_PANEL_X + 20;
    const int row_w = PLATFORM_GAMEOVER_PANEL_W - 40;
    u32 i;

    hud_snapshot_build_gc(es, gc, &snap);

    platform_ui_panel(0, 0, PLATFORM_SCREEN_W, PLATFORM_SCREEN_H,
                      PLATFORM_OVERLAY_DIM_COLOR, PLATFORM_OVERLAY_DIM_COLOR);
    platform_ui_panel(PLATFORM_GAMEOVER_PANEL_X, PLATFORM_GAMEOVER_PANEL_Y,
                      PLATFORM_GAMEOVER_PANEL_W, PLATFORM_GAMEOVER_PANEL_H,
                      panel, track);
    ui_text_centered(PLATFORM_SCREEN_W / 2, (int)OVER_TITLE_Y,
                     "GAME OVER", 3u, cream);

    platform_ui_text(label_x, (int)OVER_TIME_Y + 4, "TIME", 1u, muted);
    platform_ui_text(value_x, (int)OVER_TIME_Y - 2, snap.timer_text, 2u, cream);
    platform_ui_text(label_x, (int)OVER_MODE_Y + 4, "MODE", 1u, muted);
    platform_ui_text(value_x, (int)OVER_MODE_Y - 2, info->name, 2u, cream);
    platform_ui_text(label_x, (int)OVER_BEST_Y, snap.best_text, 1u, cream);

    if (gc->flow.new_record != 0u) {
        ui_text_centered(PLATFORM_SCREEN_W / 2, (int)OVER_RECORD_Y,
                         "NEW RECORD!", 2u, accent);
    }

    for (i = 0u; i < GAME_GAMEOVER_ITEM_COUNT; i++) {
        const int y = (int)OVER_ITEM_Y0 + (int)i * (int)OVER_ITEM_GAP;
        const bool sel = (gc->flow.gameover_index == i);
        ui_item_row(row_x, y - 4, row_w, sel,
                    game_flow_gameover_item_label(i));
    }
}

static void draw_ui_overlay(const ElephantState *es,
                            const GoldfishContext *gc, u32 screen) {
    if (screen == (u32)GAME_SCREEN_PLAYING) {
        draw_ui_hud(es, gc);
    } else if (screen == (u32)GAME_SCREEN_PAUSED) {
        draw_ui_pause(gc);
    } else if (screen == (u32)GAME_SCREEN_GAME_OVER) {
        draw_ui_game_over(es, gc);
    } else {
        draw_ui_menu(es, gc);
    }
}

/* ---------------------------------------------------------------------- */
/* Primitive fallback overlay path (texture/UI atlas unavailable, §8).     */

/* Solid axis-aligned rectangle in the current 2D projection. Uses the
 * POS+CLR0 vertex format installed by begin_2d_fallback(). */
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

/* Own POS + CLR0-only 2D format for the flat fallback: never mixes the pixel
 * UI's TEX0 format in one GX_Begin pass (contract §8). */
static void begin_2d_fallback(void) {
    GRRLIB_2dMode();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_NONE);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
}

static void draw_fallback_frame(f32 x, f32 y, f32 w, f32 h, u32 color,
                                f32 t) {
    draw_rect_2d(x, y, w, t, color);
    draw_rect_2d(x, y + h - t, w, t, color);
    draw_rect_2d(x, y + t, t, h - 2.0f * t, color);
    draw_rect_2d(x + w - t, y + t, t, h - 2.0f * t, color);
}

/* Fallback HUD: primitive fuel-proportion bar at the M6 HUD origin. */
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

static void draw_fallback_menu(const GoldfishContext *gc) {
    const u32 panel = visual_color(VISUAL_ROLE_UI_PANEL);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    u32 i;

    draw_rect_2d((f32)PLATFORM_MENU_PANEL_X, (f32)PLATFORM_MENU_PANEL_Y,
                 (f32)PLATFORM_MENU_PANEL_W, (f32)PLATFORM_MENU_PANEL_H,
                 panel);
    for (i = 0u; i < (u32)GAME_MODE_COUNT; i++) {
        const bool sel = (gc->flow.mode_index == i);
        const f32 x = (f32)PLATFORM_MENU_CARD_X;
        const f32 y = (f32)(PLATFORM_MENU_CARD_Y0 +
                            (int)i * PLATFORM_MENU_CARD_STEP);
        const f32 w = (f32)PLATFORM_MENU_CARD_W;
        const f32 h = (f32)PLATFORM_MENU_CARD_H;
        draw_rect_2d(x, y, w, h, track);
        if (sel)
            draw_fallback_frame(x, y, w, h, accent, 3.0f);
    }
}

static void draw_fallback_pause(const GoldfishContext *gc) {
    const u32 panel = visual_color(VISUAL_ROLE_UI_PANEL);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const int row_x = PLATFORM_PAUSE_PANEL_X + 20;
    const int row_w = PLATFORM_PAUSE_PANEL_W - 40;
    u32 i;

    draw_rect_2d(0.0f, 0.0f, (f32)PLATFORM_SCREEN_W,
                 (f32)PLATFORM_SCREEN_H, PLATFORM_OVERLAY_DIM_COLOR);
    draw_rect_2d((f32)PLATFORM_PAUSE_PANEL_X, (f32)PLATFORM_PAUSE_PANEL_Y,
                 (f32)PLATFORM_PAUSE_PANEL_W, (f32)PLATFORM_PAUSE_PANEL_H,
                 panel);
    for (i = 0u; i < GAME_PAUSE_ITEM_COUNT; i++) {
        const f32 y = (f32)PAUSE_ITEM_Y0 + (f32)i * PAUSE_ITEM_GAP - 4.0f;
        const bool sel = (gc->flow.pause_index == i);
        draw_rect_2d((f32)row_x, y, (f32)row_w, (f32)UI_ROW_H, track);
        if (sel)
            draw_fallback_frame((f32)row_x, y, (f32)row_w, (f32)UI_ROW_H,
                                accent, 2.0f);
    }
}

static void draw_fallback_game_over(const GoldfishContext *gc) {
    const u32 panel = visual_color(VISUAL_ROLE_UI_PANEL);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const int row_x = PLATFORM_GAMEOVER_PANEL_X + 20;
    const int row_w = PLATFORM_GAMEOVER_PANEL_W - 40;
    u32 i;

    draw_rect_2d(0.0f, 0.0f, (f32)PLATFORM_SCREEN_W,
                 (f32)PLATFORM_SCREEN_H, PLATFORM_OVERLAY_DIM_COLOR);
    draw_rect_2d((f32)PLATFORM_GAMEOVER_PANEL_X,
                 (f32)PLATFORM_GAMEOVER_PANEL_Y,
                 (f32)PLATFORM_GAMEOVER_PANEL_W,
                 (f32)PLATFORM_GAMEOVER_PANEL_H, panel);
    if (gc->flow.new_record != 0u) {
        draw_rect_2d((f32)(PLATFORM_GAMEOVER_PANEL_X + 60),
                     (f32)OVER_RECORD_Y, 220.0f, 14.0f, accent);
    }
    for (i = 0u; i < GAME_GAMEOVER_ITEM_COUNT; i++) {
        const f32 y = (f32)OVER_ITEM_Y0 + (f32)i * OVER_ITEM_GAP - 4.0f;
        const bool sel = (gc->flow.gameover_index == i);
        draw_rect_2d((f32)row_x, y, (f32)row_w, (f32)UI_ROW_H, track);
        if (sel)
            draw_fallback_frame((f32)row_x, y, (f32)row_w, (f32)UI_ROW_H,
                                accent, 2.0f);
    }
}

static void draw_fallback_overlay(const ElephantState *es,
                                  const GoldfishContext *gc, u32 screen) {
    if (screen == (u32)GAME_SCREEN_PLAYING) {
        draw_hud_fallback_bar(es, gc);
    } else if (screen == (u32)GAME_SCREEN_PAUSED) {
        draw_fallback_pause(gc);
    } else if (screen == (u32)GAME_SCREEN_GAME_OVER) {
        draw_fallback_game_over(gc);
    } else {
        draw_fallback_menu(gc);
    }
}

#ifdef NF_DEBUG_INPUT
/* ---- Diagnostic overlay: raw libogc WPAD state (NF_DEBUG_INPUT builds) ----
 * Built with: make debug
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
        GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, y,
                                "WPAD: no data on chan 0",
                                NF_DBG_FONT_SIZE, NF_DBG_COLOR);
        return;
    }

    p = line;
    p = dbg_itoa(p, (s32)pad->err);
    *p++ = '/';
    p = dbg_itoa(p, (s32)WPAD_GetStatus());
    *p++ = '/';
    p = dbg_hex(p, pad->data_present);
    GRRLIB_PrintfSystemFont(PLATFORM_HUD_X, y, line, NF_DBG_FONT_SIZE,
                            NF_DBG_COLOR);
    y += NF_DBG_LINE_H;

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

/* ---------------------------------------------------------------------- */
/* Frame orchestration (contract §4, §5). Read-only w.r.t. EGM and s_v.    */

void platform_render_frame(const ElephantState *es, const GoldfishContext *gc) {
    u32 screen;
    bool menu;
    f32 light_radius;
    f32 light_intensity;

    if (es == NULL || gc == NULL)
        return;

    screen = gc->flow.screen;
    menu = (screen == (u32)GAME_SCREEN_MODE_SELECT);

    /* The menu diorama is lit from the mode-balance maxima: gc->campfire_light
     * is zero at boot and stale after Change Mode (only derived in PLAYING).
     * Gameplay screens use the authoritative core-derived values. */
    if (menu) {
        light_radius = es->balance.campfire_light_radius_max;
        light_intensity = es->balance.campfire_light_intensity_max;
    } else {
        light_radius = gc->campfire_light.radius;
        light_intensity = gc->campfire_light.intensity;
    }

    /* Billboard basis from the tick-updated camera pose (derived cache). */
    camera_basis_refresh();

    /* ---- 3D pass (contract §4 steps 1-7) -------------------------------- */
    GRRLIB_Camera3dSettings(s_v.cam_x, s_v.cam_y, s_v.cam_z,
                            0.0f, 1.0f, 0.0f,
                            s_v.look_x, s_v.look_y, s_v.look_z);
    GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, true);
    if (s_v.textures_ok)
        install_3d_format();
    scene_fog_enable();
    scene_lighting(light_radius, light_intensity, !menu,
                   gc->player.pos_x, gc->player.pos_z, gc->player.yaw);
    begin_opaque_pass();
    if (s_v.textures_ok) {
        draw_textured_scene(es, gc, menu, light_intensity);
    } else {
        draw_flat_scene(es, gc, menu);
    }
    scene_fog_disable();

    /* ---- 2D overlay pass (contract §4 step 8, §5) ------------------------ */
    if (s_v.textures_ok && s_v.ui_ok) {
        platform_ui_begin();
        platform_ui_vignette();
        draw_ui_overlay(es, gc, screen);
        platform_ui_end();
    } else {
        begin_2d_fallback();
        draw_fallback_overlay(es, gc, screen);
    }

#ifdef NF_DEBUG_INPUT
    /* Debug overlay uses GRRLIB's system font: restore the classic 2D state
     * (POS+CLR0, PASSCLR) exactly as M6 did. Shipping builds compile this
     * out; the pixel UI path never uses the system font. */
    GRRLIB_2dMode();
    dbg_draw_wpad();
#endif
}

/* ---------------------------------------------------------------------- */