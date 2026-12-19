/* platform_render.c — GRRLIB 3D scene: ground plane + player cube + lights. */
#include "platform_render.h"

#include <grrlib.h>

#define GROUND_COLOR  0x1D2A1EFFu /* low-poly night grass, RGBA */
#define PLAYER_COLOR  0xFF8A3CFFu /* warm player cube, RGBA     */
#define AMBIENT_LIGHT 0x30343CFFu /* cool night ambient, RGBA   */
#define DIFFUSE_LIGHT 0xFFF4E0FFu /* campfire warm diffuse, RGBA */

void platform_render_frame(const GoldfishContext *gc) {
    const f32 px = gc->player.pos_x;
    const f32 pz = gc->player.pos_z;
    const f32 yaw = gc->player.yaw;
    const f32 ground_size = PLATFORM_GROUND_HALF_EXTENT * 2.0f;

    if (gc->visible_count == 0u)
        return;

    /* Chase camera fixed behind/above the player, looking at the player. */
    GRRLIB_Camera3dSettings(px, PLATFORM_CAMERA_HEIGHT, pz + PLATFORM_CAMERA_BACK,
                            0.0f, 1.0f, 0.0f,
                            px, PLATFORM_CAMERA_LOOK_Y, pz);

    /* GRRLIB_3dMode() rebuilds _GRR_view from the camera set above and enables
     * the normal attribute that GRRLIB's primitives always emit (GX_Normal3f32).
     * Leaving normalmode off desyncs the GX vertex stream -> FIFO corruption. */
    GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, true);

    /* Campfire-origin lighting: M2's fuel-driven intensity edits this line. */
    GRRLIB_SetLightAmbient(AMBIENT_LIGHT);
    GRRLIB_SetLightDiff(0u, (guVector){0.0f, 1.0f, 0.0f}, 500.0f, 1.0f, DIFFUSE_LIGHT);

    /* Ground plane at y=0 (60×60 clearing): DrawTessPanel emits an XY panel, so
     * rotate it -90° about X to lay it flat with its normal pointing up (+Y). */
    GRRLIB_ObjectView(0.0f, 0.0f, 0.0f, -90.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
    GRRLIB_DrawTessPanel(ground_size, 1.0f, ground_size, 1.0f, true, GROUND_COLOR);

    /* Player cube: M1 visible set is the player (entity id 0) only. */
    GRRLIB_ObjectView(px, PLATFORM_PLAYER_Y, pz, 0.0f, yaw, 0.0f, 1.0f, 1.0f, 1.0f);
    GRRLIB_DrawCube(PLATFORM_PLAYER_CUBE_SIZE, true, PLAYER_COLOR);
}
