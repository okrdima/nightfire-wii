/* main.c — Wii platform entry point: boot sequence + fixed 60 Hz frame loop
 * (contracts/platform-interface.md, research D6/D9).
 *
 * All hardware I/O lives under src/platform/; simulation math and state live
 * in src/core/. This file never assigns ElephantState fields directly — it
 * only calls elephant_state_init / prop_scatter_apply / sim_tick /
 * platform_save_load / platform_save_save_if_best and reads GoldfishContext
 * through platform_render_frame().
 */
#include <gccore.h>
#include <grrlib.h>
#include <grrlib/GRRLIB_private.h> /* GRRLIB_InitSystemFont/ExitSystemFont */
#include <ogc/lwp_watchdog.h>
#include <wiiuse/wpad.h>

#include "elephant_state.h"
#include "goldfish_ctx.h"
#include "platform_audio.h"
#include "platform_input.h"
#include "platform_render.h"
#include "platform_save.h"
#include "prop_scatter.h"
#include "sim.h"

/* Fixed M1 world seed (deterministic session; SC-003). */
#define M1_WORLD_SEED 0x4E465749u

/* Static state instances: Wii homebrew convention, no heap in the frame path. */
static ElephantState g_elephant;
static GoldfishContext g_goldfish;

int main(void) {
    SimInput input = {0};
    f32 accumulator = 0.0f;
    u64 last_time;

    /* Boot order (contracts/platform-interface.md). */
    VIDEO_Init();
    GRRLIB_Init();
    GRRLIB_SetBackgroundColour(PLATFORM_BG_R, PLATFORM_BG_G, PLATFORM_BG_B, PLATFORM_BG_A);

    /* HUD text path (research D5): 0 = system font ready. Any failure puts
     * platform_render_frame on its primitive fuel-bar fallback. */
    const int font_rc = GRRLIB_InitSystemFont();
    platform_render_set_hud_text_ok(font_rc == 0);
    if (font_rc != 0)
        GRRLIB_GeckoPrintf("hud: GRRLIB_InitSystemFont failed (%d)\n", font_rc);

    WPAD_Init();
    WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);

    GRRLIB_Camera3dSettings(0.0f, PLATFORM_CAMERA_HEIGHT, PLATFORM_CAMERA_BACK,
                            0.0f, 1.0f, 0.0f,
                            0.0f, PLATFORM_CAMERA_LOOK_Y, 0.0f);
    GRRLIB_3dMode(0.5f, 60.0f, 62.0f, false, true);

    elephant_state_init(&g_elephant, M1_WORLD_SEED);

    /* M3 session-start scatter (FR-015, contracts/platform-interface.md):
     * one-shot deterministic layout from world_seed; never per tick. */
    prop_scatter_apply(&g_elephant);

    goldfish_ctx_init(&g_goldfish);

    /* M5 persistence (FR-030/031): mount SD once and restore the best time.
     * Missing SD / corrupt file degrades silently to RAM-only records. */
    (void)platform_save_init();
    (void)platform_save_load(&g_elephant);

    /* M4 audio (FR-025): init once before the frame loop. Failure is ignored;
     * every audio call degrades to a silent no-op (graceful degradation). */
    (void)platform_audio_init();

    bool over_committed = false;
    last_time = gettime();

    for (;;) {
        VIDEO_WaitVSync();

        /* Elapsed time drives a fixed-step accumulator; core never reads a clock. */
        const u64 now = gettime();
        const f32 elapsed = (f32)diff_ticks(last_time, now) / (f32)PPC_TIMER_CLOCK;
        last_time = now;
        accumulator += elapsed;

        /* Poll input once per frame; all catch-up ticks consume this sample. */
        platform_input_poll(&input);

        u16 ticks_run = 0u;
        while (ticks_run < (u16)MAX_CATCHUP_TICKS &&
               (accumulator >= SIM_DT_SEC || ticks_run == 0u)) {
            sim_tick(&g_elephant, &g_goldfish, &input);
            ticks_run++;
            if (accumulator >= SIM_DT_SEC)
                accumulator -= SIM_DT_SEC;
            else
                accumulator = 0.0f;
        }

        bool overrun = false;
        if (accumulator >= SIM_DT_SEC) {
            /* Still behind after MAX_CATCHUP_TICKS: drop surplus work. */
            overrun = true;
            accumulator = 0.0f;
        }

        goldfish_record_frame(&g_goldfish, ticks_run, overrun);

        /* Round over (campfire extinguished): persist a strictly better time
         * once (FR-030/032). SD failure still keeps the RAM record. */
        if (!over_committed && g_elephant.campfire_fuel <= 0.0f) {
            over_committed = true;
            (void)platform_save_save_if_best(&g_elephant,
                                             g_elephant.session_time_sec);
        }

        /* M4 audio: read-only consume of core bed intensities + event ring. */
        platform_audio_update(&g_goldfish);

        platform_render_frame(&g_elephant, &g_goldfish);
        GRRLIB_Render(); /* single present point per frame */

        if (input.buttons_held & WPAD_BUTTON_HOME)
            break;
    }

    platform_audio_shutdown();
    GRRLIB_ExitSystemFont(); /* before GRRLIB_Exit() (contract boot order) */
    GRRLIB_Exit();
    return 0;
}
