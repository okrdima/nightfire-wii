/* platform_models.c — M8 scene model compositions (contract §2).
 *
 * Original faceted primitive compositions built with platform_mesh immediate
 * mode. Stage 1 implements the lantern-carrying woodsman and the shared lamp
 * anchor used by GX_LIGHT1, the lantern mesh and the additive lamp glow.
 */
#include "platform_models.h"
#include "platform_render.h"

#include <math.h>
#include <string.h>

#include "visual_motion.h"
#include "visual_theme.h"
#include "wood_gathering.h"

#define HERO_PI 3.14159265358979323846f
#define HERO_RAD_TO_DEG 57.2957795f

/* Shared M7 lantern anchor constants (presentation-only). */
#define HERO_LAMP_SIDE 0.46f
#define HERO_LAMP_FWD  0.10f
#define HERO_LAMP_Y    0.72f
#define HERO_LAMP_GLOW_HALF 0.48f
#define HERO_LAMP_FLICKER_SALT 0x6C62272Eu

/* ---------------------------------------------------------------------- */
/* Shared lantern world anchor.                                            */

void platform_models_player_lamp_world(f32 player_x, f32 player_z, f32 yaw,
                                       f32 *out_x, f32 *out_y, f32 *out_z) {
    const f32 fx = sinf(yaw);
    const f32 fz = cosf(yaw);
    const f32 rx = cosf(yaw);
    const f32 rz = -sinf(yaw);
    if (out_x != NULL)
        *out_x = player_x + rx * HERO_LAMP_SIDE + fx * HERO_LAMP_FWD;
    if (out_y != NULL)
        *out_y = HERO_LAMP_Y;
    if (out_z != NULL)
        *out_z = player_z + rz * HERO_LAMP_SIDE + fz * HERO_LAMP_FWD;
}

/* ---------------------------------------------------------------------- */
/* Hero: faceted lantern-carrying woodsman.                                */

static void hero_local_to_world(f32 px, f32 pz, f32 c, f32 s,
                                f32 lx, f32 lz, f32 *wx, f32 *wz) {
    *wx = px + lx * c + lz * s;
    *wz = pz - lx * s + lz * c;
}

static u32 hero_tint_color(VisualRole role) {
    /* Textures carry the base material colour; keep vertex tint near white so
     * the baked weave still reads, with a small palette-role influence. */
    return visual_mix_rgba(0xFFFFFFFFu, visual_color(role), 28u);
}

static void hero_draw_boot(PlatformDrawCtx *ctx, f32 px, f32 pz, f32 yaw_deg,
                           f32 c, f32 s, f32 lx, f32 lz, f32 lift) {
    const u32 boot = visual_color(VISUAL_ROLE_HERO_BOOT);
    f32 wx, wz;
    platform_mesh_bind(ctx, PLATFORM_TEX_WOOD_DARK);
    hero_local_to_world(px, pz, c, s, lx, lz, &wx, &wz);
    platform_mesh_frustum(ctx, wx, 0.08f + lift, wz, yaw_deg,
                          0.22f, 0.16f, 0.28f, 0.86f, 4u, boot);
    hero_local_to_world(px, pz, c, s, lx, lz + 0.14f, &wx, &wz);
    platform_mesh_wedge(ctx, wx, 0.085f + lift, wz, yaw_deg,
                        0.20f, 0.13f, 0.17f,
                        visual_mix_rgba(boot, visual_color(VISUAL_ROLE_HERO_CAP),
                                        72u));
}

static void hero_draw_leg(PlatformDrawCtx *ctx, f32 px, f32 pz, f32 yaw_deg,
                          f32 c, f32 s, f32 lx, f32 lz, f32 lift) {
    f32 wx, wz;
    platform_mesh_bind(ctx, PLATFORM_TEX_TROUSER);
    const u32 trouser = hero_tint_color(VISUAL_ROLE_HERO_TROUSER);
    hero_local_to_world(px, pz, c, s, lx, lz, &wx, &wz);
    platform_mesh_frustum(ctx, wx, 0.54f + lift, wz, yaw_deg,
                          0.23f, 0.24f, 0.25f, 0.95f, 5u, trouser);
    hero_local_to_world(px, pz, c, s, lx, lz, &wx, &wz);
    platform_mesh_frustum(ctx, wx, 0.30f + lift, wz, yaw_deg,
                          0.21f, 0.27f, 0.23f, 0.92f, 5u, trouser);
    /* Faceted knee plane. */
    hero_local_to_world(px, pz, c, s, lx, lz + 0.055f, &wx, &wz);
    platform_mesh_box(ctx, wx, 0.43f + lift, wz, yaw_deg,
                      0.18f, 0.085f, 0.065f,
                      visual_mix_rgba(trouser, visual_color(VISUAL_ROLE_HERO_COLLAR),
                                      42u));
}

static void hero_draw_arm(PlatformDrawCtx *ctx, f32 px, f32 pz, f32 yaw_deg,
                          f32 c, f32 s, f32 lx, f32 lz, bool lantern_arm,
                          f32 swing) {
    const u32 parka = hero_tint_color(VISUAL_ROLE_HERO_PARKA);
    const u32 collar = visual_color(VISUAL_ROLE_HERO_COLLAR);
    const u32 glove = visual_color(VISUAL_ROLE_HERO_BOOT);
    const u32 trim = visual_mix_rgba(0xFFFFFFFFu, collar, 64u);
    f32 wx, wz;

    platform_mesh_bind(ctx, PLATFORM_TEX_PARKA);
    if (!lantern_arm) {
        /* Left arm hangs and swings with the stride. */
        hero_local_to_world(px, pz, c, s, lx, lz + swing, &wx, &wz);
        platform_mesh_frustum(ctx, wx, 1.03f, wz, yaw_deg,
                              0.18f, 0.30f, 0.21f, 0.92f, 5u, parka);
        hero_local_to_world(px, pz, c, s, lx, lz + swing * 1.35f, &wx, &wz);
        platform_mesh_frustum(ctx, wx, 0.80f, wz, yaw_deg,
                              0.16f, 0.26f, 0.18f, 1.04f, 5u, parka);
        platform_mesh_bind(ctx, PLATFORM_TEX_CLOTH);
        hero_local_to_world(px, pz, c, s, lx, lz + swing * 1.45f, &wx, &wz);
        platform_mesh_frustum(ctx, wx, 0.70f, wz, yaw_deg,
                              0.19f, 0.075f, 0.21f, 0.96f, 5u, trim);
        platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
        hero_local_to_world(px, pz, c, s, lx, lz + swing * 1.55f, &wx, &wz);
        platform_mesh_box(ctx, wx, 0.60f, wz, yaw_deg,
                          0.17f, 0.155f, 0.19f, glove);
        return;
    }

    /* Right arm reaches forward/down to the shared lantern anchor. */
    hero_local_to_world(px, pz, c, s, lx, lz, &wx, &wz);
    platform_mesh_frustum(ctx, wx, 1.04f, wz, yaw_deg,
                          0.18f, 0.29f, 0.21f, 0.92f, 5u, parka);
    hero_local_to_world(px, pz, c, s, lx + 0.035f, lz + 0.045f + swing * 0.25f,
                        &wx, &wz);
    platform_mesh_frustum(ctx, wx, 0.84f, wz, yaw_deg,
                          0.16f, 0.27f, 0.18f, 1.02f, 5u, parka);
    platform_mesh_bind(ctx, PLATFORM_TEX_CLOTH);
    hero_local_to_world(px, pz, c, s, lx + 0.045f, lz + 0.070f, &wx, &wz);
    platform_mesh_frustum(ctx, wx, 0.955f, wz, yaw_deg,
                          0.19f, 0.075f, 0.21f, 0.96f, 5u, trim);
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    hero_local_to_world(px, pz, c, s, HERO_LAMP_SIDE - 0.03f,
                        HERO_LAMP_FWD - 0.01f, &wx, &wz);
    platform_mesh_box(ctx, wx, 0.885f, wz, yaw_deg,
                      0.155f, 0.145f, 0.18f, glove);
}

static void hero_draw_lantern(PlatformDrawCtx *ctx, f32 px, f32 pz,
                              f32 yaw_deg, f32 yaw, f32 c, f32 s) {
    f32 lx, ly, lz;
    f32 wx, wz;
    const u32 frame = visual_color(VISUAL_ROLE_WOOD_DARK);
    const u32 frame_hi = visual_mix_rgba(
        0xFFFFFFFFu, visual_color(VISUAL_ROLE_WOOD), 150u);

    platform_models_player_lamp_world(px, pz, yaw, &lx, &ly, &lz);
    /* Cage frame: base, top cap, handle, and four corner posts. */
    platform_mesh_bind(ctx, PLATFORM_TEX_WOOD_DARK);
    platform_mesh_box(ctx, lx, ly - 0.115f, lz, yaw_deg,
                      0.21f, 0.055f, 0.21f, frame);
    platform_mesh_box(ctx, lx, ly + 0.115f, lz, yaw_deg,
                      0.19f, 0.040f, 0.19f, frame_hi);
    platform_mesh_wedge(ctx, lx, ly + 0.155f, lz, yaw_deg,
                        0.16f, 0.055f, 0.16f, frame_hi);
    platform_mesh_box(ctx, lx, ly + 0.195f, lz, yaw_deg,
                      0.12f, 0.025f, 0.045f, frame);

    const f32 pr = 0.080f;
    const f32 pxo[4] = { -pr, pr, pr, -pr };
    const f32 pzo[4] = { -pr, -pr, pr, pr };
    for (u32 i = 0u; i < 4u; i++) {
        hero_local_to_world(px, pz, c, s,
                            HERO_LAMP_SIDE + pxo[i],
                            HERO_LAMP_FWD + pzo[i], &wx, &wz);
        platform_mesh_box(ctx, wx, ly, wz, yaw_deg,
                          0.028f, 0.225f, 0.028f, frame);
    }

    /* Emissive amber core (opaque body; the additive pass adds the halo). */
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    platform_mesh_frustum(ctx, lx, ly, lz, yaw_deg,
                          0.115f, 0.175f, 0.115f, 0.85f, 6u,
                          visual_color(VISUAL_ROLE_FIRE_AMBER));
}

