/* game_flow.h — screen state machine and session lifecycle (M6, FR-039..FR-044).
 *
 * Hardware-free core: no heap, no wall clock, no hardware headers. The flow
 * state is transient Goldfish state (never serialized).
 */
#ifndef NF_CORE_GAME_FLOW_H
#define NF_CORE_GAME_FLOW_H

#include <stdbool.h>

#include "core_types.h"
#include "game_mode.h"
#include "sim.h" /* opaque ElephantState/GoldfishContext typedefs */

typedef enum GameScreen {
    GAME_SCREEN_PLAYING     = 0, /* zero-init default for direct-core tests */
    GAME_SCREEN_MODE_SELECT = 1,
    GAME_SCREEN_PAUSED      = 2,
    GAME_SCREEN_GAME_OVER   = 3
} GameScreen;

#define GAME_PAUSE_ITEM_COUNT    4u
#define GAME_GAMEOVER_ITEM_COUNT 2u

typedef struct GameFlowState {
    u32 screen;          /* GameScreen value                          */
    u32 mode_index;      /* mode-select highlight 0..GAME_MODE_COUNT-1 */
    u32 pause_index;     /* 0..GAME_PAUSE_ITEM_COUNT-1                */
    u32 gameover_index;  /* 0..GAME_GAMEOVER_ITEM_COUNT-1             */
    u8  new_record;      /* 1 if the finished session set a new best  */
    u8  exit_requested;  /* 1 when Exit chosen from pause menu        */
    u8  pad[2];          /* explicit padding; zero from init          */
} GameFlowState;

/* Reset flow to MODE_SELECT, indices 0, flags 0. Does not reset EGM state. */
void game_flow_init(GoldfishContext *gc);

/* Start/restart a session in `mode` (invalid falls back to Survival):
 * preserves es->world_seed and es->best_times[], re-initializes the rest of
 * ElephantState, installs the resolved mode balance preset, resets time/fuel,
 * re-runs prop scatter + enemy spawn, re-inits gc, and sets screen = PLAYING
 * with mode_index = (u32)resolved_mode (other flow fields reset). */
void game_flow_start_session(ElephantState *es, GoldfishContext *gc,
                             GameMode mode);

/* Enter GAME_OVER: sets screen/index, gc->session_over = 1, commits
 * es->session_time_sec into es->best_times[es->mode] via strict
 * save_commit_best, and stores the result in gc->flow.new_record.
 * No-op unless screen == GAME_SCREEN_PLAYING. */
void game_flow_enter_game_over(ElephantState *es, GoldfishContext *gc);

/* Handle one tick of flow/menu input.
 * Returns true when the tick was consumed by flow handling and simulation
 * must NOT run (screen != PLAYING, pause pressed, menu confirm/restart/etc.,
 * including transitions into PLAYING). Returns false only when screen ==
 * PLAYING and no pause was requested. */
bool game_flow_handle_input(ElephantState *es, GoldfishContext *gc,
                            const SimInput *input);

/* Menu metadata for the renderer (never NULL; out-of-range clamps). */
const char *game_flow_pause_item_label(u32 index);
const char *game_flow_gameover_item_label(u32 index);

#endif /* NF_CORE_GAME_FLOW_H */
