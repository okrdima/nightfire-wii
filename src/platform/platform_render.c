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
#include "platform_models.h"
#ifdef NF_CAPTURE_M9
#include "platform_capture.h"
#endif
#include "platform_textures.h"
#include "platform_ui.h"
#include "sim.h"
#include "visual_motion.h"
#include "visual_theme.h"
#include "wood_gathering.h"

#ifdef NF_DEBUG_INPUT
#include <wiiuse/wpad.h>
#endif

/* M6 fallback HUD constants (contract §8) — kept for the font/texture
 * unavailable path. */
#define HUD_MARGIN 24.0f
#define HUD_BAR_W 240.0f
#define HUD_BAR_H 12.0f
#define HUD_BAR_BG 0x1A1A1AFFu

/* Menu/overlay geometry not covered by platform_render.h (M9 contract §2.3). */
#define MENU_TITLE_SCALE 4u
#define MENU_HINT_Y 436.0f
#define PAUSE_TITLE_Y 136.0f
#define PAUSE_MODE_Y 168.0f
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

    /* M8 presentation-only walk tracking (never persisted). */
    f32 walk_phase;             /* accumulated step phase (radians) */
    f32 last_player_x;
    f32 last_player_z;
    bool walk_valid;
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
#ifdef NF_FORCE_FALLBACK
    /* M9 diagnostic (contract §8): deterministically exercise the existing
     * primitive fallback path without touching save/audio/simulation or the
     * shipping build (macro compiled out of `make all`). */
    s_v.textures_ok = false;
    s_v.ui_ok = false;
    return false;
#else
    s_v.textures_ok = platform_textures_init();
    s_v.ui_ok = platform_ui_init();
    return s_v.textures_ok && s_v.ui_ok;
#endif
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

/* M8 presentation-only walk phase accumulation: phase += distance * rate. */
#define WALK_PHASE_PER_UNIT 4.2f
#define WALK_PHASE_TWO_PI   6.28318530717958647692f
#define WALK_MAX_DELTA      2.0f /* reject teleport-sized position jumps */

/* Camera model (research D11, contract §5; M9 lower/closer framing). */
#define CAMERA_ORBIT_RADIUS 10.2f
#define CAMERA_ORBIT_HEIGHT 4.7f
#define CAMERA_ORBIT_LOOK_Y 1.35f
#define CAMERA_ORBIT_STEP   3579139u /* ~2^32/1200: one orbit per 20 s @ 60 Hz */
#define CAMERA_SMOOTH_Q8    31u      /* ~12% per tick soft chase */
/* Menu orbit pans the look target 6.0 world units to the camera's left so the
 * campfire diorama sits in the right margin beside the mode cards (never
 * hidden behind the opaque panel); offset rotates with the orbit. */
#define CAMERA_MENU_LOOK_SHIFT 6.0f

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
        /* Camera-right basis at the orbit point is (oz, -ox)/radius;
         * shift the look target to camera-left so the fire stays on the
         * right side of the frame. */
        s_v.look_x = -(oz / CAMERA_ORBIT_RADIUS) * CAMERA_MENU_LOOK_SHIFT;
        s_v.look_y = CAMERA_ORBIT_LOOK_Y;
        s_v.look_z = (ox / CAMERA_ORBIT_RADIUS) * CAMERA_MENU_LOOK_SHIFT;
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

#ifdef NF_CAPTURE_SHOWCASE
/* Presentation-only turnaround camera windows (compiled out of shipping and
 * standard capture builds). Windows use the presentation anim_tick clock:
 *   hero  [150,210) front, [210,270) 3/4, [270,330) side, [330,390) back
 *   enemy [420,450) front, [450,480) 3/4, [480,510) side, [510,540) back
 * Only s_v camera/look fields are written; EGM state is strictly read-only. */
#define SHOWCASE_HERO_START  150u
#define SHOWCASE_HERO_POSE   60u
#define SHOWCASE_ENEMY_START 420u
#define SHOWCASE_ENEMY_POSE  30u
#define SHOWCASE_HERO_RADIUS 3.4f
#define SHOWCASE_HERO_HEIGHT 1.40f
#define SHOWCASE_HERO_LOOK_Y 0.92f
#define SHOWCASE_ENEMY_RADIUS 3.4f
#define SHOWCASE_ENEMY_HEIGHT 1.35f
#define SHOWCASE_ENEMY_LOOK_Y 0.95f
/* Campfire close-up: continuous presentation-only orbit around (0,0,0) over
 * ticks [540,600) (one revolution per 60 ticks, four 15-tick quadrants). */