/* Carried bundle (M9 contract §4.4): derived read-only every frame from
 * gc->carried_count/kind list and the M9 visual_bundle_sticks() count.
 * Sticks sit on the back-left of the pack (clear of the right-hand lantern
 * and the facing/nose), with per-kind body tint and pale PICKUP_CUE cut-end
 * caps so 1..4 sticks read clearly from chase and close-up cameras. Zero
 * sticks emits no geometry at all. */
static void hero_draw_bundle(PlatformDrawCtx *ctx, const ElephantState *es,
                             const GoldfishContext *gc, f32 px, f32 pz,
                             f32 yaw_deg, f32 c, f32 s) {
    const u32 sticks = visual_bundle_sticks(gc->carried_count,
                                            es->balance.carry_limit);
    if (sticks == 0u)
        return;

    /* Back-left cluster: 1 stick sits by the pack corner, then each extra
     * stick fills outward/upward to form a readable growing bundle. */
    static const f32 bx[4] = { -0.340f, -0.425f, -0.355f, -0.440f };
    static const f32 bz[4] = { -0.315f, -0.365f, -0.425f, -0.445f };
    static const f32 blen[4] = { 0.92f, 0.82f, 0.86f, 0.76f };
    static const f32 by[4] = { 1.12f, 1.04f, 1.10f, 1.02f };
    const u32 cut_color = visual_color(VISUAL_ROLE_PICKUP_CUE);
    const u32 branch_tint =
        visual_mix_rgba(0xFFFFFFFFu, visual_color(VISUAL_ROLE_WOOD), 96u);
    const u32 log_tint =
        visual_mix_rgba(0xFFFFFFFFu, visual_color(VISUAL_ROLE_BARK), 112u);

    for (u32 i = 0u; i < sticks && i < 4u; i++) {
        const u16 kind = (i < (u32)MAX_CARRIED) ? gc->carried_kinds[i]
                                                 : (u16)WOOD_KIND_BRANCH;
        const bool is_log = (kind == WOOD_KIND_LOG);
        const f32 stick_yaw = yaw_deg + (f32)(i & 1u) * 10.0f;
        const f32 top_y = by[i] + blen[i] * 0.5f;
        f32 wx, wz;

        platform_mesh_bind(ctx, is_log ? PLATFORM_TEX_WOOD_DARK
                                       : PLATFORM_TEX_WOOD);
        hero_local_to_world(px, pz, c, s, bx[i], bz[i], &wx, &wz);
        platform_mesh_frustum(ctx, wx, by[i], wz, stick_yaw,
                              0.115f, blen[i], 0.115f, 0.86f, 5u,
                              is_log ? log_tint : branch_tint);

        /* Pale cut end: a small warm cap at each stick's exposed tip. */
        platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
        platform_mesh_box(ctx, wx, top_y + 0.022f, wz, stick_yaw,
                          0.094f, 0.052f, 0.094f, cut_color);
    }
}

/* ---------------------------------------------------------------------- */
/* Enemy: faceted rock-golem shadows with ember eyes.                      */

#define GOLEM_RAD_TO_DEG   57.2957795f
#define GOLEM_SALT_SCALE   0x1B873593u
#define GOLEM_SALT_SHOULDER 0xCC9E2D51u
#define GOLEM_SALT_PLATE   0x85EBCA6Bu
#define GOLEM_SALT_ARM     0xC2B2AE35u
#define GOLEM_SALT_FOOT    0x27D4EB2Fu
#define GOLEM_SALT_STANCE  0x165667B1u
#define GOLEM_EYE_SALT     0x7F4A7C15u

/* Base (pre-scale) golem proportions; global per-slot scale multiplies both
 * local offsets and part dimensions. */
#define GOLEM_HEAD_Y        1.42f
#define GOLEM_HEAD_Z        0.23f
#define GOLEM_EYE_Y         1.39f
#define GOLEM_EYE_Z         0.47f

static u32 golem_stone_color(void) {
    return visual_mix_rgba(0xFFFFFFFFu,
                           visual_color(VISUAL_ROLE_ENEMY_STONE), 40u);
}

static u32 golem_dark_color(void) {
    return visual_mix_rgba(0xFFFFFFFFu,
                           visual_color(VISUAL_ROLE_ENEMY_STONE_DARK), 110u);
}

static f32 hash_range(u32 slot, u32 salt, f32 lo, f32 hi) {
    const f32 u = visual_unit_f32(visual_hash2(slot, salt));
    return lo + (hi - lo) * u;
}

static f32 golem_scale(u32 slot) {
    return hash_range(slot, GOLEM_SALT_SCALE, 0.90f, 1.12f);
}

static void golem_local_to_world(f32 ex, f32 ez, f32 c, f32 s,
                                 f32 lx, f32 lz, f32 *wx, f32 *wz) {
    *wx = ex + lx * c + lz * s;
    *wz = ez - lx * s + lz * c;
}

/* Shared player-facing vector for golem body yaw and eye anchors. Safe
 * default (positive world Z) when enemy and player coincide. */
static void golem_facing(f32 ex, f32 ez, f32 px, f32 pz,
                         f32 *fx, f32 *fz, f32 *yaw) {
    f32 dx = px - ex;
    f32 dz = pz - ez;
    const f32 d2 = dx * dx + dz * dz;
    if (d2 < 1e-8f) {
        dx = 0.0f;
        dz = 1.0f;
    } else {
        const f32 inv = 1.0f / sqrtf(d2);
        dx *= inv;
        dz *= inv;
    }
    *fx = dx;
    *fz = dz;
    *yaw = atan2f(dx, dz);
}

static void golem_draw_limb(PlatformDrawCtx *ctx, f32 ex, f32 ez, f32 yaw_deg,
                            f32 c, f32 s, f32 sc, f32 lx, f32 ly, f32 lz,
                            f32 sx, f32 sy, f32 sz, f32 top_scale, u8 sides,
                            u32 color) {
    f32 wx, wz;
    golem_local_to_world(ex, ez, c, s, lx * sc, lz * sc, &wx, &wz);
    platform_mesh_frustum(ctx, wx, ly * sc, wz, yaw_deg,
                          sx * sc, sy * sc, sz * sc, top_scale, sides, color);
}

static void golem_draw_rock(PlatformDrawCtx *ctx, f32 ex, f32 ez, f32 yaw_deg,
                            f32 c, f32 s, f32 sc, f32 lx, f32 ly, f32 lz,
                            f32 sx, f32 sy, f32 sz, u32 salt, u32 color) {
    f32 wx, wz;
    golem_local_to_world(ex, ez, c, s, lx * sc, lz * sc, &wx, &wz);
    platform_mesh_rock(ctx, wx, ly * sc, wz, yaw_deg,
                       sx * sc, sy * sc, sz * sc, salt, color);
}

