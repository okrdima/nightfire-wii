/* platform_mesh.c — M8 fixed faceted primitive emitters (contract §1).
 *
 * Immediate-mode GX emission in world space with local-space yaw/scale
 * transforms. All loops have compile-time bounds and no heap is used.
 */
#include "platform_mesh.h"

#include <gccore.h>
#include <math.h>

#include "visual_motion.h"

#define MESH_PI 3.14159265358979323846f
#define MESH_MAX_SIDES 8u
#define MESH_MAX_ROCK_CORNERS 8u

typedef struct MeshV {
    f32 x, y, z;
} MeshV;

static void mesh_yaw(f32 yaw_deg, f32 *c, f32 *s) {
    const f32 r = yaw_deg * (MESH_PI / 180.0f);
    *c = cosf(r);
    *s = sinf(r);
}

static MeshV mesh_point(f32 ox, f32 oy, f32 oz, f32 c, f32 s,
                        f32 lx, f32 ly, f32 lz) {
    MeshV p;
    p.x = ox + lx * c + lz * s;
    p.y = oy + ly;
    p.z = oz - lx * s + lz * c;
    return p;
}

static void mesh_rot(f32 c, f32 s, f32 nx, f32 ny, f32 nz,
                     f32 *ox, f32 *oy, f32 *oz) {
    *ox = nx * c + nz * s;
    *oy = ny;
    *oz = -nx * s + nz * c;
}

static void mesh_face_normal(MeshV a, MeshV b, MeshV c,
                             f32 *nx, f32 *ny, f32 *nz) {
    const f32 ux = b.x - a.x;
    const f32 uy = b.y - a.y;
    const f32 uz = b.z - a.z;
    const f32 vx = c.x - a.x;
    const f32 vy = c.y - a.y;
    const f32 vz = c.z - a.z;
    f32 x = uy * vz - uz * vy;
    f32 y = uz * vx - ux * vz;
    f32 z = ux * vy - uy * vx;
    const f32 len = sqrtf(x * x + y * y + z * z);
    if (len < 1e-6f) {
        *nx = 0.0f;
        *ny = 1.0f;
        *nz = 0.0f;
        return;
    }
    *nx = x / len;
    *ny = y / len;
    *nz = z / len;
}

static void mesh_emit_vertex(MeshV p, f32 nx, f32 ny, f32 nz,
                             u32 color, f32 u, f32 v) {
    GX_Position3f32(p.x, p.y, p.z);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(color);
    GX_TexCoord2f32(u, v);
}

static u32 mesh_shade_scale(u32 color, u32 scale_q8) {
    const u32 r = ((color >> 24) & 0xFFu) * scale_q8 / 255u;
    const u32 g = ((color >> 16) & 0xFFu) * scale_q8 / 255u;
    const u32 b = ((color >> 8) & 0xFFu) * scale_q8 / 255u;
    const u32 a = color & 0xFFu;
    return (r << 24) | (g << 16) | (b << 8) | a;
}

u32 platform_mesh_shade(u32 color, f32 normal_x, f32 normal_y, f32 normal_z) {
    (void)normal_x;
    (void)normal_z;
    u32 scale;
    if (normal_y >= 0.55f)
        scale = 255u;
    else if (normal_y >= 0.10f)
        scale = 232u;
    else if (normal_y >= -0.35f)
        scale = 198u;
    else
        scale = 158u;
    return mesh_shade_scale(color, scale);
}