#define SHOWCASE_CAMPFIRE_START  540u
#define SHOWCASE_CAMPFIRE_SPAN   60u
#define SHOWCASE_CAMPFIRE_RADIUS 3.8f
#define SHOWCASE_CAMPFIRE_HEIGHT 2.05f
#define SHOWCASE_CAMPFIRE_LOOK_Y 0.82f
/* M9 wider campfire/forest framing window after the campfire close-up. */
#define SHOWCASE_FOREST_START    600u
#define SHOWCASE_FOREST_SPAN     90u
#define SHOWCASE_FOREST_RADIUS   7.8f
#define SHOWCASE_FOREST_HEIGHT   3.4f
#define SHOWCASE_FOREST_LOOK_Y   1.2f

static bool showcase_pose_angle(u32 tick, u32 start, u32 span, f32 *out_angle) {
    if (tick < start)
        return false;
    const u32 idx = (tick - start) / span;
    if (idx >= 4u)
        return false;
    /* 0 = front, 1 = 3/4, 2 = side, 3 = back. */
    static const f32 angles[4] = { 0.0f, 0.78539816f, 1.57079633f, 3.14159265f };
    *out_angle = angles[idx];
    return true;
}

static void showcase_camera_override(const ElephantState *es,
                                    const GoldfishContext *gc, u32 screen) {
    if (screen != (u32)GAME_SCREEN_PLAYING)
        return;

    if (s_v.anim_tick >= SHOWCASE_CAMPFIRE_START &&
        s_v.anim_tick < SHOWCASE_CAMPFIRE_START + SHOWCASE_CAMPFIRE_SPAN) {
        const f32 t = (f32)(s_v.anim_tick - SHOWCASE_CAMPFIRE_START) /
                      (f32)SHOWCASE_CAMPFIRE_SPAN;
        const f32 a = t * 6.28318530717958647692f;
        s_v.cam_x = SHOWCASE_CAMPFIRE_RADIUS * cosf(a);
        s_v.cam_y = SHOWCASE_CAMPFIRE_HEIGHT;
        s_v.cam_z = SHOWCASE_CAMPFIRE_RADIUS * sinf(a);
        s_v.look_x = 0.0f;
        s_v.look_y = SHOWCASE_CAMPFIRE_LOOK_Y;
        s_v.look_z = 0.0f;
        s_v.cam_initialized = true;
        return;
    }

    if (s_v.anim_tick >= SHOWCASE_FOREST_START &&
        s_v.anim_tick < SHOWCASE_FOREST_START + SHOWCASE_FOREST_SPAN) {
        const f32 t = (f32)(s_v.anim_tick - SHOWCASE_FOREST_START) /
                      (f32)SHOWCASE_FOREST_SPAN;
        const f32 a = t * 6.28318530717958647692f;
        s_v.cam_x = SHOWCASE_FOREST_RADIUS * cosf(a);
        s_v.cam_y = SHOWCASE_FOREST_HEIGHT;
        s_v.cam_z = SHOWCASE_FOREST_RADIUS * sinf(a);
        s_v.look_x = 0.0f;
        s_v.look_y = SHOWCASE_FOREST_LOOK_Y;
        s_v.look_z = 0.0f;
        s_v.cam_initialized = true;
        return;
    }

    f32 angle;
    f32 cx, cz, fx, fz, rx, rz, radius, height, look_y;
    if (showcase_pose_angle(s_v.anim_tick, SHOWCASE_HERO_START,
                            SHOWCASE_HERO_POSE, &angle)) {
        const f32 yaw = gc->player.yaw;
        cx = gc->player.pos_x;
        cz = gc->player.pos_z;
        fx = sinf(yaw);
        fz = cosf(yaw);
        rx = cosf(yaw);
        rz = -sinf(yaw);
        radius = SHOWCASE_HERO_RADIUS;
        height = SHOWCASE_HERO_HEIGHT;
        look_y = SHOWCASE_HERO_LOOK_Y;
    } else if (showcase_pose_angle(s_v.anim_tick, SHOWCASE_ENEMY_START,
                                   SHOWCASE_ENEMY_POSE, &angle)) {
        /* First alive enemy slot on the capture timeline. Slot indices are
         * stable; if none is alive the normal chase camera is kept. */
        u32 count = es->enemy_count;
        if (count > (u32)MAX_ENEMIES)
            count = (u32)MAX_ENEMIES;
        const Enemy *target = NULL;
        for (u32 i = 0u; i < count; i++) {
            if (es->enemies[i].alive) {
                target = &es->enemies[i];
                break;
            }
        }
        if (target == NULL)
            return;
        f32 dx = gc->player.pos_x - target->x;
        f32 dz = gc->player.pos_z - target->z;
        const f32 d2 = dx * dx + dz * dz;
        if (d2 < 1e-8f) {
            dx = 0.0f;
            dz = 1.0f;
        } else {
            const f32 inv = 1.0f / sqrtf(d2);
            dx *= inv;
            dz *= inv;
        }
        /* Same player-facing direction as the golem model's body yaw. */
        fx = dx;
        fz = dz;
        rx = fz;
        rz = -dx;
        cx = target->x;
        cz = target->z;
        radius = SHOWCASE_ENEMY_RADIUS;
        height = SHOWCASE_ENEMY_HEIGHT;
        look_y = SHOWCASE_ENEMY_LOOK_Y;
    } else {
        return;
    }
    const f32 ca = cosf(angle);
    const f32 sa = sinf(angle);
    s_v.cam_x = cx + (fx * ca + rx * sa) * radius;
    s_v.cam_y = height;
    s_v.cam_z = cz + (fz * ca + rz * sa) * radius;
    s_v.look_x = cx;
    s_v.look_y = look_y;
    s_v.look_z = cz;
    s_v.cam_initialized = true;
}
#endif /* NF_CAPTURE_SHOWCASE */