void platform_models_enemies_opaque(PlatformDrawCtx *ctx,
                                    const ElephantState *es) {
    if (ctx == NULL || es == NULL || !ctx->textured)
        return;
    u32 count = es->enemy_count;
    if (count > (u32)MAX_ENEMIES)
        count = (u32)MAX_ENEMIES;

    platform_mesh_bind(ctx, PLATFORM_TEX_GOLEM);
    const u32 stone = golem_stone_color();
    const u32 dark = golem_dark_color();
    const u32 stone_dk = visual_mix_rgba(stone, dark, 100u);

    static const f32 plate_x[3] = { -0.16f, 0.18f, 0.02f };
    static const f32 plate_y[3] = { 1.24f, 1.10f, 1.38f };
    static const f32 plate_z[3] = { -0.30f, -0.34f, -0.22f };
    static const f32 plate_sx[3] = { 0.28f, 0.24f, 0.20f };
    static const f32 plate_sy[3] = { 0.36f, 0.30f, 0.26f };
    static const f32 plate_sz[3] = { 0.30f, 0.26f, 0.24f };

    for (u32 i = 0u; i < count; i++) {
        const Enemy *e = &es->enemies[i];
        if (!e->alive)
            continue;

        const f32 sc = golem_scale(i);
        f32 fx, fz, yaw;
        golem_facing(e->x, e->z, ctx->player_x, ctx->player_z,
                     &fx, &fz, &yaw);
        (void)fx;
        (void)fz;
        const f32 yaw_deg = yaw * GOLEM_RAD_TO_DEG;
        const f32 c = cosf(yaw);
        const f32 s = sinf(yaw);
        const f32 stance = hash_range(i, GOLEM_SALT_STANCE, -0.035f, 0.035f);
        const u32 salt_base = (i + 1u) << 8;

        /* Feet + legs: ground contact at y=0, stance varies per slot. */
        for (u32 side = 0u; side < 2u; side++) {
            const f32 sign = (side == 0u) ? -1.0f : 1.0f;
            const f32 lx = sign * (0.21f + stance);
            golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                            lx, 0.10f, 0.05f, 0.29f, 0.21f, 0.40f,
                            salt_base ^ (GOLEM_SALT_FOOT + side * 31u), dark);
            golem_draw_limb(ctx, e->x, e->z, yaw_deg, c, s, sc,
                            lx, 0.37f, -0.01f, 0.24f, 0.42f, 0.27f,
                            1.08f, 5u, stone_dk);
        }

        /* Hunched pelvis + layered rock torso. */
        golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                        0.0f, 0.63f, 0.0f, 0.60f, 0.27f, 0.46f,
                        salt_base ^ 0x11u, dark);
        golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                        0.0f, 0.98f, 0.04f, 0.86f, 0.72f, 0.64f,
                        salt_base ^ 0x21u, stone);
        golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                        0.0f, 0.90f, 0.17f, 0.52f, 0.46f, 0.40f,
                        salt_base ^ 0x31u, stone_dk);

        /* Asymmetric shoulder boulders (hash varies size/height/offset). */
        for (u32 side = 0u; side < 2u; side++) {
            const f32 sign = (side == 0u) ? -1.0f : 1.0f;
            const u32 hsalt = GOLEM_SALT_SHOULDER + side * 37u;
            const f32 szf = hash_range(i, hsalt, 0.82f, 1.18f);
            const f32 lx = sign * (0.48f + 0.09f * szf);
            const f32 ly = 1.20f + 0.05f * (szf - 1.0f);
            const f32 lz = 0.02f + hash_range(i, hsalt + 1u, -0.03f, 0.05f);
            golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                            lx, ly, lz, 0.46f * szf, 0.40f * szf,
                            0.44f * szf,
                            salt_base ^ (hsalt + 2u),
                            (side == 0u) ? stone_dk : stone);
        }

        /* Arms: upper + forearm limbs with hash-driven lean, rock fists. */
        const f32 arm_lean = hash_range(i, GOLEM_SALT_ARM, -0.04f, 0.10f);
        for (u32 side = 0u; side < 2u; side++) {
            const f32 sign = (side == 0u) ? -1.0f : 1.0f;
            const u32 asalt = GOLEM_SALT_ARM + 43u + side * 29u;
            const f32 lean = arm_lean + hash_range(i, asalt, -0.035f, 0.035f);
            const f32 lx = sign * 0.56f;
            const f32 lz = 0.05f + lean;
            golem_draw_limb(ctx, e->x, e->z, yaw_deg, c, s, sc,
                            lx, 1.00f, lz, 0.22f, 0.38f, 0.24f,
                            1.12f, 5u, stone_dk);
            golem_draw_limb(ctx, e->x, e->z, yaw_deg, c, s, sc,
                            lx + sign * 0.03f, 0.72f, lz + 0.10f,
                            0.25f, 0.34f, 0.26f, 0.86f, 5u, stone);
            golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                            lx + sign * 0.02f, 0.51f, lz + 0.18f,
                            0.27f, 0.23f, 0.29f,
                            salt_base ^ (asalt + 7u), dark);
        }

        /* 2-3 dark back plates: silhouette read from side/back. */
        const u32 plate_count =
            2u + (visual_hash2(i, GOLEM_SALT_PLATE) & 1u);
        for (u32 k = 0u; k < 3u; k++) {
            if (k >= plate_count)
                continue;
            const f32 jx = hash_range(i, GOLEM_SALT_PLATE + 11u + k * 7u,
                                      -0.045f, 0.045f);
            const f32 jy = hash_range(i, GOLEM_SALT_PLATE + 13u + k * 7u,
                                      -0.04f, 0.04f);
            const f32 jz = hash_range(i, GOLEM_SALT_PLATE + 17u + k * 7u,
                                      -0.03f, 0.03f);
            const f32 jyaw = hash_range(i, GOLEM_SALT_PLATE + 19u + k * 7u,
                                        -22.0f, 22.0f);
            f32 wx, wz;
            golem_local_to_world(e->x, e->z, c, s,
                                 (plate_x[k] + jx) * sc,
                                 (plate_z[k] + jz) * sc, &wx, &wz);
            platform_mesh_wedge(ctx, wx, (plate_y[k] + jy) * sc, wz,
                                yaw_deg + jyaw,
                                plate_sx[k] * sc, plate_sy[k] * sc,
                                plate_sz[k] * sc, dark);
        }

        /* Hunched head: rock skull, overhanging brow wedge, jaw plane, cheeks
         * and a small crown crest. Eye anchors sit under the brow. */
        golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                        0.0f, 1.24f, 0.13f, 0.30f, 0.24f, 0.30f,
                        salt_base ^ 0x41u, dark);
        golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                        0.0f, GOLEM_HEAD_Y, GOLEM_HEAD_Z,
                        0.44f, 0.36f, 0.42f, salt_base ^ 0x51u, stone);
        for (u32 side = 0u; side < 2u; side++) {
            const f32 sign = (side == 0u) ? -1.0f : 1.0f;
            golem_draw_rock(ctx, e->x, e->z, yaw_deg, c, s, sc,
                            sign * 0.20f, 1.35f, 0.35f,
                            0.16f, 0.20f, 0.22f,
                            salt_base ^ (0x61u + side * 13u), dark);
        }
        {
            f32 wx, wz;
            golem_local_to_world(e->x, e->z, c, s,
                                 -0.01f * sc, 0.40f * sc, &wx, &wz);
            platform_mesh_wedge(ctx, wx, 1.49f * sc, wz,
                                yaw_deg + 180.0f,
                                0.50f * sc, 0.13f * sc, 0.22f * sc, dark);
            golem_local_to_world(e->x, e->z, c, s,
                                 0.0f, 0.36f * sc, &wx, &wz);
            platform_mesh_wedge(ctx, wx, 1.28f * sc, wz, yaw_deg,
                                0.36f * sc, 0.15f * sc, 0.22f * sc, dark);
            golem_local_to_world(e->x, e->z, c, s,
                                 0.0f, 0.17f * sc, &wx, &wz);
            platform_mesh_wedge(ctx, wx, 1.60f * sc, wz, yaw_deg,
                                0.24f * sc, 0.15f * sc, 0.22f * sc, dark);
        }
    }
}

void platform_models_enemy_eyes(PlatformDrawCtx *ctx, const ElephantState *es,
                                const GoldfishContext *gc) {
    if (ctx == NULL || es == NULL || gc == NULL || !ctx->textured)
        return;
    u32 count = es->enemy_count;
    if (count > (u32)MAX_ENEMIES)
        count = (u32)MAX_ENEMIES;

    platform_mesh_bind(ctx, PLATFORM_TEX_GLOW);
    const u32 eye = visual_color(VISUAL_ROLE_ENEMY_EYES);
    for (u32 i = 0u; i < count; i++) {
        const Enemy *e = &es->enemies[i];
        if (!e->alive)
            continue;
        const f32 sc = golem_scale(i);
        f32 fx, fz, yaw;
        golem_facing(e->x, e->z, gc->player.pos_x, gc->player.pos_z,
                     &fx, &fz, &yaw);
        (void)fx;
        (void)fz;
        const f32 c = cosf(yaw);
        const f32 s = sinf(yaw);
        const f32 flick = visual_flicker01(ctx->anim_tick, GOLEM_EYE_SALT + i);
        const u32 alpha = (u32)(190.0f + 65.0f * flick);
        for (u32 side = 0u; side < 2u; side++) {
            const f32 lx = ((side == 0u) ? -1.0f : 1.0f) * 0.105f * sc;
            f32 wx, wz;
            golem_local_to_world(e->x, e->z, c, s, lx,
                                 GOLEM_EYE_Z * sc, &wx, &wz);
            const f32 ey = GOLEM_EYE_Y * sc;
            platform_mesh_billboard(ctx, wx, ey, wz, 0.078f * sc, eye, alpha);
            platform_mesh_billboard(ctx, wx, ey, wz, 0.17f * sc, eye,
                                    alpha / 3u);
        }
    }
}

