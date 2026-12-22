/* game_flow.c — screen state machine and session lifecycle (M6, research D2/D3/D9).
 *
 * Pure C11 over explicit EGM state: no heap, no globals, no wall clock, no
 * hardware headers. Menu strings come from read-only static tables.
 */
#include "game_flow.h"

#include <stddef.h>

#include "elephant_state.h"
#include "goldfish_ctx.h"
#include "prop_scatter.h"
#include "save_codec.h"

static const char *const k_pause_labels[GAME_PAUSE_ITEM_COUNT] = {
    "Resume", "Restart", "Change Mode", "Exit"
};

static const char *const k_gameover_labels[GAME_GAMEOVER_ITEM_COUNT] = {
    "Retry", "Change Mode"
};

static bool mode_is_valid(GameMode mode) {
    return (u32)mode < (u32)GAME_MODE_COUNT;
}

static GameMode resolve_mode(GameMode mode) {
    return mode_is_valid(mode) ? mode : GAME_MODE_SURVIVAL;
}

static u32 wrap_index(u32 index, int delta, u32 count) {
    if (count == 0u)
        return 0u;
    u32 v = index % count;
    if (delta > 0) {
        v = (v + 1u) % count;
    } else if (delta < 0) {
        v = (v + count - 1u) % count;
    }
    return v;
}

void game_flow_init(GoldfishContext *gc) {
    if (gc == NULL)
        return;
    gc->flow.screen = (u32)GAME_SCREEN_MODE_SELECT;
    gc->flow.mode_index = (u32)GAME_MODE_SURVIVAL;
    gc->flow.pause_index = 0u;
    gc->flow.gameover_index = 0u;
    gc->flow.new_record = 0u;
    gc->flow.exit_requested = 0u;
    gc->flow.pad[0] = 0u;
    gc->flow.pad[1] = 0u;
}

void game_flow_start_session(ElephantState *es, GoldfishContext *gc,
                             GameMode mode) {
    if (es == NULL || gc == NULL)
        return;

    const GameMode resolved = resolve_mode(mode);
    const u32 seed = es->world_seed;
    f32 best[GAME_MODE_COUNT];
    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++)
        best[i] = es->best_times[i];

    elephant_state_init(es, seed);
    for (u32 i = 0u; i < (u32)GAME_MODE_COUNT; i++)
        es->best_times[i] = best[i];
    es->mode = resolved;
    es->balance = balance_config_for_mode(resolved);
    es->campfire_fuel = es->balance.fuel_start;

    prop_scatter_apply(es);
    enemy_spawn_apply(es);

    goldfish_ctx_init(gc);
    gc->flow.screen = (u32)GAME_SCREEN_PLAYING;
    gc->flow.mode_index = (u32)resolved;
}

void game_flow_enter_game_over(ElephantState *es, GoldfishContext *gc) {
    if (es == NULL || gc == NULL)
        return;
    if (gc->flow.screen != (u32)GAME_SCREEN_PLAYING)
        return;

    gc->flow.screen = (u32)GAME_SCREEN_GAME_OVER;
    gc->flow.gameover_index = 0u;
    gc->session_over = 1u;
    const bool rec = save_commit_best(es, es->mode, es->session_time_sec);
    gc->flow.new_record = rec ? 1u : 0u;
}

bool game_flow_handle_input(ElephantState *es, GoldfishContext *gc,
                            const SimInput *input) {
    if (es == NULL || gc == NULL || input == NULL)
        return true;
    const u32 down = input->buttons_down;

    switch (gc->flow.screen) {
    case GAME_SCREEN_MODE_SELECT:
        if ((down & SIM_BUTTON_UP) != 0u)
            gc->flow.mode_index = wrap_index(gc->flow.mode_index, -1,
                                             (u32)GAME_MODE_COUNT);
        if ((down & SIM_BUTTON_DOWN) != 0u)
            gc->flow.mode_index = wrap_index(gc->flow.mode_index, +1,
                                             (u32)GAME_MODE_COUNT);
        if ((down & SIM_BUTTON_INTERACT) != 0u) {
            game_flow_start_session(es, gc,
                                    (GameMode)gc->flow.mode_index);
        }
        return true;

    case GAME_SCREEN_PLAYING:
        if ((down & SIM_BUTTON_PAUSE) != 0u) {
            gc->flow.screen = (u32)GAME_SCREEN_PAUSED;
            gc->flow.pause_index = 0u;
            return true;
        }
        return false;

    case GAME_SCREEN_PAUSED:
        /* PAUSE edge handled before A while paused (contract). */
        if ((down & SIM_BUTTON_PAUSE) != 0u) {
            gc->flow.screen = (u32)GAME_SCREEN_PLAYING;
            return true;
        }
        if ((down & SIM_BUTTON_UP) != 0u)
            gc->flow.pause_index = wrap_index(gc->flow.pause_index, -1,
                                              GAME_PAUSE_ITEM_COUNT);
        if ((down & SIM_BUTTON_DOWN) != 0u)
            gc->flow.pause_index = wrap_index(gc->flow.pause_index, +1,
                                              GAME_PAUSE_ITEM_COUNT);
        if ((down & SIM_BUTTON_INTERACT) != 0u) {
            switch (gc->flow.pause_index) {
            case 0u: /* Resume */
                gc->flow.screen = (u32)GAME_SCREEN_PLAYING;
                break;
            case 1u: /* Restart */
                game_flow_start_session(es, gc, es->mode);
                break;
            case 2u: /* Change Mode */
                gc->flow.screen = (u32)GAME_SCREEN_MODE_SELECT;
                gc->flow.mode_index = (u32)es->mode;
                break;
            case 3u: /* Exit */
                gc->flow.exit_requested = 1u;
                break;
            default:
                break;
            }
        }
        return true;

    case GAME_SCREEN_GAME_OVER:
        if ((down & SIM_BUTTON_UP) != 0u)
            gc->flow.gameover_index = wrap_index(gc->flow.gameover_index, -1,
                                                 GAME_GAMEOVER_ITEM_COUNT);
        if ((down & SIM_BUTTON_DOWN) != 0u)
            gc->flow.gameover_index = wrap_index(gc->flow.gameover_index, +1,
                                                 GAME_GAMEOVER_ITEM_COUNT);
        if ((down & SIM_BUTTON_INTERACT) != 0u) {
            if (gc->flow.gameover_index == 0u) { /* Retry */
                game_flow_start_session(es, gc, es->mode);
            } else { /* Change Mode */
                gc->flow.screen = (u32)GAME_SCREEN_MODE_SELECT;
                gc->flow.mode_index = (u32)es->mode;
            }
        }
        return true;

    default:
        /* Unknown screen: freeze until reset. */
        return true;
    }
}

const char *game_flow_pause_item_label(u32 index) {
    if (index >= GAME_PAUSE_ITEM_COUNT)
        index = GAME_PAUSE_ITEM_COUNT - 1u;
    return k_pause_labels[index];
}

const char *game_flow_gameover_item_label(u32 index) {
    if (index >= GAME_GAMEOVER_ITEM_COUNT)
        index = GAME_GAMEOVER_ITEM_COUNT - 1u;
    return k_gameover_labels[index];
}