#ifdef NF_CAPTURE_M9
/* Diagnostic M9 bundle close-up camera (compiled out of shipping/standard
 * capture). Read-only presentation override during the stable carried-bundle
 * windows; hero faces -Z on the capture timeline, so the camera sits behind
 * and to the world +X side to frame the back-left stick cluster clearly. */
static bool m9_closeup_playing_tick(u64 t) {
    return (t >= M9_CLOSEUP_0_PLAY_START && t < M9_CLOSEUP_0_PLAY_END) ||
           (t >= M9_CLOSEUP_1_PLAY_START && t < M9_CLOSEUP_1_PLAY_END) ||
           (t >= M9_CLOSEUP_2_PLAY_START && t < M9_CLOSEUP_2_PLAY_END) ||
           (t >= M9_CLOSEUP_3_PLAY_START && t < M9_CLOSEUP_3_PLAY_END);
}

static bool m9_s3_theft_closeup_tick(u64 t) {
    return (t >= M9_S3_CLOSEUP_THEFT_PLAY_START &&
            t < M9_S3_CLOSEUP_THEFT_PLAY_END);
}

static u32 s_m9_play_sessions = 0u;
static bool s_m9_was_playing = false;

static void m9_camera_override(const GoldfishContext *gc, u32 screen) {
    if (screen != (u32)GAME_SCREEN_PLAYING) {
        s_m9_was_playing = false;
        return;
    }
    if (!s_m9_was_playing) {
        s_m9_was_playing = true;
        s_m9_play_sessions++;
    }
    /* Stage 2 close-ups only during the first Chill session (bundle 0/1/2/3);
     * Stage 3 theft close-up is scoped to the fourth session (Survival) so
     * later sessions keep the chase camera. */
    const u64 t = gc->telemetry.tick_index;
    if (!((s_m9_play_sessions == 1u && m9_closeup_playing_tick(t)) ||
          (s_m9_play_sessions == 4u && m9_s3_theft_closeup_tick(t))))
        return;
    const f32 px = gc->player.pos_x;
    const f32 pz = gc->player.pos_z;
    s_v.cam_x = px + 1.35f;
    s_v.cam_y = 1.90f;
    s_v.cam_z = pz + 2.45f;
    s_v.look_x = px + 0.08f;
    s_v.look_y = 1.05f;
    s_v.look_z = pz + 0.05f;
    s_v.cam_initialized = true;
}
#endif /* NF_CAPTURE_M9 */