void platform_models_hero_opaque(PlatformDrawCtx *ctx, const ElephantState *es,
                                 const GoldfishContext *gc) {
    if (ctx == NULL || es == NULL || gc == NULL || !ctx->textured)
        return;

    const f32 px = gc->player.pos_x;
    const f32 pz = gc->player.pos_z;
    const f32 yaw = gc->player.yaw;
    const f32 yaw_deg = yaw * HERO_RAD_TO_DEG;
    const f32 c = cosf(yaw);
    const f32 s = sinf(yaw);
    const f32 step = sinf(ctx->walk_phase);
    const f32 bob = (1.0f - cosf(ctx->walk_phase * 2.0f)) * 0.018f;
    const f32 idle = (f32)visual_sin_q15(ctx->anim_tick * 0x00280000u) /
                     32768.0f;
    const f32 body_y = bob + idle * 0.006f;
    const f32 swing = step * 0.095f;

    /* Legs and boots, alternating stride offsets. */
    hero_draw_boot(ctx, px, pz, yaw_deg, c, s, -0.15f, 0.03f - swing,
                   step > 0.0f ? step * 0.015f : 0.0f);
    hero_draw_boot(ctx, px, pz, yaw_deg, c, s, 0.15f, 0.03f + swing,
                   step < 0.0f ? -step * 0.015f : 0.0f);
    hero_draw_leg(ctx, px, pz, yaw_deg, c, s, -0.15f, -swing * 0.65f,
                  step > 0.0f ? step * 0.012f : 0.0f);
    hero_draw_leg(ctx, px, pz, yaw_deg, c, s, 0.15f, swing * 0.65f,
                  step < 0.0f ? -step * 0.012f : 0.0f);

    /* Layered orange parka: flared hem, faceted torso and fur collar. */
    f32 wx, wz;
    const u32 parka = hero_tint_color(VISUAL_ROLE_HERO_PARKA);
    platform_mesh_bind(ctx, PLATFORM_TEX_PARKA);
    hero_local_to_world(px, pz, c, s, 0.0f, 0.0f, &wx, &wz);
    platform_mesh_frustum(ctx, wx, 0.655f + body_y, wz, yaw_deg,
                          0.70f, 0.21f, 0.51f, 0.88f, 6u, parka);
    platform_mesh_frustum(ctx, wx, 0.955f + body_y, wz, yaw_deg,
                          0.62f, 0.56f, 0.44f, 1.12f, 6u, parka);

    /* Collar/hood ring in warm cream fur. */
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    const u32 collar = visual_color(VISUAL_ROLE_HERO_COLLAR);
    for (u32 i = 0u; i < 6u; i++) {
        const f32 a = (f32)i * (2.0f * HERO_PI / 6.0f) + 0.26f;
        const f32 lx = cosf(a) * 0.245f;
        const f32 lz = sinf(a) * 0.205f;
        hero_local_to_world(px, pz, c, s, lx, lz, &wx, &wz);
        platform_mesh_box(ctx, wx, 1.245f + body_y, wz,
                          yaw_deg + (f32)i * 31.0f,
                          0.18f, 0.135f, 0.13f, collar);
    }
    hero_local_to_world(px, pz, c, s, 0.0f, -0.21f, &wx, &wz);
    platform_mesh_wedge(ctx, wx, 1.23f + body_y, wz, yaw_deg + 180.0f,
                        0.34f, 0.19f, 0.18f,
                        visual_mix_rgba(collar, visual_color(VISUAL_ROLE_HERO_CAP),
                                        42u));

    /* Head, nose, eyes, cap crown and forward brim. */
    const u32 skin = visual_color(VISUAL_ROLE_HERO_SKIN);
    const u32 skin_dark = visual_mix_rgba(skin, visual_color(VISUAL_ROLE_HERO_CAP),
                                          82u);
    hero_local_to_world(px, pz, c, s, 0.0f, 0.015f, &wx, &wz);
    platform_mesh_box(ctx, wx, 1.425f + body_y, wz, yaw_deg,
                      0.34f, 0.32f, 0.32f, skin);
    hero_local_to_world(px, pz, c, s, 0.0f, 0.195f, &wx, &wz);
    platform_mesh_wedge(ctx, wx, 1.405f + body_y, wz, yaw_deg,
                        0.10f, 0.12f, 0.14f, skin_dark);
    platform_mesh_bind(ctx, PLATFORM_TEX_WOOD_DARK);
    hero_local_to_world(px, pz, c, s, -0.075f, 0.178f, &wx, &wz);
    platform_mesh_box(ctx, wx, 1.455f + body_y, wz, yaw_deg,
                      0.050f, 0.038f, 0.025f, 0xFFFFFFFFu);
    hero_local_to_world(px, pz, c, s, 0.075f, 0.178f, &wx, &wz);
    platform_mesh_box(ctx, wx, 1.455f + body_y, wz, yaw_deg,
                      0.050f, 0.038f, 0.025f, 0xFFFFFFFFu);

    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    const u32 cap = visual_color(VISUAL_ROLE_HERO_CAP);
    const u32 cap_hi = visual_mix_rgba(0xFFFFFFFFu, cap, 168u);
    hero_local_to_world(px, pz, c, s, 0.0f, 0.0f, &wx, &wz);
    platform_mesh_frustum(ctx, wx, 1.635f + body_y, wz, yaw_deg,
                          0.385f, 0.165f, 0.385f, 0.72f, 6u, cap);
    platform_mesh_box(ctx, wx, 1.558f + body_y, wz, yaw_deg,
                      0.39f, 0.050f, 0.39f, cap_hi);
    hero_local_to_world(px, pz, c, s, 0.0f, 0.235f, &wx, &wz);
    platform_mesh_wedge(ctx, wx, 1.555f + body_y, wz, yaw_deg,
                        0.34f, 0.075f, 0.21f, cap_hi);

    /* Arms, cuffs and gloves. */
    hero_draw_arm(ctx, px, pz, yaw_deg, c, s, -0.39f, 0.0f, false, swing);
    hero_draw_arm(ctx, px, pz, yaw_deg, c, s, 0.375f, 0.015f, true, swing);

    /* Backpack + top flap + straps on the back (-Z). */
    platform_mesh_bind(ctx, PLATFORM_TEX_PACK);
    const u32 pack_tint = hero_tint_color(VISUAL_ROLE_HERO_PACK);
    hero_local_to_world(px, pz, c, s, 0.0f, -0.345f, &wx, &wz);
    platform_mesh_box(ctx, wx, 0.98f + body_y, wz, yaw_deg,
                      0.43f, 0.49f, 0.25f, pack_tint);
    platform_mesh_wedge(ctx, wx, 1.205f + body_y, wz, yaw_deg + 180.0f,
                        0.45f, 0.125f, 0.28f,
                        visual_mix_rgba(pack_tint,
                                        visual_color(VISUAL_ROLE_HERO_BEDROLL),
                                        54u));
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    const u32 strap = visual_color(VISUAL_ROLE_HERO_BOOT);
    hero_local_to_world(px, pz, c, s, -0.12f, -0.472f, &wx, &wz);
    platform_mesh_box(ctx, wx, 0.98f + body_y, wz, yaw_deg,
                      0.045f, 0.38f, 0.022f, strap);
    hero_local_to_world(px, pz, c, s, 0.12f, -0.472f, &wx, &wz);
    platform_mesh_box(ctx, wx, 0.98f + body_y, wz, yaw_deg,
                      0.045f, 0.38f, 0.022f, strap);

    /* Horizontal octagonal bedroll strapped across the top of the pack. */
    platform_mesh_bind(ctx, PLATFORM_TEX_CLOTH);
    hero_local_to_world(px, pz, c, s, 0.0f, -0.365f, &wx, &wz);
    platform_mesh_prism(ctx, wx, 1.345f + body_y, wz, yaw_deg,
                        0.59f, 0.185f, 8u,
                        visual_mix_rgba(0xFFFFFFFFu,
                                        visual_color(VISUAL_ROLE_HERO_BEDROLL),
                                        72u));
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    const u32 roll_strap = visual_color(VISUAL_ROLE_HERO_BOOT);
    hero_local_to_world(px, pz, c, s, -0.185f, -0.365f, &wx, &wz);
    platform_mesh_box(ctx, wx, 1.345f + body_y, wz, yaw_deg,
                      0.045f, 0.21f, 0.21f, roll_strap);
    hero_local_to_world(px, pz, c, s, 0.185f, -0.365f, &wx, &wz);
    platform_mesh_box(ctx, wx, 1.345f + body_y, wz, yaw_deg,
                      0.045f, 0.21f, 0.21f, roll_strap);

    /* 0..4 carried wood bundle sticks, tinted by carried_kinds[]. */
    hero_draw_bundle(ctx, es, gc, px, pz, yaw_deg, c, s);

    /* Lantern body anchored at the shared lamp world position. */
    hero_draw_lantern(ctx, px, pz, yaw_deg, yaw, c, s);

    (void)HERO_LAMP_GLOW_HALF;
    (void)HERO_LAMP_FLICKER_SALT;
    (void)HERO_LAMP_Y;
}

void platform_models_hero_glow(PlatformDrawCtx *ctx, const GoldfishContext *gc) {
    if (ctx == NULL || gc == NULL || !ctx->textured)
        return;
    f32 lx, ly, lz;
    platform_models_player_lamp_world(gc->player.pos_x, gc->player.pos_z,
                                      gc->player.yaw, &lx, &ly, &lz);
    const f32 f = visual_flicker01(ctx->anim_tick, HERO_LAMP_FLICKER_SALT);
    platform_mesh_bind(ctx, PLATFORM_TEX_GLOW);
    platform_mesh_billboard(ctx, lx, ly, lz,
                            HERO_LAMP_GLOW_HALF * (0.94f + 0.12f * f),
                            visual_color(VISUAL_ROLE_FIRE_AMBER),
                            (u32)(120.0f + 70.0f * f));
}

/* ====================================================================== */
/* Stage 2: campfire, environment decor, props, lantern glows, sparks.    */
/* ====================================================================== */

#define S2_PI 3.14159265358979323846f
#define S2_RAD_TO_DEG 57.2957795f

/* Campfire presentation constants (world origin, read-only). */
#define CF_X 0.0f
#define CF_Z 0.0f
#define CF_STONE_COUNT 12u
#define CF_LOG_COUNT 5u
#define CF_FLAME_LAYERS 4u
#define CF_EMBER_COUNT 32u
#define CF_SMOKE_COUNT 12u
#define CF_STONE_SALT 0x3C6EF372u
#define CF_LOG_SALT 0xA54FF53Au
#define CF_FLAME_SALT 0x510E527Fu
#define CF_EMBER_SALT 0x9B05688Cu
#define CF_SMOKE_SALT 0x1F83D9ABu
#define CF_GLOW_SALT 0x5BE0CD19u
#define CF_CORE_SALT 0x6A09E667u

/* Decor lantern cage/glow height (world Y at scale 1). */
#define DECOR_LANTERN_CAGE_Y 1.44f
#define DECOR_LANTERN_SALT_S2 0x5BE0CD19u
#define PROP_YAW_SALT_S2 0x1F83D9ABu

