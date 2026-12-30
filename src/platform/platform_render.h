/* platform_render.h — Emberlight Low-Poly scene + pixel-UI overlay built from
 * read-only core state (M7 contracts/platform-interface.md §1, layered on the
 * M6 contract). Platform → core dependency direction only: this layer never
 * assigns to ElephantState or GoldfishContext, never computes fuel/time/best
 * arithmetic, and never advances the simulation.
 */
#ifndef NF_PLATFORM_RENDER_H
#define NF_PLATFORM_RENDER_H

#include <stdbool.h>

#include "elephant_state.h"
#include "goldfish_ctx.h"

/* M1/M9 night palette + scene geometry (named; no magic numbers in draw code). */
#define PLATFORM_BG_R 0x05u
#define PLATFORM_BG_G 0x08u
#define PLATFORM_BG_B 0x12u
#define PLATFORM_BG_A 0xFFu

#define PLATFORM_GROUND_HALF_EXTENT 30.0f
/* M9 visual-only ground/backdrop extent seats ridge bases (playable bounds
 * remain PLATFORM_GROUND_HALF_EXTENT = 30.0f). */
#define PLATFORM_GROUND_VISUAL_HALF_EXTENT 44.0f
#define PLATFORM_PLAYER_CUBE_SIZE   1.0f
#define PLATFORM_PLAYER_Y           0.5f
#define PLATFORM_CAMERA_HEIGHT      7.2f
#define PLATFORM_CAMERA_BACK        10.8f
#define PLATFORM_CAMERA_LOOK_Y      0.65f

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

/* M7 Emberlight layout constants (data-model §8; 640×480 pixel UI). */
#define PLATFORM_HUD_FUEL_BAR_X   200
#define PLATFORM_HUD_FUEL_BAR_Y   18
#define PLATFORM_HUD_FUEL_BAR_H   14
#define PLATFORM_COMPASS_CX       320
#define PLATFORM_COMPASS_CY       432
#define PLATFORM_COMPASS_SIZE     10
#define PLATFORM_MENU_PANEL_X     120
#define PLATFORM_MENU_PANEL_Y     72
#define PLATFORM_MENU_PANEL_W     400
#define PLATFORM_MENU_PANEL_H     336
#define PLATFORM_MENU_TITLE_Y     92
#define PLATFORM_MENU_CARD_X      150
#define PLATFORM_MENU_CARD_Y0     148
#define PLATFORM_MENU_CARD_W      340
#define PLATFORM_MENU_CARD_H      72
#define PLATFORM_MENU_CARD_STEP   82
#define PLATFORM_PAUSE_PANEL_X    170
#define PLATFORM_PAUSE_PANEL_Y    120
#define PLATFORM_PAUSE_PANEL_W    300
#define PLATFORM_PAUSE_PANEL_H    240
#define PLATFORM_GAMEOVER_PANEL_X 150
#define PLATFORM_GAMEOVER_PANEL_Y 84
#define PLATFORM_GAMEOVER_PANEL_W 340
#define PLATFORM_GAMEOVER_PANEL_H 312

/* Records whether GRRLIB_InitSystemFont() succeeded (0). When false only the
 * debug overlay degrades; the shipping pixel UI uses the baked atlas. */
void platform_render_set_hud_text_ok(bool ok);

/* Boot-time setup: static textures, UI atlas, initial camera/decor state.
 * Returns false if the texture/UI path is unavailable; the renderer then
 * degrades to flat palette colours + the primitive HUD bar (contract §8).
 * Never crashes and never draws uninitialized data (FR-061). */
bool platform_render_init(void);

/* Advance presentation by exactly one fixed simulation tick. Called by main.c
 * immediately after each sim_tick(); read-only w.r.t. EGM state. anim_tick
 * only increments while the screen is MODE_SELECT or PLAYING; camera
 * smoothing/decor regeneration are O(1). */
void platform_render_tick(const ElephantState *es, const GoldfishContext *gc);

/* Draw the current scene + overlay from read-only core state. Never advances
 * time, never presents: main.c owns the single GRRLIB_Render() per frame. */
void platform_render_frame(const ElephantState *es, const GoldfishContext *gc);

/* Release static UI/texture descriptors (no heap; marks not-ready). */
void platform_render_shutdown(void);

#endif /* NF_PLATFORM_RENDER_H */