void platform_render_tick(const ElephantState *es, const GoldfishContext *gc) {
    if (es == NULL || gc == NULL)
        return;
    const u32 screen = gc->flow.screen;

    /* Animation clock advances only while the diorama is alive: mode select
     * and playing. Paused and game over freeze the scene (D3). */
    if (screen == GAME_SCREEN_MODE_SELECT || screen == GAME_SCREEN_PLAYING) {
        s_v.anim_tick++;
    }

    /* M8 walk tracking: presentation-only phase from read-only player
     * position delta while PLAYING. Paused/game-over keep the phase frozen so
     * the hero pose and camera/smoke/embers freeze together; menu and new
     * sessions reset to a clean idle stride. */
    if (screen == (u32)GAME_SCREEN_PLAYING) {
        if (s_v.last_screen != (u32)GAME_SCREEN_PLAYING &&
            s_v.last_screen != (u32)GAME_SCREEN_PAUSED) {
            s_v.walk_phase = 0.0f;
            s_v.walk_valid = false;
        }
        if (s_v.walk_valid) {
            const f32 dx = gc->player.pos_x - s_v.last_player_x;
            const f32 dz = gc->player.pos_z - s_v.last_player_z;
            const f32 dist = sqrtf(dx * dx + dz * dz);
            if (dist > 0.0f && dist < WALK_MAX_DELTA) {
                s_v.walk_phase += dist * WALK_PHASE_PER_UNIT;
                while (s_v.walk_phase >= WALK_PHASE_TWO_PI)
                    s_v.walk_phase -= WALK_PHASE_TWO_PI;
            }
        }
        s_v.last_player_x = gc->player.pos_x;
        s_v.last_player_z = gc->player.pos_z;
        s_v.walk_valid = true;
    } else if (screen == (u32)GAME_SCREEN_MODE_SELECT) {
        s_v.walk_phase = 0.0f;
        s_v.walk_valid = false;
    }

    camera_update(gc, screen);
#ifdef NF_CAPTURE_SHOWCASE
    showcase_camera_override(es, gc, screen);
#endif
#ifdef NF_CAPTURE_M9
    m9_camera_override(gc, screen);
#endif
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

/* Opaque pass: 3dMode never touches blend and the previous frame's 2D UI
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

/* Smoke alpha pass: standard src-alpha / inv-src-alpha blend, depth test on,
 * depth write off, drawn after opaque and before additive. */
static void begin_smoke_pass(void) {
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_OR);
}

/* ---------------------------------------------------------------------- */
/* Scene draws (contract §4 steps 4-7; research D9, D10, D13, D14).        */

/* Atmosphere / hero campfire constants (presentation-only; M9 tuning). */
#define FOG_START_DIST        12.0f
#define FOG_END_DIST          38.0f
#define FOG_NEAR_Z            0.5f
#define FOG_FAR_Z             60.0f
/* Deep cool night fog matching the M9 0x05/0x08/0x12 clear colour. */
#define SCENE_FOG_COLOR       0x05080FFFu
#define SCENE_AMBIENT_Q8      190u  /* deeper cool ambient (190/256 AMBIENT) */
#define DIFFUSE_LIGHT         0xFFB066FFu /* warm orange-amber campfire */
#define CAMPFIRE_LIGHT_GAIN   0.90f       /* max channel 0.90 -> no white clip */
#define LIGHT_FLICKER_SALT    0x51A7F1E3u
#define LIGHT_FLICKER_MIN     0.90f       /* flicker multiplier [0.90, 1.00] */

/* Player lantern flashlamp (GX_LIGHT1, presentation only). Its brightness is
 * a fixed fraction of the campfire's derived intensity and is defensively
 * clamped below the campfire's flickered brightness every frame, so it can
 * never outshine GX_LIGHT0 (FR-011 source of truth remains read-only). */
#define PLATFORM_LAMP_RADIUS      6.5f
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
#define CAMPFIRE_LOG_COUNT    4u
#define CAMPFIRE_LOG_Y        0.22f
#define CAMPFIRE_LOG_LEN      1.15f
#define CAMPFIRE_LOG_THICK    0.26f
#define RAD_TO_DEG            57.2957795f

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
              rgba_to_gxcolor(SCENE_FOG_COLOR));
}