static f32 s2_clamp01(f32 v) {
    if (v < 0.0f)
        return 0.0f;
    if (v > 1.0f)
        return 1.0f;
    return v;
}

/* Near-white texture tint with a small palette-role influence (baked tiles
 * already carry the base material colour; role provides subtle variation). */
static u32 s2_tex_tint(VisualRole role, u32 mix) {
    return visual_mix_rgba(0xFFFFFFFFu, visual_color(role), mix);
}

static u32 s2_with_alpha(u32 rgba, u32 alpha) {
    if (alpha > 255u)
        alpha = 255u;
    return (rgba & 0xFFFFFF00u) | (alpha & 0xFFu);
}

/* Match platform_mesh yaw convention: local +X -> (cos,-sin) in world XZ. */
static void s2_local_to_world(f32 ox, f32 oz, f32 yaw_deg,
                              f32 lx, f32 lz, f32 *wx, f32 *wz) {
    const f32 rad = yaw_deg * (S2_PI / 180.0f);
    const f32 c = cosf(rad);
    const f32 s = sinf(rad);
    *wx = ox + lx * c + lz * s;
    *wz = oz - lx * s + lz * c;
}

static void s2_polar_xz(u32 phase, f32 radius, f32 *out_x, f32 *out_z) {
    *out_x = radius * (f32)visual_cos_q15(phase) / 32768.0f;
    *out_z = radius * (f32)visual_sin_q15(phase) / 32768.0f;
}

/* ---- Campfire opaque ---------------------------------------------------- */

void platform_models_campfire_opaque(PlatformDrawCtx *ctx) {
    if (ctx == NULL || !ctx->textured)
        return;

    const u32 ash_tint = s2_tex_tint(VISUAL_ROLE_ASH, 40u);
    const u32 bark_tint = s2_tex_tint(VISUAL_ROLE_BARK, 30u);
    const u32 char_tint = s2_tex_tint(VISUAL_ROLE_ASH, 45u);
    const u32 coal_tint = visual_color(VISUAL_ROLE_FIRE_AMBER);

    /* Low faceted ash bed + irregular ash mound. */
    platform_mesh_bind(ctx, PLATFORM_TEX_ASH);
    platform_mesh_frustum(ctx, CF_X, 0.035f, CF_Z, 22.5f,
                          1.58f, 0.07f, 1.58f, 0.84f, 8u, ash_tint);
    platform_mesh_rock(ctx, CF_X, 0.075f, CF_Z, 18.0f,
                       0.98f, 0.14f, 0.96f, CF_CORE_SALT, ash_tint);

    /* 12 hash-varied ring boulders around radius ~1.15. */
    platform_mesh_bind(ctx, PLATFORM_TEX_STONE);
    const u32 step = (u32)(4294967296ULL / (u64)CF_STONE_COUNT);
    for (u32 i = 0u; i < CF_STONE_COUNT; i++) {
        const u32 h = visual_hash2(i, CF_STONE_SALT);
        const f32 a = (f32)(step * i) / 4294967296.0f * 2.0f * S2_PI +
                      (visual_unit_f32(h) - 0.5f) * 0.34f;
        const f32 radius = 1.15f +
            (visual_unit_f32(visual_hash2(i, CF_STONE_SALT + 1u)) - 0.5f) *
                0.16f;
        const f32 size = 0.32f +
            0.14f * visual_unit_f32(visual_hash2(i, CF_STONE_SALT + 2u));
        const f32 height = 0.24f +
            0.14f * visual_unit_f32(visual_hash2(i, CF_STONE_SALT + 3u));
        const f32 yaw = 360.0f *
            visual_unit_f32(visual_hash2(i, CF_STONE_SALT + 4u));
        const u32 col = s2_tex_tint(VISUAL_ROLE_ENEMY_STONE,
                                    45u + (i & 1u) * 25u);
        const f32 x = CF_X + cosf(a) * radius;
        const f32 z = CF_Z + sinf(a) * radius;
        platform_mesh_rock(ctx, x, height * 0.44f, z, yaw,
                           size, height, size * 0.86f,
                           CF_STONE_SALT ^ (i * 37u + 5u), col);
    }

    /* 5 chunky tapered logs crossed at star angles. */
    platform_mesh_bind(ctx, PLATFORM_TEX_BARK);
    for (u32 i = 0u; i < CF_LOG_COUNT; i++) {
        const u32 h = visual_hash2(i, CF_LOG_SALT);
        const f32 yaw_deg = (f32)i * 36.0f +
                            (visual_unit_f32(h) - 0.5f) * 14.0f;
        const f32 len = 1.12f +
            0.26f * visual_unit_f32(visual_hash2(i, CF_LOG_SALT + 1u));
        const f32 th = 0.24f +
            0.07f * visual_unit_f32(visual_hash2(i, CF_LOG_SALT + 2u));
        const f32 y = 0.21f + (f32)(i & 1u) * 0.035f +
            0.03f * visual_unit_f32(visual_hash2(i, CF_LOG_SALT + 3u));
        const f32 ox = CF_X +
            (visual_unit_f32(visual_hash2(i, CF_LOG_SALT + 4u)) - 0.5f) *
                0.16f;
        const f32 oz = CF_Z +
            (visual_unit_f32(visual_hash2(i, CF_LOG_SALT + 5u)) - 0.5f) *
                0.16f;
        const f32 len1 = len * 0.58f;
        const f32 len2 = len * 0.42f;
        f32 wx, wz;

        s2_local_to_world(ox, oz, yaw_deg, -len * 0.21f, 0.0f, &wx, &wz);
        platform_mesh_prism(ctx, wx, y, wz, yaw_deg, len1, th, 6u,
                            bark_tint);
        s2_local_to_world(ox, oz, yaw_deg, len * 0.29f, 0.0f, &wx, &wz);
        platform_mesh_prism(ctx, wx, y, wz, yaw_deg, len2, th * 0.70f, 6u,
                            s2_tex_tint(VISUAL_ROLE_BARK, 40u));

        /* Charred end caps. */
        platform_mesh_bind(ctx, PLATFORM_TEX_ASH);
        s2_local_to_world(ox, oz, yaw_deg, -len * 0.5f - 0.012f, 0.0f,
                          &wx, &wz);
        platform_mesh_prism(ctx, wx, y, wz, yaw_deg, 0.045f, th * 0.92f,
                            6u, char_tint);
        s2_local_to_world(ox, oz, yaw_deg, len * 0.5f + 0.012f, 0.0f,
                          &wx, &wz);
        platform_mesh_prism(ctx, wx, y, wz, yaw_deg, 0.045f, th * 0.64f,
                            6u, char_tint);
        platform_mesh_bind(ctx, PLATFORM_TEX_BARK);
    }

    /* Small warm coal faces nestled in the log crossing. */
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    for (u32 i = 0u; i < 4u; i++) {
        const u32 h = visual_hash2(i, CF_LOG_SALT + 0x400u);
        const f32 a = (f32)i * 1.5707963f +
                      (visual_unit_f32(h) - 0.5f) * 0.8f;
        const f32 rad = 0.15f +
            0.22f * visual_unit_f32(visual_hash2(i, CF_LOG_SALT + 0x500u));
        const f32 x = CF_X + cosf(a) * rad;
        const f32 z = CF_Z + sinf(a) * rad;
        const f32 y = 0.30f +
            0.05f * visual_unit_f32(visual_hash2(i, CF_LOG_SALT + 0x600u));
        const f32 yaw = visual_unit_f32(
                            visual_hash2(i, CF_LOG_SALT + 0x700u)) * 360.0f;
        const u32 col = (i & 1u)
            ? coal_tint
            : s2_with_alpha(visual_mix_rgba(coal_tint, 0xFFFFFFFFu, 110u),
                            255u);
        platform_mesh_box(ctx, x, y, z, yaw,
                          0.16f + 0.04f * (f32)(i & 1u), 0.045f,
                          0.11f + 0.03f * (f32)((i >> 1) & 1u), col);
    }
}

/* ---- Campfire smoke (alpha pass) --------------------------------------- */

void platform_models_campfire_smoke(PlatformDrawCtx *ctx, f32 intensity) {
    if (ctx == NULL || !ctx->textured)
        return;
    const f32 inten = s2_clamp01(intensity);
    const f32 smoke_level = 0.45f + 0.55f * inten;
    platform_mesh_bind(ctx, PLATFORM_TEX_SMOKE);
    const u32 tint = visual_color(VISUAL_ROLE_SMOKE);

    for (u32 i = 0u; i < CF_SMOKE_COUNT; i++) {
        const u32 h0 = visual_hash2(i, CF_SMOKE_SALT);
        const u32 h1 = visual_hash2(i, CF_SMOKE_SALT + 1u);
        const u32 h3 = visual_hash2(i, CF_SMOKE_SALT + 3u);
        const u32 rate = 80u + (u32)(visual_unit_f32(h3) * 60.0f);
        const u32 phase = ((u32)(visual_unit_f32(h0) * 65535.0f) +
                           ctx->anim_tick * rate) & 0xFFFFu;
        const f32 life = (f32)phase / 65536.0f;
        const f32 y = 2.02f + life * 3.35f;
        const f32 ang = visual_unit_f32(h1) * (2.0f * S2_PI) + life * 1.5f;
        const f32 radius = 0.18f + 0.68f * life;
        const f32 sway = 0.10f *
            (f32)visual_sin_q15(ctx->anim_tick * 0x00100000u +
                                i * 0x02000000u) / 32768.0f;
        const f32 x = CF_X + cosf(ang) * radius + sway;
        const f32 z = CF_Z + sinf(ang) * radius - sway * 0.7f;
        const f32 half = (0.62f + 1.05f * life) * (0.85f + 0.15f * inten);
        const f32 fade_in = (life < 0.15f) ? (life / 0.15f) : 1.0f;
        const f32 fade_out = 1.0f - life;
        const f32 fade = fade_in * fade_out * (0.55f + 0.45f * fade_out);
        u32 alpha = (u32)(180.0f * smoke_level * fade);
        if (alpha > 255u)
            alpha = 255u;
        if (alpha == 0u)
            continue;
        platform_mesh_billboard(ctx, x, y, z, half, tint, alpha);
    }
}