void platform_mesh_ctx_init(PlatformDrawCtx *ctx, u32 anim_tick,
                            f32 cx, f32 cy, f32 cz,
                            f32 rx, f32 ry, f32 rz,
                            f32 ux, f32 uy, f32 uz) {
    (void)cx;
    (void)cy;
    (void)cz;
    if (ctx == NULL)
        return;
    ctx->anim_tick = anim_tick;
    ctx->cam_right_x = rx;
    ctx->cam_right_y = ry;
    ctx->cam_right_z = rz;
    ctx->cam_up_x = ux;
    ctx->cam_up_y = uy;
    ctx->cam_up_z = uz;

    /* forward = up x right (right-handed camera basis). */
    f32 fx = uy * rz - uz * ry;
    f32 fy = uz * rx - ux * rz;
    f32 fz = ux * ry - uy * rx;
    f32 len = sqrtf(fx * fx + fy * fy + fz * fz);
    if (len < 1e-5f) {
        fx = 0.0f;
        fy = 0.0f;
        fz = -1.0f;
    } else {
        fx /= len;
        fy /= len;
        fz /= len;
    }
    ctx->cam_fwd_x = fx;
    ctx->cam_fwd_y = fy;
    ctx->cam_fwd_z = fz;
    ctx->bound_tex = PLATFORM_TEX_COUNT;
    ctx->textured = true;
    ctx->walk_phase = 0.0f;
    ctx->player_x = 0.0f;
    ctx->player_z = 0.0f;
}

void platform_mesh_bind(PlatformDrawCtx *ctx, PlatformTexture tex) {
    if (ctx == NULL || !ctx->textured)
        return;
    if (tex >= PLATFORM_TEX_COUNT)
        return;
    if (ctx->bound_tex != tex) {
        platform_textures_bind(tex, false);
        ctx->bound_tex = tex;
    }
}

void platform_mesh_box(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                       f32 yaw_deg, f32 sx, f32 sy, f32 sz, u32 color) {
    if (ctx == NULL || !ctx->textured)
        return;
    const f32 hx = sx * 0.5f;
    const f32 hy = sy * 0.5f;
    const f32 hz = sz * 0.5f;
    f32 c, s;
    mesh_yaw(yaw_deg, &c, &s);

    /* Six faces, 4 vertices each, CCW seen from outside (M7 convention). */
    static const f32 faces[6][4][3] = {
        { {-1, 1,-1}, { 1, 1,-1}, { 1, 1, 1}, {-1, 1, 1} }, /* +Y */
        { {-1,-1, 1}, { 1,-1, 1}, { 1,-1,-1}, {-1,-1,-1} }, /* -Y */
        { {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1} }, /* +Z */
        { { 1,-1,-1}, {-1,-1,-1}, {-1, 1,-1}, { 1, 1,-1} }, /* -Z */
        { { 1,-1, 1}, { 1,-1,-1}, { 1, 1,-1}, { 1, 1, 1} }, /* +X */
        { {-1,-1,-1}, {-1,-1, 1}, {-1, 1, 1}, {-1, 1,-1} }  /* -X */
    };
    static const f32 normals[6][3] = {
        { 0, 1, 0 }, { 0,-1, 0 }, { 0, 0, 1 },
        { 0, 0,-1 }, { 1, 0, 0 }, {-1, 0, 0 }
    };
    static const f32 uvs[4][2] = {
        { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f }
    };

    GX_Begin(GX_QUADS, GX_VTXFMT0, 24u);
    for (u32 f = 0u; f < 6u; f++) {
        f32 nx, ny, nz;
        mesh_rot(c, s, normals[f][0], normals[f][1], normals[f][2],
                 &nx, &ny, &nz);
        const u32 fc = platform_mesh_shade(color, nx, ny, nz);
        for (u32 v = 0u; v < 4u; v++) {
            const MeshV p = mesh_point(x, y, z, c, s,
                                       faces[f][v][0] * hx,
                                       faces[f][v][1] * hy,
                                       faces[f][v][2] * hz);
            mesh_emit_vertex(p, nx, ny, nz, fc, uvs[v][0], uvs[v][1]);
        }
    }
    GX_End();
}

