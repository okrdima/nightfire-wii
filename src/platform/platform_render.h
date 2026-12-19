/* platform_render.h — GRRLIB 3D scene built from the read-only Goldfish state
 * (contracts/platform-interface.md). Platform → core dependency direction only.
 */
#ifndef NF_PLATFORM_RENDER_H
#define NF_PLATFORM_RENDER_H

#include "goldfish_ctx.h"

/* M1 night palette + scene geometry (named; no magic numbers in draw code). */
#define PLATFORM_BG_R 0x06u
#define PLATFORM_BG_G 0x09u
#define PLATFORM_BG_B 0x14u
#define PLATFORM_BG_A 0xFFu

#define PLATFORM_GROUND_HALF_EXTENT 30.0f
#define PLATFORM_PLAYER_CUBE_SIZE   1.0f
#define PLATFORM_PLAYER_Y           0.5f
#define PLATFORM_CAMERA_HEIGHT      8.0f
#define PLATFORM_CAMERA_BACK        12.0f
#define PLATFORM_CAMERA_LOOK_Y      0.5f

/* Render one frame from the (read-only) goldfish context. Never presents:
 * main.c owns the single GRRLIB_Render() per frame. */
void platform_render_frame(const GoldfishContext *gc);

#endif /* NF_PLATFORM_RENDER_H */