/* ---- Campfire additive (flames, embers, halo) -------------------------- */

void platform_models_campfire_additive(PlatformDrawCtx *ctx, f32 intensity) {
    if (ctx == NULL || !ctx->textured)
        return;
    const f32 inten = s2_clamp01(intensity);
    const f32 dim = 0.55f + 0.45f * inten;       /* coherent low-ember floor */
    const f32 alpha_scale = 0.45f + 0.55f * inten;

    /* Four layered angular flame cutouts (texture is a white silhouette). */
    static const VisualRole k_flame_roles[CF_FLAME_LAYERS] = {
        VISUAL_ROLE_FIRE_ORANGE, VISUAL_ROLE_FIRE_ORANGE,
        VISUAL_ROLE_FIRE_AMBER, VISUAL_ROLE_FIRE_CORE
    };
    static const f32 k_flame_half[CF_FLAME_LAYERS] = {
        0.80f, 0.66f, 0.50f, 0.34f
    };
    static const f32 k_flame_alpha[CF_FLAME_LAYERS] = {
        95.0f, 72.0f, 68.0f, 78.0f
    };
    platform_mesh_bind(ctx, PLATFORM_TEX_FLAME);
    for (u32 i = 0u; i < CF_FLAME_LAYERS; i++) {
        const f32 f = visual_flicker01(ctx->anim_tick, CF_FLAME_SALT + i * 17u);
        const f32 half = k_flame_half[i] * (0.74f + 0.26f * dim) *
                         (0.86f + 0.24f * f);
        const f32 ox = (f - 0.5f) * 0.14f * (1.0f - 0.18f * (f32)i);
        const f32 oz = ((f32)i - 1.5f) * 0.012f;
        const f32 y = 0.23f + half * 1.02f + 0.015f * (f32)i;
        u32 alpha = (u32)((k_flame_alpha[i] * (0.82f + 0.18f * f)) *
                          alpha_scale);
        if (alpha > 255u)
            alpha = 255u;
        platform_mesh_billboard(ctx, CF_X + ox, y, CF_Z + oz, half,
                                visual_color(k_flame_roles[i]), alpha);
    }

    /* Faceted hot core (two nested tapered prisms, unlit additive). */
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    {
        const f32 cf = visual_flicker01(ctx->anim_tick, CF_CORE_SALT);
        const f32 core_h = (0.62f + 0.10f * cf) * dim;
        const u32 core_a = (u32)((95.0f + 40.0f * cf) * alpha_scale);
        platform_mesh_frustum(ctx, CF_X, 0.55f, CF_Z,
                              45.0f + (f32)ctx->anim_tick * 2.0f,
                              0.26f, core_h, 0.26f, 0.38f, 5u,
                              s2_with_alpha(
                                  visual_color(VISUAL_ROLE_FIRE_AMBER),
                                  core_a));
        platform_mesh_frustum(ctx, CF_X, 0.53f, CF_Z,
                              20.0f - (f32)ctx->anim_tick * 1.5f,
                              0.13f, core_h * 0.70f, 0.13f, 0.30f, 5u,
                              s2_with_alpha(visual_color(VISUAL_ROLE_FIRE_CORE),
                                            core_a));
    }

    /* 32 embers on deterministic 16-bit rise loops. */
    platform_mesh_bind(ctx, PLATFORM_TEX_GLOW);
    const f32 ember_level = 0.40f + 0.60f * inten;
    for (u32 i = 0u; i < CF_EMBER_COUNT; i++) {
        const u32 h = visual_hash2(i, CF_EMBER_SALT);
        const u32 h2 = visual_hash2(i, CF_EMBER_SALT + 1u);
        const u32 h3 = visual_hash2(i, CF_EMBER_SALT + 2u);
        const u32 rate = 220u + (u32)(visual_unit_f32(h3) * 280.0f);
        const u32 phase = ((u32)(visual_unit_f32(h) * 65535.0f) +
                           ctx->anim_tick * rate) & 0xFFFFu;
        const f32 life = (f32)phase / 65536.0f;
        const f32 fade = 1.0f - life;
        const f32 radius = 0.14f + 0.58f * visual_unit_f32(h2);
        const f32 y = 0.35f + life * 3.0f;
        const u32 angle = h2 + ctx->anim_tick * 0x00040000u;
        f32 x, z, ox, oz;
        s2_polar_xz(angle, radius, &ox, &oz);
        x = CF_X + ox;
        z = CF_Z + oz;
        u32 alpha = (u32)(fade * fade * 235.0f * ember_level);
        if (alpha > 255u)
            alpha = 255u;
        if (alpha == 0u)
            continue;
        platform_mesh_billboard(ctx, x, y, z, 0.075f + 0.065f * fade,
                                visual_color(VISUAL_ROLE_FIRE_AMBER), alpha);
    }

    /* Two additive glow halo layers, scaled by intensity with a soft floor. */
    {
        const f32 glow = 0.18f + 0.82f * inten;
        const f32 gf = visual_flicker01(ctx->anim_tick, CF_GLOW_SALT);
        const f32 outer_half = 2.55f * (0.82f + 0.18f * inten) *
                               (0.94f + 0.08f * gf);
        u32 a0 = (u32)(105.0f * glow);
        u32 a1 = (u32)(62.0f * glow);
        platform_mesh_billboard(ctx, CF_X, 0.95f, CF_Z, outer_half,
                                visual_color(VISUAL_ROLE_FIRE_ORANGE), a0);
        platform_mesh_billboard(ctx, CF_X, 0.98f, CF_Z,
                                outer_half * 0.56f,
                                visual_color(VISUAL_ROLE_FIRE_AMBER), a1);
    }
}

/* ---- Environment decor -------------------------------------------------- */

static void decor_pine(PlatformDrawCtx *ctx, const DecorInstance *d, u32 idx) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const u8 v = d->variant;
    const u32 tiers = 3u + (u32)(v & 1u);

    platform_mesh_bind(ctx, PLATFORM_TEX_BARK);
    platform_mesh_frustum(ctx, x, 0.52f * s, z, yaw,
                          0.26f * s, 1.04f * s, 0.26f * s, 0.70f, 5u,
                          s2_tex_tint(VISUAL_ROLE_BARK, 25u));

    platform_mesh_bind(ctx, PLATFORM_TEX_PINE);
    const u32 dark = s2_tex_tint(VISUAL_ROLE_PINE_DARK, 38u);
    const u32 light = s2_tex_tint(VISUAL_ROLE_PINE_LIGHT, 42u);
    for (u32 t = 0u; t < 4u; t++) {
        if (t >= tiers)
            break;
        const f32 w = (1.18f - 0.24f * (f32)t) * s;
        const f32 h = (0.66f - 0.04f * (f32)t) * s;
        const f32 y = (1.02f + 0.38f * (f32)t) * s;
        const f32 tyaw = yaw + (f32)t * 27.0f + (f32)v * 13.0f;
        const u32 col = (t < 2u) ? dark : light;
        platform_mesh_frustum(ctx, x, y, z, tyaw,
                              w, h, w, 0.44f - 0.03f * (f32)t, 6u, col);
    }
    (void)idx;
}

static void decor_bush(PlatformDrawCtx *ctx, const DecorInstance *d, u32 idx) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const u32 lumps = 2u + (u32)(d->variant & 1u);
    const u32 col_a = s2_tex_tint(VISUAL_ROLE_PINE_DARK, 45u);
    const u32 col_b = s2_tex_tint(VISUAL_ROLE_PINE_LIGHT, 45u);

    platform_mesh_bind(ctx, PLATFORM_TEX_PINE);
    for (u32 l = 0u; l < 3u; l++) {
        if (l >= lumps)
            break;
        const u32 h = visual_hash2(idx, 0x7100u + l * 13u);
        const f32 ox = (l == 0u) ? 0.0f :
            ((l == 1u) ? 0.22f : -0.20f) * s *
                (0.8f + 0.4f * visual_unit_f32(h));
        const f32 oz = (l == 0u) ? 0.0f :
            ((l == 1u) ? -0.15f : 0.18f) * s;
        const f32 sc = (l == 0u) ? 1.0f : (0.64f + 0.16f * (f32)l * 0.5f);
        platform_mesh_rock(ctx, x + ox, (0.25f + 0.07f * (f32)l) * s,
                           z + oz, yaw + (f32)l * 33.0f,
                           0.68f * sc * s, 0.48f * sc * s, 0.62f * sc * s,
                           (idx << 4) ^ (0x7200u + l),
                           (l & 1u) ? col_b : col_a);
    }
}