static void mesh_caps(MeshV center, f32 ny_local, const MeshV *ring, u32 n,
                      f32 c, f32 s, u32 color, bool flip) {
    f32 nx, ny, nz;
    mesh_rot(c, s, 0.0f, ny_local, 0.0f, &nx, &ny, &nz);
    const u32 fc = platform_mesh_shade(color, nx, ny, nz);
    for (u32 k = 0u; k < n; k++) {
        const u32 kn = (k + 1u) % n;
        const MeshV a = flip ? ring[kn] : ring[k];
        const MeshV b = flip ? ring[k] : ring[kn];
        mesh_emit_vertex(center, nx, ny, nz, fc, 0.5f, 0.5f);
        mesh_emit_vertex(a, nx, ny, nz, fc, 0.0f, 0.5f);
        mesh_emit_vertex(b, nx, ny, nz, fc, 1.0f, 0.5f);
    }
}

void platform_mesh_frustum(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                           f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                           f32 top_scale, u8 sides, u32 color) {
    if (ctx == NULL || !ctx->textured)
        return;
    if (top_scale <= 0.0f) {
        platform_mesh_cone(ctx, x, y, z, yaw_deg, sx, sy, sz, sides, color);
        return;
    }
    u32 n = (u32)sides;
    if (n < 3u)
        n = 3u;
    if (n > MESH_MAX_SIDES)
        n = MESH_MAX_SIDES;
    const f32 hx0 = sx * 0.5f;
    const f32 hz0 = sz * 0.5f;
    const f32 hx1 = hx0 * top_scale;
    const f32 hz1 = hz0 * top_scale;
    const f32 hy = sy * 0.5f;
    f32 c, s;
    mesh_yaw(yaw_deg, &c, &s);

    MeshV bot[MESH_MAX_SIDES];
    MeshV top[MESH_MAX_SIDES];
    for (u32 k = 0u; k < n; k++) {
        const f32 a = (2.0f * MESH_PI * ((f32)k + 0.5f)) / (f32)n;
        const f32 ca = cosf(a);
        const f32 sa = sinf(a);
        bot[k] = mesh_point(x, y, z, c, s, ca * hx0, -hy, sa * hz0);
        top[k] = mesh_point(x, y, z, c, s, ca * hx1, hy, sa * hz1);
    }

    GX_Begin(GX_QUADS, GX_VTXFMT0, (u16)(n * 4u));
    for (u32 k = 0u; k < n; k++) {
        const u32 kn = (k + 1u) % n;
        const MeshV quad[4] = { bot[k], top[k], top[kn], bot[kn] };
        f32 nx, ny, nz;
        mesh_face_normal(quad[0], quad[1], quad[2], &nx, &ny, &nz);
        const u32 fc = platform_mesh_shade(color, nx, ny, nz);
        static const f32 uvs[4][2] = {
            { 0.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f }
        };
        for (u32 v = 0u; v < 4u; v++)
            mesh_emit_vertex(quad[v], nx, ny, nz, fc, uvs[v][0], uvs[v][1]);
    }
    GX_End();

    const MeshV cbot = mesh_point(x, y, z, c, s, 0.0f, -hy, 0.0f);
    const MeshV ctop = mesh_point(x, y, z, c, s, 0.0f, hy, 0.0f);
    GX_Begin(GX_TRIANGLES, GX_VTXFMT0, (u16)(n * 6u));
    mesh_caps(cbot, -1.0f, bot, n, c, s, color, false);
    mesh_caps(ctop, 1.0f, top, n, c, s, color, true);
    GX_End();
}

