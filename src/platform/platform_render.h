/* platform_render.h — GRRLIB 3D scene + HUD overlay built from read-only core
 * state (contracts/platform-interface.md). Platform → core dependency
 * direction only: this layer never assigns to ElephantState or GoldfishContext.
 */
#ifndef NF_PLATFORM_RENDER_H
#define NF_PLATFORM_RENDER_H

#include <stdbool.h>

#include "elephant_state.h"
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

/* M2 HUD layout (contracts/platform-interface.md). */
#define PLATFORM_HUD_X           24
#define PLATFORM_HUD_Y           24
#define PLATFORM_HUD_LINE_H      30
#define PLATFORM_HUD_FONT_SIZE   20
#define PLATFORM_HUD_COLOR       0xF2E6C8FFu
#define PLATFORM_HUD_BAR_W       240
#define PLATFORM_HUD_BAR_H       12
#define PLATFORM_HUD_CARRIED_Y   438 /* bottom-left carried logs (PRD §5) */

/* M3 prop / spark presentation constants (read-only draw code). */
#define PLATFORM_PROP_BRANCH_SIZE 0.50f
#define PLATFORM_PROP_LOG_SIZE    0.70f
#define PLATFORM_SPARK_SIZE       0.12f

/* M4 enemy shadow silhouettes (FR-026): dark low-poly stacked cubes drawn for
 * every alive enemy regardless of light radius (never culled). */
#define PLATFORM_ENEMY_BODY_SIZE 0.80f
#define PLATFORM_ENEMY_HEAD_SIZE 0.45f
#define PLATFORM_ENEMY_BODY_Y    0.40f
#define PLATFORM_ENEMY_HEAD_Y    1.02f
#define PLATFORM_ENEMY_COLOR     0x0A0A12FFu

/* M6 menu / overlay presentation (read-only core state; no gameplay math). */
#define PLATFORM_SCREEN_W              640
#define PLATFORM_SCREEN_H              480
#define PLATFORM_OVERLAY_DIM_COLOR     0x000000B0u
#define PLATFORM_OVERLAY_SELECT_COLOR  0xFFB84DFFu
#define PLATFORM_OVERLAY_MUTED_COLOR   0xB8A98CFFu
#define PLATFORM_OVERLAY_PANEL_COLOR   0x2A1E1070u
#define PLATFORM_MENU_TITLE_SIZE       28
#define PLATFORM_MENU_ITEM_SIZE        20
#define PLATFORM_MENU_SMALL_SIZE       14
#define PLATFORM_MENU_LINE_H           42

/* Records whether GRRLIB_InitSystemFont() succeeded (0). When false the HUD
 * degrades to a primitive fuel bar instead of drawing garbage/crashing. */
void platform_render_set_hud_text_ok(bool ok);

/* Draw the 3D scene and the HUD overlay from read-only core state.
 * Never presents: main.c owns the single GRRLIB_Render() per frame. */
void platform_render_frame(const ElephantState *es, const GoldfishContext *gc);

#endif /* NF_PLATFORM_RENDER_H */