static void decor_rock(PlatformDrawCtx *ctx, const DecorInstance *d, u32 idx) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const u32 n = 1u + (u32)(d->variant % 3u);
    const u32 col_a = s2_tex_tint(VISUAL_ROLE_ENEMY_STONE, 40u);
    const u32 col_b = s2_tex_tint(VISUAL_ROLE_ENEMY_STONE_DARK, 40u);

    platform_mesh_bind(ctx, PLATFORM_TEX_STONE);
    for (u32 k = 0u; k < 3u; k++) {
        if (k >= n)
            break;
        const u32 h = visual_hash2(idx, 0x7300u + k * 17u);
        const f32 ox = (k == 0u) ? 0.0f :
            ((k == 1u) ? 0.28f : -0.25f) * s;
        const f32 oz = (k == 0u) ? 0.0f :
            ((k == 1u) ? 0.16f : -0.18f) * s;
        const f32 sc = (k == 0u) ? 1.0f : (0.55f + 0.10f * (f32)k);
        platform_mesh_rock(ctx, x + ox, 0.25f * sc * s, z + oz,
                           yaw + (f32)k * 47.0f,
                           0.64f * sc * s, 0.48f * sc * s,
                           0.56f * sc * s,
                           (idx << 5) ^ (0x7400u + k),
                           (k == 0u && (h & 1u)) ? col_b : col_a);
    }
}

static void decor_fallen_log(PlatformDrawCtx *ctx, const DecorInstance *d) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const f32 y = 0.19f * s;
    f32 wx, wz;

    platform_mesh_bind(ctx, PLATFORM_TEX_BARK);
    s2_local_to_world(x, z, yaw, -0.26f * s, 0.0f, &wx, &wz);
    platform_mesh_prism(ctx, wx, y, wz, yaw,
                        1.04f * s, 0.34f * s, 7u,
                        s2_tex_tint(VISUAL_ROLE_BARK, 24u));
    s2_local_to_world(x, z, yaw, 0.49f * s, 0.0f, &wx, &wz);
    platform_mesh_prism(ctx, wx, y, wz, yaw,
                        0.56f * s, 0.24f * s, 7u,
                        s2_tex_tint(VISUAL_ROLE_BARK, 36u));

    /* Dark bark end: decor never carries the pale pickable cut cue. */
    platform_mesh_bind(ctx, PLATFORM_TEX_BARK);
    s2_local_to_world(x, z, yaw, 0.79f * s, 0.0f, &wx, &wz);
    platform_mesh_prism(ctx, wx, y, wz, yaw,
                        0.05f * s, 0.225f * s, 7u,
                        s2_tex_tint(VISUAL_ROLE_BARK, 24u));
}

/* M9: distant ridge silhouette — large dark stacked conifer tiers on a trunk.
 * Fog-faded role colour, fixed tier loop, deterministic variant/index jitter. */
static void decor_ridge(PlatformDrawCtx *ctx, const DecorInstance *d, u32 idx) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const u8 v = d->variant;
    const u32 h = visual_hash2(idx, 0x7500u);
    const f32 lean = (visual_unit_f32(h) - 0.5f) * 0.28f * s;
    const u32 dark = visual_color(VISUAL_ROLE_FOREST_RIDGE);
    const u32 mid = visual_mix_rgba(dark,
                                    visual_color(VISUAL_ROLE_PINE_DARK), 70u);
    const u32 hi = visual_mix_rgba(dark,
                                   visual_color(VISUAL_ROLE_PINE_LIGHT), 48u);

    platform_mesh_bind(ctx, PLATFORM_TEX_BARK);
    platform_mesh_frustum(ctx, x, 1.55f * s, z, yaw,
                          0.52f * s, 3.10f * s, 0.52f * s, 0.70f, 5u, dark);

    platform_mesh_bind(ctx, PLATFORM_TEX_PINE);
    for (u32 t = 0u; t < 4u; t++) {
        const f32 w = (4.10f - 0.76f * (f32)t) * s;
        const f32 ht = (1.85f - 0.16f * (f32)t) * s;
        const f32 y = (2.65f + 1.32f * (f32)t) * s;
        const f32 tyaw = yaw + (f32)t * 23.0f + (f32)v * 17.0f;
        const f32 ox = lean * (f32)t * 0.35f;
        const u32 col = (t < 2u) ? dark : (t == 2u ? mid : hi);
        platform_mesh_frustum(ctx, x + ox, y, z, tyaw,
                              w, ht, w, 0.34f - 0.045f * (f32)t, 6u, col);
    }
}

/* M9: low understory fern clump — small fixed-count angled blade fins. */
static void decor_fern(PlatformDrawCtx *ctx, const DecorInstance *d) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const u32 blades = 4u + (u32)(d->variant & 1u);
    const u32 under = visual_color(VISUAL_ROLE_UNDERSTORY);
    const u32 col_a = visual_mix_rgba(under,
                                      visual_color(VISUAL_ROLE_PINE_DARK), 80u);
    const u32 col_b = visual_mix_rgba(under,
                                      visual_color(VISUAL_ROLE_PINE_LIGHT), 60u);

    platform_mesh_bind(ctx, PLATFORM_TEX_PINE);
    for (u32 b = 0u; b < 5u; b++) {
        if (b >= blades)
            break;
        const f32 byaw = yaw + (f32)b * 72.0f + (f32)d->variant * 11.0f;
        f32 wx, wz;
        const f32 reach = 0.14f * s;
        s2_local_to_world(x, z, byaw, reach, 0.0f, &wx, &wz);
        const f32 ht = (0.42f + 0.05f * (f32)((b + d->variant) & 1u)) * s;
        platform_mesh_frustum(ctx, wx, ht * 0.52f, wz, byaw,
                              0.30f * s, ht, 0.055f * s, 0.16f, 4u,
                              (b & 1u) ? col_b : col_a);
    }
}

static void decor_grass(PlatformDrawCtx *ctx, const DecorInstance *d) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const u32 blades = 3u + (u32)(d->variant & 1u);
    const u32 col_a = s2_tex_tint(VISUAL_ROLE_PINE_DARK, 48u);
    const u32 col_b = s2_tex_tint(VISUAL_ROLE_PINE_LIGHT, 48u);

    platform_mesh_bind(ctx, PLATFORM_TEX_PINE);
    for (u32 b = 0u; b < 4u; b++) {
        if (b >= blades)
            break;
        const f32 h = (0.36f + 0.08f * (f32)((b + d->variant) & 1u)) * s;
        const f32 byaw = yaw + (f32)b * 45.0f + (f32)d->variant * 9.0f;
        platform_mesh_frustum(ctx, x, h * 0.50f + 0.01f, z, byaw,
                              0.30f * s, h, 0.045f * s, 0.22f, 4u,
                              (b & 1u) ? col_b : col_a);
    }
}

static void decor_mushroom(PlatformDrawCtx *ctx, const DecorInstance *d) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const u32 stem_col = s2_tex_tint(VISUAL_ROLE_UI_CREAM, 80u);
    const u32 cap_col = s2_tex_tint(VISUAL_ROLE_FIRE_ORANGE,
                                   120u + (u32)d->variant * 18u);

    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    platform_mesh_frustum(ctx, x, 0.16f * s, z, yaw,
                          0.11f * s, 0.32f * s, 0.11f * s, 0.80f, 5u,
                          stem_col);
    platform_mesh_bind(ctx, PLATFORM_TEX_CLOTH);
    platform_mesh_cone(ctx, x, 0.40f * s, z, yaw + (f32)d->variant * 21.0f,
                       0.44f * s, 0.22f * s, 0.44f * s, 6u, cap_col);
}

static void decor_lantern(PlatformDrawCtx *ctx, const DecorInstance *d) {
    const f32 s = d->scale;
    const f32 x = d->x;
    const f32 z = d->z;
    const f32 yaw = d->yaw_deg;
    const u32 frame = s2_tex_tint(VISUAL_ROLE_WOOD_DARK, 35u);
    const u32 frame_hi = s2_tex_tint(VISUAL_ROLE_WOOD, 45u);

    platform_mesh_bind(ctx, PLATFORM_TEX_WOOD_DARK);
    /* Base, tall post and bracket. */
    platform_mesh_box(ctx, x, 0.055f * s, z, yaw,
                      0.28f * s, 0.11f * s, 0.28f * s, frame);
    platform_mesh_frustum(ctx, x, 0.66f * s, z, yaw,
                          0.16f * s, 1.28f * s, 0.16f * s, 0.84f, 4u,
                          frame);
    platform_mesh_box(ctx, x, 1.33f * s, z, yaw + 90.0f,
                      0.34f * s, 0.065f * s, 0.14f * s, frame_hi);

    /* Faceted cage around the warm core. */
    const f32 cy = DECOR_LANTERN_CAGE_Y * s;
    platform_mesh_box(ctx, x, cy - 0.105f * s, z, yaw,
                      0.24f * s, 0.045f * s, 0.24f * s, frame);
    platform_mesh_box(ctx, x, cy + 0.105f * s, z, yaw,
                      0.23f * s, 0.040f * s, 0.23f * s, frame_hi);
    platform_mesh_frustum(ctx, x, cy + 0.165f * s, z, yaw + 45.0f,
                          0.26f * s, 0.095f * s, 0.26f * s, 0.28f, 4u,
                          frame_hi);
    for (u32 k = 0u; k < 4u; k++) {
        const f32 sx = (k < 2u) ? -1.0f : 1.0f;
        const f32 sz = ((k & 1u) == 0u) ? -1.0f : 1.0f;
        f32 wx, wz;
        s2_local_to_world(x, z, yaw, 0.095f * s * sx, 0.095f * s * sz,
                          &wx, &wz);
        platform_mesh_box(ctx, wx, cy, wz, yaw,
                          0.026f * s, 0.19f * s, 0.026f * s, frame);
    }
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    platform_mesh_frustum(ctx, x, cy, z, yaw + 20.0f,
                          0.105f * s, 0.16f * s, 0.105f * s, 0.80f, 5u,
                          visual_color(VISUAL_ROLE_FIRE_AMBER));
}