void platform_mesh_cone(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                        f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                        u8 sides, u32 color) {
    if (ctx == NULL || !ctx->textured)
        return;
    u32 n = (u32)sides;
    if (n < 3u)
        n = 3u;
    if (n > MESH_MAX_SIDES)
        n = MESH_MAX_SIDES;
    const f32 hx = sx * 0.5f;
    const f32 hz = sz * 0.5f;
    const f32 hy = sy * 0.5f;
    f32 c, s;
    mesh_yaw(yaw_deg, &c, &s);

    MeshV bot[MESH_MAX_SIDES];
    for (u32 k = 0u; k < n; k++) {
        const f32 a = (2.0f * MESH_PI * ((f32)k + 0.5f)) / (f32)n;
        bot[k] = mesh_point(x, y, z, c, s, cosf(a) * hx, -hy, sinf(a) * hz);
    }
    const MeshV apex = mesh_point(x, y, z, c, s, 0.0f, hy, 0.0f);
    const MeshV cbot = mesh_point(x, y, z, c, s, 0.0f, -hy, 0.0f);

    GX_Begin(GX_TRIANGLES, GX_VTXFMT0, (u16)(n * 6u));
    for (u32 k = 0u; k < n; k++) {
        const u32 kn = (k + 1u) % n;
        const MeshV tri[3] = { bot[k], apex, bot[kn] };
        f32 nx, ny, nz;
        mesh_face_normal(tri[0], tri[1], tri[2], &nx, &ny, &nz);
        const u32 fc = platform_mesh_shade(color, nx, ny, nz);
        mesh_emit_vertex(tri[0], nx, ny, nz, fc, 0.0f, 1.0f);
        mesh_emit_vertex(tri[1], nx, ny, nz, fc, 0.5f, 0.0f);
        mesh_emit_vertex(tri[2], nx, ny, nz, fc, 1.0f, 1.0f);
    }
    mesh_caps(cbot, -1.0f, bot, n, c, s, color, false);
    GX_End();
}

void platform_mesh_prism(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                         f32 yaw_deg, f32 length, f32 thickness,
                         u8 sides, u32 color) {
    if (ctx == NULL || !ctx->textured)
        return;
    u32 n = (u32)sides;
    if (n < 3u)
        n = 3u;
    if (n > MESH_MAX_SIDES)
        n = MESH_MAX_SIDES;
    const f32 hl = length * 0.5f;
    const f32 r = thickness * 0.5f;
    f32 c, s;
    mesh_yaw(yaw_deg, &c, &s);

    MeshV left[MESH_MAX_SIDES];
    MeshV right[MESH_MAX_SIDES];
    for (u32 k = 0u; k < n; k++) {
        const f32 a = (2.0f * MESH_PI * (f32)k) / (f32)n;
        const f32 py = cosf(a) * r;
        const f32 pz = sinf(a) * r;
        left[k] = mesh_point(x, y, z, c, s, -hl, py, pz);
        right[k] = mesh_point(x, y, z, c, s, hl, py, pz);
    }

    GX_Begin(GX_QUADS, GX_VTXFMT0, (u16)(n * 4u));
    for (u32 k = 0u; k < n; k++) {
        const u32 kn = (k + 1u) % n;
        const MeshV quad[4] = { left[k], left[kn], right[kn], right[k] };
        f32 nx, ny, nz;
        mesh_face_normal(quad[0], quad[1], quad[2], &nx, &ny, &nz);
        const u32 fc = platform_mesh_shade(color, nx, ny, nz);
        static const f32 uvs[4][2] = {
            { 0.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f }
        };
        for (u32 v = 0u; v < 4u; v++)
            mesh_emit_vertex(quad[v], nx, ny, nz, fc, uvs[v][0], uvs[v][1]);
    }
    GX_End();

    const MeshV cl = mesh_point(x, y, z, c, s, -hl, 0.0f, 0.0f);
    const MeshV cr = mesh_point(x, y, z, c, s, hl, 0.0f, 0.0f);
    f32 nlx, nly, nlz, nrx, nry, nrz;
    mesh_rot(c, s, -1.0f, 0.0f, 0.0f, &nlx, &nly, &nlz);
    mesh_rot(c, s, 1.0f, 0.0f, 0.0f, &nrx, &nry, &nrz);
    const u32 clc = platform_mesh_shade(color, nlx, nly, nlz);
    const u32 crc = platform_mesh_shade(color, nrx, nry, nrz);

    GX_Begin(GX_TRIANGLES, GX_VTXFMT0, (u16)(n * 6u));
    for (u32 k = 0u; k < n; k++) {
        const u32 kn = (k + 1u) % n;
        mesh_emit_vertex(cl, nlx, nly, nlz, clc, 0.5f, 0.5f);
        mesh_emit_vertex(left[kn], nlx, nly, nlz, clc, 0.0f, 0.5f);
        mesh_emit_vertex(left[k], nlx, nly, nlz, clc, 1.0f, 0.5f);

        mesh_emit_vertex(cr, nrx, nry, nrz, crc, 0.5f, 0.5f);
        mesh_emit_vertex(right[k], nrx, nry, nrz, crc, 0.0f, 0.5f);
        mesh_emit_vertex(right[kn], nrx, nry, nrz, crc, 1.0f, 0.5f);
    }
    GX_End();
}