static void scene_fog_disable(void) {
    GX_SetFog(GX_FOG_NONE, 0.0f, 0.0f, FOG_NEAR_Z, FOG_FAR_Z,
              rgba_to_gxcolor(SCENE_FOG_COLOR));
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
    const f32 campfire_brightness = intensity * flicker * CAMPFIRE_LIGHT_GAIN;

    GRRLIB_SetLightAmbient(visual_scale_rgba(
        visual_color(VISUAL_ROLE_AMBIENT_NIGHT), SCENE_AMBIENT_Q8));
    GRRLIB_SetLightDiff(0u, (guVector){0.0f, 1.0f, 0.0f},
                        radius, campfire_brightness, DIFFUSE_LIGHT);

    if (player_lamp_on && intensity > 0.0f && radius > 0.0f) {
        f32 lx, ly, lz;
        platform_models_player_lamp_world(player_x, player_z, player_yaw,
                                          &lx, &ly, &lz);
        const f32 lf = visual_flicker01(s_v.anim_tick,
                                        PLAYER_LAMP_FLICKER_SALT);
        const f32 lamp_flicker =
            PLAYER_LAMP_FLICKER_MIN + (1.0f - PLAYER_LAMP_FLICKER_MIN) * lf;
        f32 lamp_brightness =
            intensity * PLAYER_LAMP_INTENSITY_FRAC * lamp_flicker;
        if (lamp_brightness >= campfire_brightness)
            lamp_brightness = campfire_brightness * 0.75f;
        const f32 lamp_radius =
            (radius < PLATFORM_LAMP_RADIUS) ? radius : PLATFORM_LAMP_RADIUS;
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

/* Active per-frame draw context; its one-entry bind cache is reset at the
 * start of each pass so it never trusts the previous frame's 2D end state. */
static PlatformDrawCtx *s_scene_ctx;

static void scene_bind(PlatformTexture tex) {
    if (s_scene_ctx != NULL)
        platform_mesh_bind(s_scene_ctx, tex);
}

static void draw_ground(void) {
    const f32 half = PLATFORM_GROUND_VISUAL_HALF_EXTENT;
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

/* Full textured 3D scene (contract §4 steps 4-7, §5 pass order). `menu`
 * draws the dedicated campfire diorama + forest backdrop only (no session
 * entities, D16). Opaque -> smoke alpha -> additive -> 2D UI. */
static void draw_textured_scene(PlatformDrawCtx *ctx,
                                const ElephantState *es,
                                const GoldfishContext *gc, bool menu,
                                f32 light_intensity) {
    s_scene_ctx = ctx;
    ctx->bound_tex = PLATFORM_TEX_COUNT;

    /* 1. Opaque pass: ground, campfire, decor, props, hero, enemies. */
    draw_ground();
    platform_models_campfire_opaque(ctx);
    platform_models_decor_opaque(ctx, s_v.decor, s_v.decor_count);
    if (!menu) {
        platform_models_props(ctx, es, gc);
        platform_models_hero_opaque(ctx, es, gc);
        platform_models_enemies_opaque(ctx, es);
    }

    /* 2. Smoke alpha pass: occluded by opaque geometry, min/source-alpha
     * blend, depth write off, unlit so smoke never glows orange. */
    scene_lighting_off();
    begin_smoke_pass();
    ctx->bound_tex = PLATFORM_TEX_COUNT;
    platform_models_campfire_smoke(ctx, light_intensity);

    /* 3. Additive pass: unlit, depth-write off, TEX_GLOW/TEX_FLAME bound by
     * the models module. Ambient/unlit vertex colours pass through. */
    begin_additive_pass();
    ctx->bound_tex = PLATFORM_TEX_COUNT;
    platform_models_campfire_additive(ctx, light_intensity);
    platform_models_decor_glows(ctx, s_v.decor, s_v.decor_count);
    if (!menu) {
        platform_models_prop_additive(ctx, es, gc);
        platform_models_hero_glow(ctx, gc);
        platform_models_enemy_eyes(ctx, es, gc);
        platform_models_sparks(ctx, gc);
    }
    s_scene_ctx = NULL;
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
    GRRLIB_DrawTessPanel(PLATFORM_GROUND_VISUAL_HALF_EXTENT * 2.0f, 1.0f,
                         PLATFORM_GROUND_VISUAL_HALF_EXTENT * 2.0f, 1.0f, true,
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
        case DECOR_FALLEN_LOG:
            flat_box(x, 0.19f * s, z, yaw, 1.10f * s, 0.34f * s, 0.34f * s,
                     visual_color(VISUAL_ROLE_BARK));
            break;
        case DECOR_FERN:
            flat_box(x, 0.22f * s, z, yaw, 0.40f * s, 0.44f * s, 0.40f * s,
                     visual_color(VISUAL_ROLE_UNDERSTORY));
            break;
        case DECOR_RIDGE:
            flat_box(x, 1.55f * s, z, yaw, 0.52f * s, 3.10f * s, 0.52f * s,
                     visual_color(VISUAL_ROLE_FOREST_RIDGE));
            flat_box(x, 4.10f * s, z, yaw, 3.20f * s, 4.60f * s, 3.20f * s,
                     visual_color(VISUAL_ROLE_FOREST_RIDGE));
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

/* Mode line text is always derived from read-only game_mode_info(es->mode);
 * the helper only prefixes the presentation label "MODE: ". */
#define UI_MODE_TEXT_CAP 32u
static void ui_mode_text(char *out, u32 cap, const GameModeInfo *info) {
    static const char prefix[] = "MODE: ";
    const char *name = (info != NULL) ? info->name : "";
    u32 n = 0u;

    if (out == NULL || cap == 0u)
        return;
    for (u32 i = 0u; prefix[i] != '\0' && n + 1u < cap; i++)
        out[n++] = prefix[i];
    for (u32 i = 0u; name[i] != '\0' && n + 1u < cap; i++)
        out[n++] = name[i];
    out[n] = '\0';
}

/* Shared ember-lit row for pause/game-over items: accent border + 4 px left
 * bar when selected, warm UI_PANEL_EDGE border otherwise. */
static void ui_item_row(int x, int y, int w, bool selected, const char *label) {
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);

    platform_ui_ember_panel(x, y, w, UI_ROW_H, selected);
    if (selected)
        platform_ui_solid_rect(x, y, 4, UI_ROW_H, accent);
    ui_text_centered(x + w / 2, y + 7, label, 2u, selected ? accent : cream);
}

/* Shared ember-lit card: 6 px selected left accent bar inside the skin. */
static void ui_mode_card(int x, int y, int w, int h, bool selected,
                         const char *name, const char *desc,
                         const char *best) {
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 muted = PLATFORM_OVERLAY_MUTED_COLOR;

    platform_ui_ember_panel(x, y, w, h, selected);
    if (selected)
        platform_ui_solid_rect(x, y, 6, h, accent);
    platform_ui_text(x + 24, y + 10, name, 2u, selected ? accent : cream);
    platform_ui_text(x + 24, y + 34, desc, 1u, muted);
    platform_ui_text(x + 24, y + 52, best, 1u, cream);
}

/* PLAYING HUD: bordered fuel bar top-center, timer/best top-right, WOOD
 * caption + carried bottom-left, compass bottom-center. Prompt (y=392) and
 * feedback (y=366) slots stay clear for Stage 3. */
static void draw_ui_hud(const ElephantState *es, const GoldfishContext *gc) {
    HudSnapshot snap;
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 track = visual_color(VISUAL_ROLE_UI_TRACK);
    const u32 edge = visual_color(VISUAL_ROLE_UI_PANEL_EDGE);
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const u32 amber = visual_color(VISUAL_ROLE_FIRE_AMBER);
    const u32 muted = PLATFORM_OVERLAY_MUTED_COLOR;
    const GameModeInfo *info = game_mode_info(es->mode);
    char mode_text[UI_MODE_TEXT_CAP];
    VisualCompass compass;
    f32 bar_t = 0.0f;
    u32 w;
    int x;

    hud_snapshot_build_gc(es, gc, &snap);

    ui_mode_text(mode_text, (u32)sizeof mode_text, info);
    platform_ui_text(16, 16, mode_text, 2u, cream);
    platform_ui_solid_rect(16, 31, (int)platform_ui_text_width(mode_text, 2u),
                           2, accent);

    if (es->balance.campfire_light_intensity_max > 0.0f) {
        bar_t = gc->campfire_light.intensity /
                es->balance.campfire_light_intensity_max;
    }
    platform_ui_panel(PLATFORM_HUD_FUEL_BAR_X, PLATFORM_HUD_FUEL_BAR_Y,
                      PLATFORM_HUD_BAR_W, PLATFORM_HUD_FUEL_BAR_H,
                      track, edge);
    platform_ui_bar(PLATFORM_HUD_FUEL_BAR_X + 1,
                    PLATFORM_HUD_FUEL_BAR_Y + 1,
                    PLATFORM_HUD_BAR_W - 2,
                    PLATFORM_HUD_FUEL_BAR_H - 2, bar_t, track, amber);

    w = platform_ui_text_width(snap.fuel_text, 1u);
    x = PLATFORM_HUD_FUEL_BAR_X + (PLATFORM_HUD_BAR_W - (int)w) / 2;
    platform_ui_text(x, 4, snap.fuel_text, 1u, cream);

    w = platform_ui_text_width(snap.timer_text, 1u);
    platform_ui_text(UI_RIGHT_X - (int)w, 16, snap.timer_text, 1u, cream);

    w = platform_ui_text_width(snap.best_text, 1u);
    platform_ui_text(UI_RIGHT_X - (int)w, 30, snap.best_text, 1u, cream);

    platform_ui_text(16, 434, "WOOD", 1u, muted);
    /* M9: warm highlight on the carried readout while the pickup flash runs;
     * the text itself still comes from hud_snapshot_build_gc (same frame). */
    platform_ui_text(16, 448, snap.carried_text, 1u,
                     (gc->feedback.pickup_flash_ticks > 0u) ? accent : cream);

    /* M9 prompt slot (y=392): read-only core target helper, hidden if NULL. */
    WoodInteractTarget target;
    wood_interact_target(es, gc, gc->player.pos_x, gc->player.pos_z, &target);
    if (target.prompt != NULL) {
        const u32 prompt_col =
            (target.action == (u32)WOOD_ACTION_NONE) ? accent : cream;
        ui_text_centered(PLATFORM_SCREEN_W / 2, 392, target.prompt, 2u,
                         prompt_col);
    }

    /* M9 feedback slot (y=366): at most one string, deterministic priority
     * STOLEN! > STOKED > +1 WOOD, hidden when all flash timers are zero. */
    if (gc->feedback.theft_flash_ticks > 0u)
        ui_text_centered(PLATFORM_SCREEN_W / 2, 366, "STOLEN!", 2u, accent);
    else if (gc->feedback.stoke_flash_ticks > 0u)
        ui_text_centered(PLATFORM_SCREEN_W / 2, 366, "STOKED", 2u, accent);
    else if (gc->feedback.pickup_flash_ticks > 0u)
        ui_text_centered(PLATFORM_SCREEN_W / 2, 366, "+1 WOOD", 2u, cream);

    compass = visual_compass(gc->player.pos_x, gc->player.pos_z,
                             0.0f, 0.0f,
                             COMPASS_NEAR_RADIUS, COMPASS_FAR_RADIUS);
    platform_ui_compass(PLATFORM_COMPASS_CX, PLATFORM_COMPASS_CY,
                        PLATFORM_COMPASS_SIZE, compass);
}

/* MODE_SELECT overlay: title, subtitle, three ember-skin cards, bests, hint. */
static void draw_ui_menu(const ElephantState *es, const GoldfishContext *gc) {
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 muted = PLATFORM_OVERLAY_MUTED_COLOR;
    const u32 mode_sel = gc->flow.mode_index;
    u32 m;

    platform_ui_ember_panel(PLATFORM_MENU_PANEL_X, PLATFORM_MENU_PANEL_Y,
                            PLATFORM_MENU_PANEL_W, PLATFORM_MENU_PANEL_H,
                            false);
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
        ui_mode_card(cx, cy, PLATFORM_MENU_CARD_W, PLATFORM_MENU_CARD_H, sel,
                     info->name, info->description, best);
    }

    ui_text_centered(PLATFORM_SCREEN_W / 2, (int)MENU_HINT_Y,
                     "D-Pad: Select   A: Start", 1u, muted);
}

/* PAUSED overlay: dim + ember panel + mode line + four item rows + hint. */
static void draw_ui_pause(const ElephantState *es, const GoldfishContext *gc) {
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const u32 muted = PLATFORM_OVERLAY_MUTED_COLOR;
    const GameModeInfo *info = game_mode_info(es->mode);
    const int row_x = PLATFORM_PAUSE_PANEL_X + 20;
    const int row_w = PLATFORM_PAUSE_PANEL_W - 40;
    char mode_text[UI_MODE_TEXT_CAP];
    u32 mw;
    u32 i;

    platform_ui_panel(0, 0, PLATFORM_SCREEN_W, PLATFORM_SCREEN_H,
                      PLATFORM_OVERLAY_DIM_COLOR, PLATFORM_OVERLAY_DIM_COLOR);
    platform_ui_ember_panel(PLATFORM_PAUSE_PANEL_X, PLATFORM_PAUSE_PANEL_Y,
                            PLATFORM_PAUSE_PANEL_W, PLATFORM_PAUSE_PANEL_H,
                            false);
    ui_text_centered(PLATFORM_SCREEN_W / 2, (int)PAUSE_TITLE_Y,
                     "PAUSED", 3u, cream);

    ui_mode_text(mode_text, (u32)sizeof mode_text, info);
    mw = platform_ui_text_width(mode_text, 2u);
    ui_text_centered(PLATFORM_SCREEN_W / 2, (int)PAUSE_MODE_Y,
                     mode_text, 2u, cream);
    platform_ui_solid_rect(PLATFORM_SCREEN_W / 2 - (int)(mw / 2u),
                           (int)PAUSE_MODE_Y + 15, (int)mw, 2, accent);

    for (i = 0u; i < GAME_PAUSE_ITEM_COUNT; i++) {
        const int y = (int)PAUSE_ITEM_Y0 + (int)i * (int)PAUSE_ITEM_GAP;
        const bool sel = (gc->flow.pause_index == i);
        ui_item_row(row_x, y - 4, row_w, sel, game_flow_pause_item_label(i));
    }

    ui_text_centered(PLATFORM_SCREEN_W / 2, 338,
                     "D-Pad: Select   A: Confirm", 1u, muted);
}

/* GAME_OVER overlay: dim + ember panel + final time/mode/best + record +
 * two item rows + confirm hint. */
static void draw_ui_game_over(const ElephantState *es,
                              const GoldfishContext *gc) {
    HudSnapshot snap;
    const GameModeInfo *info = game_mode_info(es->mode);
    const u32 cream = visual_color(VISUAL_ROLE_UI_CREAM);
    const u32 accent = visual_color(VISUAL_ROLE_UI_ACCENT);
    const u32 muted = PLATFORM_OVERLAY_MUTED_COLOR;
    const int label_x = PLATFORM_GAMEOVER_PANEL_X + 24;
    const int value_x = PLATFORM_GAMEOVER_PANEL_X + 150;
    const int row_x = PLATFORM_GAMEOVER_PANEL_X + 20;
    const int row_w = PLATFORM_GAMEOVER_PANEL_W - 40;
    u32 i;

    hud_snapshot_build_gc(es, gc, &snap);

    platform_ui_panel(0, 0, PLATFORM_SCREEN_W, PLATFORM_SCREEN_H,
                      PLATFORM_OVERLAY_DIM_COLOR, PLATFORM_OVERLAY_DIM_COLOR);
    platform_ui_ember_panel(PLATFORM_GAMEOVER_PANEL_X,
                            PLATFORM_GAMEOVER_PANEL_Y,
                            PLATFORM_GAMEOVER_PANEL_W,
                            PLATFORM_GAMEOVER_PANEL_H, false);
    ui_text_centered(PLATFORM_SCREEN_W / 2, (int)OVER_TITLE_Y,
                     "GAME OVER", 3u, cream);

    platform_ui_text(label_x, (int)OVER_TIME_Y, "TIME", 2u, muted);
    platform_ui_text(value_x, (int)OVER_TIME_Y, snap.timer_text, 2u, cream);
    platform_ui_text(label_x, (int)OVER_MODE_Y, "MODE", 2u, muted);
    platform_ui_text(value_x, (int)OVER_MODE_Y, info->name, 2u, cream);
    platform_ui_text(label_x, (int)OVER_BEST_Y, snap.best_text, 2u, cream);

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

    ui_text_centered(PLATFORM_SCREEN_W / 2, 380,
                     "D-Pad: Select   A: Confirm", 1u, muted);
}

static void draw_ui_overlay(const ElephantState *es,
                            const GoldfishContext *gc, u32 screen) {
    if (screen == (u32)GAME_SCREEN_PLAYING) {
        draw_ui_hud(es, gc);
    } else if (screen == (u32)GAME_SCREEN_PAUSED) {
        draw_ui_pause(es, gc);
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
    /* M9 textured game-over panel grew upward, but the primitive fallback
     * geometry stays at the accepted M8 size (contract §3 unchanged). */
    const int panel_y = 100;
    const int panel_h = 280;
    u32 i;

    draw_rect_2d(0.0f, 0.0f, (f32)PLATFORM_SCREEN_W,
                 (f32)PLATFORM_SCREEN_H, PLATFORM_OVERLAY_DIM_COLOR);
    draw_rect_2d((f32)PLATFORM_GAMEOVER_PANEL_X, (f32)panel_y,
                 (f32)PLATFORM_GAMEOVER_PANEL_W, (f32)panel_h, panel);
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

    PlatformDrawCtx draw_ctx;
    platform_mesh_ctx_init(&draw_ctx, s_v.anim_tick,
                           s_v.cam_x, s_v.cam_y, s_v.cam_z,
                           s_cam_right_x, s_cam_right_y, s_cam_right_z,
                           s_cam_up_x, s_cam_up_y, s_cam_up_z);
    draw_ctx.textured = s_v.textures_ok;
    draw_ctx.walk_phase = s_v.walk_phase;
    draw_ctx.player_x = gc->player.pos_x;
    draw_ctx.player_z = gc->player.pos_z;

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
        draw_textured_scene(&draw_ctx, es, gc, menu, light_intensity);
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