void platform_models_decor_opaque(PlatformDrawCtx *ctx,
                                  const DecorInstance *decor, u32 count) {
    if (ctx == NULL || decor == NULL || !ctx->textured)
        return;
    if (count > (u32)MAX_DECOR)
        count = (u32)MAX_DECOR;
    for (u32 i = 0u; i < count; i++) {
        const DecorInstance *d = &decor[i];
        if (!d->active)
            continue;
        switch (d->kind) {
        case (u8)DECOR_PINE:
            decor_pine(ctx, d, i);
            break;
        case (u8)DECOR_BUSH:
            decor_bush(ctx, d, i);
            break;
        case (u8)DECOR_ROCK:
            decor_rock(ctx, d, i);
            break;
        case (u8)DECOR_GRASS:
            decor_grass(ctx, d);
            break;
        case (u8)DECOR_MUSHROOM:
            decor_mushroom(ctx, d);
            break;
        case (u8)DECOR_LANTERN:
            decor_lantern(ctx, d);
            break;
        case (u8)DECOR_FALLEN_LOG:
            decor_fallen_log(ctx, d);
            break;
        case (u8)DECOR_FERN:
            decor_fern(ctx, d);
            break;
        case (u8)DECOR_RIDGE:
            decor_ridge(ctx, d, i);
            break;
        default:
            break;
        }
    }
}

void platform_models_decor_glows(PlatformDrawCtx *ctx,
                                 const DecorInstance *decor, u32 count) {
    if (ctx == NULL || decor == NULL || !ctx->textured)
        return;
    if (count > (u32)MAX_DECOR)
        count = (u32)MAX_DECOR;
    platform_mesh_bind(ctx, PLATFORM_TEX_GLOW);
    const u32 col = visual_color(VISUAL_ROLE_FIRE_AMBER);
    for (u32 i = 0u; i < count; i++) {
        const DecorInstance *d = &decor[i];
        if (!d->active || d->kind != (u8)DECOR_LANTERN)
            continue;
        const f32 f = visual_flicker01(ctx->anim_tick,
                                       DECOR_LANTERN_SALT_S2 + i);
        const f32 half = 0.42f * d->scale * (0.90f + 0.20f * f);
        const u32 alpha = (u32)(140.0f + 80.0f * f);
        platform_mesh_billboard(ctx, d->x,
                                DECOR_LANTERN_CAGE_Y * d->scale,
                                d->z, half, col, alpha);
    }
}

/* ---- Pickup props ------------------------------------------------------- */

#define PROP_GLINT_SALT      0x9E3779B9u
#define PROP_HIGHLIGHT_SALT  0x517CC1B7u
#define PROP_STOKE_SALT      0xA24BAED4u
#define PROP_RING_SEGMENTS   12u

/* M9 pickable props: brighter wood faceting, pale PICKUP_CUE cut ends. */
static void prop_draw_segment(PlatformDrawCtx *ctx, const StaticProp *p,
                              u32 i, bool is_log) {
    const f32 yaw = visual_unit_f32(visual_hash2(i, PROP_YAW_SALT_S2)) *
                    360.0f;
    const f32 len = is_log ? (PLATFORM_PROP_LOG_SIZE * 1.15f)
                           : (PLATFORM_PROP_BRANCH_SIZE * 1.20f);
    const f32 th = is_log ? 0.28f : 0.145f;
    const f32 y = is_log ? 0.15f : 0.09f;
    /* Lower tint mix = brighter baked wood, distinct from dark decor bark. */
    const u32 body_col = is_log
        ? s2_tex_tint(VISUAL_ROLE_WOOD, 18u)
        : s2_tex_tint(VISUAL_ROLE_WOOD, 10u);
    const u32 cut_col = visual_color(VISUAL_ROLE_PICKUP_CUE);

    platform_mesh_bind(ctx, is_log ? PLATFORM_TEX_WOOD_DARK : PLATFORM_TEX_WOOD);
    platform_mesh_prism(ctx, p->x, y, p->z, yaw, len, th, 6u, body_col);

    /* Pale cut ends in the dedicated pickup-cue role. */
    platform_mesh_bind(ctx, PLATFORM_TEX_WHITE);
    for (u32 e = 0u; e < 2u; e++) {
        const f32 sign = (e == 0u) ? -1.0f : 1.0f;
        f32 wx, wz;
        s2_local_to_world(p->x, p->z, yaw, sign * (len * 0.5f + 0.012f),
                          0.0f, &wx, &wz);
        platform_mesh_prism(ctx, wx, y, wz, yaw, 0.035f, th * 0.84f, 6u,
                            cut_col);
    }
}

void platform_models_props(PlatformDrawCtx *ctx, const ElephantState *es,
                           const GoldfishContext *gc) {
    (void)gc; /* opaque prop pass is state-only; additive pass reads gc */
    if (ctx == NULL || es == NULL || !ctx->textured)
        return;
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++) {
        const StaticProp *p = &es->static_props[i];
        if (!p->active)
            continue;
        prop_draw_segment(ctx, p, i, p->kind == 1u);
    }
}

/* One deterministic pulsing ring of additive GLOW billboards (fixed count). */
static void prop_draw_ring(PlatformDrawCtx *ctx, f32 x, f32 z, f32 radius,
                           f32 y, f32 half, u32 base_alpha, u32 salt) {
    const f32 pulse = visual_flicker01(ctx->anim_tick, salt);
    const f32 r = radius * (0.94f + 0.12f * pulse);
    const f32 h = half * (0.85f + 0.30f * pulse);
    const u32 col = visual_color(VISUAL_ROLE_FIRE_AMBER);
    const u32 alpha = (u32)((f32)base_alpha * (0.72f + 0.28f * pulse));
    for (u32 k = 0u; k < PROP_RING_SEGMENTS; k++) {
        const u32 phase = (u32)(((u64)k * 0x100000000ULL) /
                                (u64)PROP_RING_SEGMENTS);
        const f32 ox = r * (f32)visual_cos_q15(phase) / 32768.0f;
        const f32 oz = r * (f32)visual_sin_q15(phase) / 32768.0f;
        platform_mesh_billboard(ctx, x + ox, y, z + oz, h, col, alpha);
    }
}

/* Additive pass: one warm pulsing glint per active prop + at most one range
 * target highlight ring (prop target, or campfire ring for STOKE). Read-only
 * over EGM; uses the exact same target helper as the HUD prompt. */
void platform_models_prop_additive(PlatformDrawCtx *ctx,
                                   const ElephantState *es,
                                   const GoldfishContext *gc) {
    if (ctx == NULL || es == NULL || gc == NULL || !ctx->textured)
        return;
    platform_mesh_bind(ctx, PLATFORM_TEX_GLOW);

    const u32 glint_col = visual_mix_rgba(
        visual_color(VISUAL_ROLE_PICKUP_CUE),
        visual_color(VISUAL_ROLE_FIRE_AMBER), 110u);
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++) {
        const StaticProp *p = &es->static_props[i];
        if (!p->active)
            continue;
        const bool is_log = (p->kind == 1u);
        const f32 f = visual_flicker01(ctx->anim_tick,
                                       PROP_GLINT_SALT + i * 131u);
        const f32 half = (is_log ? 0.13f : 0.105f) * (0.82f + 0.36f * f);
        const f32 y = (is_log ? 0.55f : 0.45f) + 0.05f * f;
        const u32 alpha = (u32)(130.0f + 110.0f * f);
        platform_mesh_billboard(ctx, p->x, y, p->z, half, glint_col, alpha);
    }

    WoodInteractTarget target;
    wood_interact_target(es, gc, gc->player.pos_x, gc->player.pos_z, &target);
    if (target.action == (u32)WOOD_ACTION_STOKE) {
        prop_draw_ring(ctx, 0.0f, 0.0f, 1.82f, 0.30f, 0.19f, 190u,
                       PROP_STOKE_SALT);
    } else if (target.prop_index != WOOD_NO_PROP_INDEX &&
               target.prop_index < (u32)MAX_PROPS) {
        /* PICKUP or CARRY FULL (action NONE with selected prop) highlights
         * the selected prop; never more than one target. */
        const bool is_log =
            (es->static_props[target.prop_index].kind == 1u);
        prop_draw_ring(ctx, target.x, target.z, 0.56f,
                       is_log ? 0.22f : 0.16f, 0.15f, 205u,
                       PROP_HIGHLIGHT_SALT + target.prop_index * 131u);
    }
}

/* ---- M3 stoke sparks (additive pass) ----------------------------------- */

void platform_models_sparks(PlatformDrawCtx *ctx, const GoldfishContext *gc) {
    if (ctx == NULL || gc == NULL || !ctx->textured)
        return;
    platform_mesh_bind(ctx, PLATFORM_TEX_GLOW);
    const u32 col = visual_color(VISUAL_ROLE_FIRE_AMBER);
    for (u32 i = 0u; i < (u32)MAX_PARTICLES; i++) {
        const Spark *s = &gc->sparks[i];
        if (!s->active || !(s->life_sec > 0.0f))
            continue;
        platform_mesh_billboard(ctx, s->x, s->y, s->z, PLATFORM_SPARK_SIZE,
                                col, 255u);
    }
}