void platform_mesh_wedge(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                         f32 yaw_deg, f32 sx, f32 sy, f32 sz, u32 color) {
    if (ctx == NULL || !ctx->textured)
        return;
    const f32 hx = sx * 0.5f;
    const f32 hy = sy * 0.5f;
    const f32 hz = sz * 0.5f;
    f32 c, s;
    mesh_yaw(yaw_deg, &c, &s);

    const MeshV al = mesh_point(x, y, z, c, s, -hx, -hy, hz);
    const MeshV ar = mesh_point(x, y, z, c, s, hx, -hy, hz);
    const MeshV bl = mesh_point(x, y, z, c, s, -hx, -hy, -hz);
    const MeshV br = mesh_point(x, y, z, c, s, hx, -hy, -hz);
    const MeshV cl = mesh_point(x, y, z, c, s, -hx, hy, -hz);
    const MeshV cr = mesh_point(x, y, z, c, s, hx, hy, -hz);

    const MeshV quads[3][4] = {
        { al, bl, br, ar }, /* bottom */
        { bl, cl, cr, br }, /* back */
        { cl, al, ar, cr }  /* sloped */
    };
    static const f32 uvs[4][2] = {
        { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f }
    };
    GX_Begin(GX_QUADS, GX_VTXFMT0, 12u);
    for (u32 q = 0u; q < 3u; q++) {
        f32 nx, ny, nz;
        mesh_face_normal(quads[q][0], quads[q][1], quads[q][2],
                         &nx, &ny, &nz);
        const u32 fc = platform_mesh_shade(color, nx, ny, nz);
        for (u32 v = 0u; v < 4u; v++)
            mesh_emit_vertex(quads[q][v], nx, ny, nz, fc,
                             uvs[v][0], uvs[v][1]);
    }
    GX_End();

    const MeshV tris[2][3] = {
        { al, cl, bl }, /* -X */
        { ar, br, cr }  /* +X */
    };
    GX_Begin(GX_TRIANGLES, GX_VTXFMT0, 6u);
    for (u32 t = 0u; t < 2u; t++) {
        f32 nx, ny, nz;
        mesh_face_normal(tris[t][0], tris[t][1], tris[t][2], &nx, &ny, &nz);
        const u32 fc = platform_mesh_shade(color, nx, ny, nz);
        mesh_emit_vertex(tris[t][0], nx, ny, nz, fc, 0.0f, 1.0f);
        mesh_emit_vertex(tris[t][1], nx, ny, nz, fc, 0.5f, 0.0f);
        mesh_emit_vertex(tris[t][2], nx, ny, nz, fc, 1.0f, 1.0f);
    }
    GX_End();
}

void platform_mesh_rock(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                        f32 yaw_deg, f32 sx, f32 sy, f32 sz,
                        u32 salt, u32 color) {
    if (ctx == NULL || !ctx->textured)
        return;
    static const f32 base[MESH_MAX_ROCK_CORNERS][3] = {
        {-1,-1,-1}, { 1,-1,-1}, { 1,-1, 1}, {-1,-1, 1},
        {-1, 1,-1}, { 1, 1,-1}, { 1, 1, 1}, {-1, 1, 1}
    };
    static const u8 tris[12][3] = {
        {0,4,5}, {0,5,1}, /* -Z */
        {3,2,6}, {3,6,7}, /* +Z */
        {0,1,2}, {0,2,3}, /* -Y */
        {4,7,6}, {4,6,5}, /* +Y */
        {0,3,7}, {0,7,4}, /* -X */
        {1,5,6}, {1,6,2}  /* +X */
    };
    f32 c, s;
    mesh_yaw(yaw_deg, &c, &s);
    MeshV v[MESH_MAX_ROCK_CORNERS];
    for (u32 i = 0u; i < MESH_MAX_ROCK_CORNERS; i++) {
        const f32 jx = (visual_unit_f32(visual_hash2(salt, 0x100u + i)) -
                        0.5f) * 0.34f;
        const f32 jy = (visual_unit_f32(visual_hash2(salt, 0x200u + i)) -
                        0.5f) * 0.28f;
        const f32 jz = (visual_unit_f32(visual_hash2(salt, 0x300u + i)) -
                        0.5f) * 0.34f;
        v[i] = mesh_point(x, y, z, c, s,
                          (base[i][0] + jx) * sx * 0.5f,
                          (base[i][1] + jy) * sy * 0.5f,
                          (base[i][2] + jz) * sz * 0.5f);
    }
    GX_Begin(GX_TRIANGLES, GX_VTXFMT0, 36u);
    for (u32 t = 0u; t < 12u; t++) {
        const MeshV p0 = v[tris[t][0]];
        const MeshV p1 = v[tris[t][1]];
        const MeshV p2 = v[tris[t][2]];
        f32 nx, ny, nz;
        mesh_face_normal(p0, p1, p2, &nx, &ny, &nz);
        const u32 fc = platform_mesh_shade(color, nx, ny, nz);
        mesh_emit_vertex(p0, nx, ny, nz, fc, 0.0f, 0.0f);
        mesh_emit_vertex(p1, nx, ny, nz, fc, 1.0f, 0.0f);
        mesh_emit_vertex(p2, nx, ny, nz, fc, 0.5f, 1.0f);
    }
    GX_End();
}

void platform_mesh_billboard(PlatformDrawCtx *ctx, f32 x, f32 y, f32 z,
                             f32 half, u32 color, u32 alpha_q8) {
    if (ctx == NULL)
        return;
    const f32 rx = ctx->cam_right_x, ry = ctx->cam_right_y, rz = ctx->cam_right_z;
    const f32 ux = ctx->cam_up_x, uy = ctx->cam_up_y, uz = ctx->cam_up_z;
    const f32 nx = -ctx->cam_fwd_x, ny = -ctx->cam_fwd_y, nz = -ctx->cam_fwd_z;
    if (alpha_q8 > 255u)
        alpha_q8 = 255u;
    const u32 a = ((color & 0xFFu) * alpha_q8) / 255u;
    const u32 c = (color & 0xFFFFFF00u) | (a & 0xFFu);

    GX_Begin(GX_QUADS, GX_VTXFMT0, 4u);
    GX_Position3f32(x - rx * half - ux * half, y - ry * half - uy * half,
                    z - rz * half - uz * half);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(c);
    GX_TexCoord2f32(0.0f, 0.0f);

    GX_Position3f32(x + rx * half - ux * half, y + ry * half - uy * half,
                    z + rz * half - uz * half);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(c);
    GX_TexCoord2f32(1.0f, 0.0f);

    GX_Position3f32(x + rx * half + ux * half, y + ry * half + uy * half,
                    z + rz * half + uz * half);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(c);
    GX_TexCoord2f32(1.0f, 1.0f);

    GX_Position3f32(x - rx * half + ux * half, y - ry * half + uy * half,
                    z - rz * half + uz * half);
    GX_Normal3f32(nx, ny, nz);
    GX_Color1u32(c);
    GX_TexCoord2f32(0.0f, 1.0f);
    GX_End();
}
