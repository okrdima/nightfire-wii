/* M6 host tests — game modes, flow, persistence v2, dash/repel, swing
 * interact, and Chill audio (FR-036..FR-047, SC-022..SC-028).
 *
 * Registered from tests/test_main.c via nf_suite_m6_game_modes_flow_run().
 */
#include <math.h>
#include <string.h>

#include "test_harness.h"

#include "audio.h"
#include "balance_config.h"
#include "controls.h"
#include "core_types.h"
#include "elephant_state.h"
#include "game_flow.h"
#include "game_mode.h"
#include "goldfish_ctx.h"
#include "hud_format.h"
#include "prop_scatter.h"
#include "save_codec.h"
#include "sim.h"
#include "wood_gathering.h"

static SimInput zero_input(void) {
    SimInput in;
    memset(&in, 0, sizeof in);
    return in;
}

static void start_playing(ElephantState *es, GoldfishContext *gc, GameMode mode,
                          u32 seed) {
    elephant_state_init(es, seed);
    goldfish_ctx_init(gc);
    game_flow_start_session(es, gc, mode);
}

static void clear_props(ElephantState *es) {
    memset(es->static_props, 0, sizeof es->static_props);
}

static void add_prop(ElephantState *es, u32 slot, f32 x, f32 z, u16 kind) {
    es->static_props[slot].x = x;
    es->static_props[slot].z = z;
    es->static_props[slot].kind = kind;
    es->static_props[slot].active = 1u;
}

static void disable_enemies(ElephantState *es) {
    for (u32 i = 0u; i < (u32)MAX_ENEMIES; i++)
        es->enemies[i].alive = 0u;
}

static u32 count_cue(const GoldfishContext *gc, u32 cue, u32 after_seq,
                     u64 *out_tick) {
    AudioEvent ev[MAX_AUDIO_EVENTS];
    const u32 n = audio_events_after(gc, after_seq, ev, MAX_AUDIO_EVENTS);
    u32 count = 0u;
    for (u32 i = 0u; i < n; i++) {
        if (ev[i].cue == cue) {
            count++;
            if (out_tick != NULL)
                *out_tick = ev[i].tick;
        }
    }
    return count;
}

/* ---- Mode presets & metadata (US1, FR-036..FR-040) ---------------------- */

TEST(test_mode_presets_and_metadata) {
    const BalanceConfig base = balance_config_default();
    const BalanceConfig survival = balance_config_for_mode(GAME_MODE_SURVIVAL);
    ASSERT_MEM_EQ(&base, &survival, sizeof base);

    const BalanceConfig chill = balance_config_for_mode(GAME_MODE_CHILL);
    ASSERT_EQ_F(0.40f, chill.base_drain_per_sec);
    ASSERT_EQ_F(0.020f, chill.difficulty_factor);
    ASSERT_EQ_U32(0u, chill.enemy_count);
    ASSERT_EQ_F(base.player_speed_units_per_sec,
                chill.player_speed_units_per_sec);
    ASSERT_EQ_F(base.enemy_approach_rate_min, chill.enemy_approach_rate_min);
    ASSERT_EQ_F(base.enemy_approach_rate_max, chill.enemy_approach_rate_max);
    ASSERT_EQ_U32(base.dash_cooldown_ticks, chill.dash_cooldown_ticks);
    ASSERT_EQ_U32(base.theft_protection_ticks, chill.theft_protection_ticks);
    ASSERT_EQ_U32(base.feedback_flash_ticks, chill.feedback_flash_ticks);

    const BalanceConfig hard = balance_config_for_mode(GAME_MODE_HARDCORE);
    ASSERT_EQ_F(1.60f, hard.base_drain_per_sec);
    ASSERT_EQ_F(0.090f, hard.difficulty_factor);
    ASSERT_EQ_U32(10u, hard.enemy_count);
    ASSERT_EQ_F(0.35f, hard.enemy_approach_rate_min);
    ASSERT_EQ_F(2.80f, hard.enemy_approach_rate_max);
    ASSERT_EQ_F(base.fuel_start, hard.fuel_start);
    ASSERT_EQ_F(base.swing_accel_threshold_g, hard.swing_accel_threshold_g);
    ASSERT_EQ_U32(base.theft_protection_ticks, hard.theft_protection_ticks);
    ASSERT_EQ_U32(base.feedback_flash_ticks, hard.feedback_flash_ticks);

    /* Invalid mode resolves to the Survival preset. */
    const BalanceConfig invalid = balance_config_for_mode((GameMode)99);
    ASSERT_MEM_EQ(&base, &invalid, sizeof base);

    const GameModeInfo *s = game_mode_info(GAME_MODE_SURVIVAL);
    const GameModeInfo *c = game_mode_info(GAME_MODE_CHILL);
    const GameModeInfo *h = game_mode_info(GAME_MODE_HARDCORE);
    const GameModeInfo *fallback = game_mode_info((GameMode)-1);
    ASSERT_TRUE(s != NULL && s->name != NULL && s->description != NULL);
    ASSERT_TRUE(c != NULL && c->name != NULL && c->description != NULL);
    ASSERT_TRUE(h != NULL && h->name != NULL && h->description != NULL);
    ASSERT_TRUE(strcmp(s->name, "SURVIVAL") == 0);
    ASSERT_TRUE(strcmp(c->name, "CHILL") == 0);
    ASSERT_TRUE(strcmp(h->name, "HARDCORE") == 0);
    ASSERT_TRUE(strcmp(s->description,
                       "Classic arcade survival. Keep the fire alive.") == 0);
    ASSERT_TRUE(strcmp(c->description,
                       "Relaxed gathering. No shadows, slower burn.") == 0);
    ASSERT_TRUE(strcmp(h->description,
                       "Faster burn and relentless shadows.") == 0);
    ASSERT_TRUE(s != c && c != h && s != h);
    ASSERT_TRUE(fallback == s);
}

TEST(test_mode_tunables_change_drain_and_enemies) {
    ElephantState es_s, es_c, es_h;
    GoldfishContext gc_s, gc_c, gc_h;
    start_playing(&es_s, &gc_s, GAME_MODE_SURVIVAL, 7u);
    start_playing(&es_c, &gc_c, GAME_MODE_CHILL, 7u);
    start_playing(&es_h, &gc_h, GAME_MODE_HARDCORE, 7u);

    ASSERT_EQ_U32(4u, es_s.enemy_count);
    ASSERT_EQ_U32(0u, es_c.enemy_count);
    ASSERT_EQ_U32(10u, es_h.enemy_count);

    /* 60 ticks of idle simulation: Chill burns slowest, Hardcore fastest. */
    SimInput in = zero_input();
    for (int i = 0; i < 60; i++) {
        sim_tick(&es_s, &gc_s, &in);
        sim_tick(&es_c, &gc_c, &in);
        sim_tick(&es_h, &gc_h, &in);
    }
    ASSERT_TRUE(es_c.campfire_fuel > es_s.campfire_fuel);
    ASSERT_TRUE(es_h.campfire_fuel < es_s.campfire_fuel);
    ASSERT_NEAR(99.132797f, es_s.campfire_fuel, 1e-4f);
    ASSERT_NEAR(99.590172f, es_c.campfire_fuel, 1e-4f);
    ASSERT_NEAR(98.355751f, es_h.campfire_fuel, 1e-4f);
}

/* ---- Boot & mode-select flow (US1, FR-037) ------------------------------ */

TEST(test_flow_init_and_mode_select_navigation) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 11u);
    goldfish_ctx_init(&gc);
    /* Zero-init default PLAYING preserves direct-core tests. */
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);

    game_flow_init(&gc);
    ASSERT_EQ_U32(GAME_SCREEN_MODE_SELECT, gc.flow.screen);
    ASSERT_EQ_U32(0u, gc.flow.mode_index);
    ASSERT_EQ_U32(0u, gc.flow.pause_index);
    ASSERT_EQ_U32(0u, gc.flow.gameover_index);
    ASSERT_EQ_U32(0u, gc.flow.new_record);
    ASSERT_EQ_U32(0u, gc.flow.exit_requested);

    const ElephantState es_before = es;
    SimInput in;

    /* UP wraps 0 -> 2 (Hardcore); tick consumed (no simulation). */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_UP;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(2u, gc.flow.mode_index);
    ASSERT_EQ_U32(GAME_SCREEN_MODE_SELECT, gc.flow.screen);
    ASSERT_MEM_EQ(&es_before, &es, sizeof es);

    /* DOWN wraps 2 -> 0. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(0u, gc.flow.mode_index);

    /* DOWN -> 1 (Chill); PAUSE ignored on mode select. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.flow.mode_index);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_MODE_SELECT, gc.flow.screen);
    ASSERT_EQ_U32(1u, gc.flow.mode_index);

    /* A confirms: fresh Chill session starts on this consumed tick. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);
    ASSERT_EQ_U32(1u, gc.flow.mode_index);
    ASSERT_EQ_INT(GAME_MODE_CHILL, (int)es.mode);
    ASSERT_EQ_U32(0u, es.enemy_count);
    ASSERT_EQ_F(0.0f, es.session_time_sec);
    ASSERT_EQ_F(100.0f, es.campfire_fuel);
    ASSERT_EQ_U32(0u, gc.telemetry.tick_index);
    ASSERT_EQ_U32(1u, gc.flow.mode_index);

    /* Next tick simulates. */
    in = zero_input();
    in.move_x = 1.0f;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.telemetry.tick_index);
    ASSERT_TRUE(es.session_time_sec > 0.0f);
    ASSERT_TRUE(gc.player.pos_x > 0.0f);
}

TEST(test_game_flow_labels_non_null_and_clamped) {
    const char *expected_pause[GAME_PAUSE_ITEM_COUNT] = {
        "Resume", "Restart", "Change Mode", "Exit"
    };
    for (u32 i = 0u; i < GAME_PAUSE_ITEM_COUNT; i++) {
        const char *l = game_flow_pause_item_label(i);
        ASSERT_TRUE(l != NULL);
        ASSERT_TRUE(strcmp(l, expected_pause[i]) == 0);
    }
    ASSERT_TRUE(strcmp(game_flow_pause_item_label(999u), "Exit") == 0);

    ASSERT_TRUE(strcmp(game_flow_gameover_item_label(0u), "Retry") == 0);
    ASSERT_TRUE(strcmp(game_flow_gameover_item_label(1u), "Change Mode") == 0);
    ASSERT_TRUE(strcmp(game_flow_gameover_item_label(999u),
                       "Change Mode") == 0);
}

/* ---- Session start/restart resets while preserving records (FR-042) ----- */

TEST(test_start_session_preserves_seed_and_best_times) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x13579BDFu);
    es.best_times[GAME_MODE_SURVIVAL] = 12.5f;
    es.best_times[GAME_MODE_CHILL] = 88.25f;
    es.best_times[GAME_MODE_HARDCORE] = 4.75f;
    goldfish_ctx_init(&gc);

    /* Dirty transient state before start. */
    gc.player.pos_x = 9.0f;
    gc.player.pos_z = -4.0f;
    gc.carried_count = 2u;
    gc.controls.dash_cooldown_ticks = 55u;
    gc.controls.swing_cooldown_ticks = 7u;
    gc.flow.exit_requested = 1u;
    gc.flow.new_record = 1u;

    game_flow_start_session(&es, &gc, GAME_MODE_HARDCORE);

    ASSERT_EQ_U32(0x13579BDFu, es.world_seed);
    ASSERT_EQ_F(12.5f, es.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(88.25f, es.best_times[GAME_MODE_CHILL]);
    ASSERT_EQ_F(4.75f, es.best_times[GAME_MODE_HARDCORE]);
    ASSERT_EQ_INT(GAME_MODE_HARDCORE, (int)es.mode);
    ASSERT_EQ_F(1.60f, es.balance.base_drain_per_sec);
    ASSERT_EQ_U32(10u, es.enemy_count);
    ASSERT_EQ_F(0.0f, es.session_time_sec);
    ASSERT_EQ_F(100.0f, es.campfire_fuel);

    /* Goldfish reset, flow set to PLAYING + resolved mode index. */
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);
    ASSERT_EQ_U32(2u, gc.flow.mode_index);
    ASSERT_EQ_U32(0u, gc.flow.pause_index);
    ASSERT_EQ_U32(0u, gc.flow.gameover_index);
    ASSERT_EQ_U32(0u, gc.flow.new_record);
    ASSERT_EQ_U32(0u, gc.flow.exit_requested);
    ASSERT_EQ_F(0.0f, gc.player.pos_x);
    ASSERT_EQ_F(0.0f, gc.player.pos_z);
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_U32(0u, gc.controls.dash_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.controls.swing_cooldown_ticks);
    ASSERT_EQ_U32(0u, gc.telemetry.tick_index);

    /* Props scattered for the mode/seed: active count equals prop_count. */
    u32 active = 0u;
    for (u32 i = 0u; i < (u32)MAX_PROPS; i++) {
        if (es.static_props[i].active)
            active++;
    }
    ASSERT_EQ_U32(es.balance.prop_count, active);

    /* Invalid mode falls back to Survival. */
    game_flow_start_session(&es, &gc, (GameMode)77);
    ASSERT_EQ_INT(GAME_MODE_SURVIVAL, (int)es.mode);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);
    ASSERT_EQ_U32(0u, gc.flow.mode_index);
    ASSERT_EQ_U32(4u, es.enemy_count);
    const f32 expected_best[GAME_MODE_COUNT] = { 12.5f, 88.25f, 4.75f };
    ASSERT_MEM_EQ(&expected_best[0], es.best_times, sizeof es.best_times);
}

TEST(test_restart_via_pause_resets_session_exactly) {
    ElephantState es, ref_es;
    GoldfishContext gc, ref_gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 0x2468ACE0u);
    start_playing(&ref_es, &ref_gc, GAME_MODE_SURVIVAL, 0x2468ACE0u);

    /* Play 90 ticks, gather some wood, and record a survival best. */
    SimInput in = zero_input();
    for (int i = 0; i < 90; i++)
        sim_tick(&es, &gc, &in);
    es.best_times[GAME_MODE_SURVIVAL] = 33.25f;
    gc.carried_count = 2u;

    /* Pause via Home mask. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE & 0x0080u; /* Home alone */
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);
    ASSERT_EQ_U32(0u, gc.flow.pause_index);

    /* DOWN -> Restart (index 1), A confirms. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.flow.pause_index);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);

    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);
    ASSERT_EQ_U32(0u, gc.flow.mode_index);
    ASSERT_EQ_F(33.25f, es.best_times[GAME_MODE_SURVIVAL]);

    /* Elephant session state matches a fresh same-mode start exactly. */
    ref_es.best_times[GAME_MODE_SURVIVAL] = 33.25f;
    ASSERT_MEM_EQ(&ref_es, &es, sizeof es);
    ASSERT_MEM_EQ(&ref_gc, &gc, sizeof gc);
}

/* ---- Pause / resume / exit (US2, FR-041) -------------------------------- */

TEST(test_pause_freezes_simulation_and_resume_is_exact) {
    ElephantState es, twin_es;
    GoldfishContext gc, twin_gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 0x55AA1234u);
    start_playing(&twin_es, &twin_gc, GAME_MODE_SURVIVAL, 0x55AA1234u);
    clear_props(&es);
    clear_props(&twin_es);
    disable_enemies(&es);
    disable_enemies(&twin_es);
    add_prop(&es, 0u, 0.0f, 0.0f, WOOD_KIND_BRANCH);
    add_prop(&twin_es, 0u, 0.0f, 0.0f, WOOD_KIND_BRANCH);

    /* Advance both in lockstep with movement + aim. */
    SimInput in = zero_input();
    for (int i = 0; i < 40; i++) {
        in.move_x = 0.4f;
        in.move_z = -0.2f;
        in.aim_valid = true;
        in.aim_screen_x = 600.0f + (f32)i;
        in.aim_screen_y = 300.0f;
        sim_tick(&es, &gc, &in);
        sim_tick(&twin_es, &twin_gc, &in);
    }

    const ElephantState es_paused = es;
    const GoldfishContext gc_paused = gc;

    /* Pause via '+' mask: consumed tick, exact pre-pause state preserved. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE & 0x1000u;
    sim_tick(&es, &gc, &in);
    sim_tick(&twin_es, &twin_gc, &in); /* twin also pauses */
    ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);

    GoldfishContext gc_after_pause = gc_paused;
    gc_after_pause.flow = gc.flow; /* only flow fields may change */
    ASSERT_MEM_EQ(&es_paused, &es, sizeof es);
    ASSERT_MEM_EQ(&gc_after_pause, &gc, sizeof gc);

    /* Several ticks while paused: simulation/audio/input/cooldowns frozen. */
    for (int i = 0; i < 10; i++) {
        in = zero_input();
        in.move_x = 0.9f;
        in.move_z = 0.9f;
        in.buttons_down = SIM_BUTTON_DASH;
        in.accel_x = 3.0f;
        in.accel_y = 3.0f;
        in.accel_z = 3.0f;
        sim_tick(&es, &gc, &in);
        sim_tick(&twin_es, &twin_gc, &in);
        ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);
        ASSERT_MEM_EQ(&es_paused, &es, sizeof es);
        ASSERT_MEM_EQ(&gc_after_pause, &gc, sizeof gc);
    }

    /* PAUSE edge resumes (consumed tick); exact pre-pause state kept. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    sim_tick(&twin_es, &twin_gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);
    ASSERT_MEM_EQ(&es_paused, &es, sizeof es);

    /* Next tick advances identically to the never-paused twin. */
    in = zero_input();
    in.move_x = 1.0f;
    in.aim_valid = true;
    in.aim_screen_x = 700.0f;
    in.aim_screen_y = 384.0f;
    sim_tick(&es, &gc, &in);
    sim_tick(&twin_es, &twin_gc, &in);
    ASSERT_MEM_EQ(&es, &twin_es, sizeof es);
    ASSERT_MEM_EQ(&gc, &twin_gc, sizeof gc);
}

TEST(test_pause_menu_navigation_change_mode_and_exit) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_HARDCORE, 99u);
    SimInput in = zero_input();

    /* Pause. */
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);

    /* UP wraps 0 -> 3 (Exit). */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_UP;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(3u, gc.flow.pause_index);

    /* DOWN wraps 3 -> 0. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(0u, gc.flow.pause_index);

    /* Resume via A (consumed tick). */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);

    /* Pause + PAUSE with A also down: PAUSE toggle wins. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE | SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);

    /* Change Mode from pause returns to mode select with current mode. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es, &gc, &in);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(2u, gc.flow.pause_index);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_MODE_SELECT, gc.flow.screen);
    ASSERT_EQ_U32((u32)GAME_MODE_HARDCORE, gc.flow.mode_index);

    /* Start again and choose Exit from pause. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in); /* pause_index 0 */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_UP;
    sim_tick(&es, &gc, &in); /* -> 3 Exit */
    ASSERT_EQ_U32(3u, gc.flow.pause_index);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.flow.exit_requested);
    ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);

    /* Restart item (index 1) from pause starts a fresh same-mode session. */
    ElephantState es2;
    GoldfishContext gc2;
    start_playing(&es2, &gc2, GAME_MODE_CHILL, 5u);
    es2.best_times[GAME_MODE_CHILL] = 55.0f;
    in = zero_input();
    for (int i = 0; i < 30; i++)
        sim_tick(&es2, &gc2, &in);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es2, &gc2, &in);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es2, &gc2, &in);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es2, &gc2, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc2.flow.screen);
    ASSERT_EQ_INT(GAME_MODE_CHILL, (int)es2.mode);
    ASSERT_EQ_F(0.0f, es2.session_time_sec);
    ASSERT_EQ_F(100.0f, es2.campfire_fuel);
    ASSERT_EQ_F(55.0f, es2.best_times[GAME_MODE_CHILL]);
}

/* ---- Game over flow (US2, FR-043) --------------------------------------- */

TEST(test_game_over_transition_new_record_and_freeze) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 0xABCD0011u);
    disable_enemies(&es);
    es.best_times[GAME_MODE_SURVIVAL] = 5.0f;

    /* Run long enough for a non-trivial session time, then near-zero fuel. */
    es.campfire_fuel = 0.01f;
    es.session_time_sec = 42.0f;
    SimInput in = zero_input();
    sim_tick(&es, &gc, &in);

    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);
    ASSERT_EQ_U32(0u, gc.flow.gameover_index);
    ASSERT_EQ_U32(1u, gc.session_over);
    ASSERT_EQ_U32(1u, gc.flow.new_record);
    ASSERT_EQ_F(0.0f, es.campfire_fuel);
    ASSERT_NEAR(42.0f + SIM_DT_SEC, es.session_time_sec, 1e-4f);
    ASSERT_NEAR(42.0f + SIM_DT_SEC,
                es.best_times[GAME_MODE_SURVIVAL], 1e-4f);

    const ElephantState es_over = es;
    const GoldfishContext gc_over = gc;

    /* Further ticks freeze everything, including game-over input with no key. */
    for (int i = 0; i < 20; i++) {
        in = zero_input();
        in.move_x = 0.8f;
        in.buttons_down = SIM_BUTTON_DASH;
        in.accel_x = 2.5f;
        sim_tick(&es, &gc, &in);
        ASSERT_MEM_EQ(&es_over, &es, sizeof es);
        ASSERT_MEM_EQ(&gc_over, &gc, sizeof gc);
    }

    /* Another session ending with a worse time does not overwrite. */
    const f32 recorded = es.best_times[GAME_MODE_SURVIVAL];
    game_flow_start_session(&es, &gc, GAME_MODE_SURVIVAL);
    disable_enemies(&es);
    es.session_time_sec = 1.0f;
    es.campfire_fuel = 0.01f;
    in = zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);
    ASSERT_EQ_U32(0u, gc.flow.new_record);
    ASSERT_NEAR(recorded, es.best_times[GAME_MODE_SURVIVAL], 1e-4f);
}

TEST(test_game_over_retry_and_change_mode) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_HARDCORE, 0x1010u);
    es.best_times[GAME_MODE_HARDCORE] = 1.0f;
    es.session_time_sec = 9.0f;
    es.campfire_fuel = 0.01f;
    disable_enemies(&es);
    SimInput in = zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);
    ASSERT_EQ_U32(1u, gc.flow.new_record);
    const f32 best = es.best_times[GAME_MODE_HARDCORE];
    ASSERT_TRUE(best > 9.0f);

    /* Pause ignored on game over. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);

    /* UP wraps 0 -> 1; DOWN wraps 1 -> 0. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_UP;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.flow.gameover_index);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(0u, gc.flow.gameover_index);

    /* Retry -> fresh Hardcore session preserving the record. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);
    ASSERT_EQ_INT(GAME_MODE_HARDCORE, (int)es.mode);
    ASSERT_EQ_F(0.0f, es.session_time_sec);
    ASSERT_EQ_F(100.0f, es.campfire_fuel);
    ASSERT_EQ_U32(10u, es.enemy_count);
    ASSERT_EQ_U32(0u, gc.flow.new_record);
    ASSERT_EQ_F(best, es.best_times[GAME_MODE_HARDCORE]);

    /* Enter game over again (not a new record), choose Change Mode. */
    es.session_time_sec = 2.0f;
    es.campfire_fuel = 0.01f;
    disable_enemies(&es);
    in = zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);
    ASSERT_EQ_U32(0u, gc.flow.new_record);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_DOWN;
    sim_tick(&es, &gc, &in);
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_MODE_SELECT, gc.flow.screen);
    ASSERT_EQ_U32((u32)GAME_MODE_HARDCORE, gc.flow.mode_index);

    /* enter_game_over is a no-op outside PLAYING. */
    ElephantState es3;
    GoldfishContext gc3;
    start_playing(&es3, &gc3, GAME_MODE_SURVIVAL, 3u);
    gc3.flow.screen = (u32)GAME_SCREEN_PAUSED;
    es3.session_time_sec = 50.0f;
    game_flow_enter_game_over(&es3, &gc3);
    ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc3.flow.screen);
    ASSERT_EQ_U32(0u, gc3.session_over);
    ASSERT_EQ_F(0.0f, es3.best_times[GAME_MODE_SURVIVAL]);
}

TEST(test_chill_reaches_game_over_with_no_enemies) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_CHILL, 0x3333u);
    SimInput in = zero_input();
    es.session_time_sec = 150.0f;
    es.campfire_fuel = 0.01f;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);
    ASSERT_EQ_U32(0u, es.enemy_count);
    ASSERT_EQ_U32(1u, gc.session_over);
    ASSERT_EQ_U32(1u, gc.flow.new_record);
    ASSERT_TRUE(es.best_times[GAME_MODE_CHILL] > 150.0f);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(0.0f, es.best_times[GAME_MODE_HARDCORE]);
}

/* ---- Per-mode save & v1 migration (US3, FR-044) ------------------------- */

TEST(test_m6_per_mode_persistence_and_v1_migration) {
    ElephantState src, dst;
    u8 buf[SAVE_BIN_SIZE];

    elephant_state_init(&src, 1u);
    src.best_times[GAME_MODE_SURVIVAL] = 12.5f;
    src.best_times[GAME_MODE_CHILL] = 240.0f;
    src.best_times[GAME_MODE_HARDCORE] = 3.25f;
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_from_elephant(&src, buf));
    ASSERT_EQ_INT(24, (int)SAVE_BIN_SIZE);
    ASSERT_MEM_EQ("NFW2", buf, 4u);

    elephant_state_init(&dst, 2u);
    ASSERT_EQ_INT(SAVE_OK,
                  (int)save_decode_into_elephant(&dst, buf, sizeof buf));
    ASSERT_EQ_F(12.5f, dst.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(240.0f, dst.best_times[GAME_MODE_CHILL]);
    ASSERT_EQ_F(3.25f, dst.best_times[GAME_MODE_HARDCORE]);

    /* Legacy v1 maps to Survival only. */
    u8 v1[SAVE_BIN_SIZE_V1];
    ASSERT_EQ_INT(SAVE_OK, (int)save_encode_best_time(77.5f, v1));
    dst.best_times[GAME_MODE_CHILL] = 9.0f;
    dst.best_times[GAME_MODE_HARDCORE] = 8.0f;
    ASSERT_EQ_INT(SAVE_OK,
                  (int)save_decode_into_elephant(&dst, v1, sizeof v1));
    ASSERT_EQ_F(77.5f, dst.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(0.0f, dst.best_times[GAME_MODE_CHILL]);
    ASSERT_EQ_F(0.0f, dst.best_times[GAME_MODE_HARDCORE]);

    /* Strict per-mode commit leaves other modes untouched. */
    ASSERT_TRUE(save_commit_best(&dst, GAME_MODE_CHILL, 100.0f));
    ASSERT_FALSE(save_commit_best(&dst, GAME_MODE_CHILL, 100.0f));
    ASSERT_FALSE(save_commit_best(&dst, GAME_MODE_CHILL, 50.0f));
    ASSERT_EQ_F(77.5f, dst.best_times[GAME_MODE_SURVIVAL]);
    ASSERT_EQ_F(100.0f, dst.best_times[GAME_MODE_CHILL]);
}

TEST(test_m6_hud_record_and_mode_best) {
    char buf[HUD_TEXT_BEST];
    hud_format_best(0.0f, buf, sizeof buf);
    ASSERT_TRUE(strcmp(buf, "Best: --:--") == 0);
    hud_format_best(125.0f, buf, sizeof buf);
    ASSERT_TRUE(strcmp(buf, "Best: 02:05") == 0);

    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_CHILL, 4u);
    es.best_times[GAME_MODE_SURVIVAL] = 11.0f;
    es.best_times[GAME_MODE_CHILL] = 67.0f;
    HudSnapshot snap;
    hud_snapshot_build_gc(&es, &gc, &snap);
    ASSERT_TRUE(strcmp(snap.best_text, "Best: 01:07") == 0);
}

/* ---- Dash / repel (US4, FR-045) ----------------------------------------- */

TEST(test_dash_direction_from_stick_yaw_and_clamp) {
    ElephantState es;
    GoldfishContext gc;
    SimInput in;

    /* Stick direction: +X, distance 2.0 (direct controls_tick). */
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 10u);
    in = zero_input();
    in.move_x = 0.8f;
    in.move_z = 0.0f;
    in.buttons_down = 0x0004u; /* B */
    ControlsTickResult r = controls_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, r.dash_triggered);
    ASSERT_EQ_U32(0u, r.swing_triggered);
    ASSERT_EQ_F(2.0f, gc.player.pos_x);
    ASSERT_EQ_F(0.0f, gc.player.pos_z);
    ASSERT_EQ_U32(es.balance.dash_cooldown_ticks,
                  gc.controls.dash_cooldown_ticks);

    /* Facing direction when stick is inside deadzone: yaw = pi/2 -> +X. */
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 10u);
    gc.player.yaw = 1.5707964f;
    in = zero_input();
    in.move_x = 0.1f;
    in.move_z = 0.1f; /* mag 0.1414 <= 0.15 deadzone */
    in.buttons_down = 0x00010000u; /* Nunchuk Z */
    r = controls_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, r.dash_triggered);
    ASSERT_NEAR(2.0f, gc.player.pos_x, 1e-4f);
    ASSERT_NEAR(0.0f, gc.player.pos_z, 1e-4f);

    /* Default yaw 0 faces +Z. Clamped at world_half_size. */
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 10u);
    gc.player.pos_z = es.balance.world_half_size - 1.0f;
    in = zero_input();
    in.buttons_down = 0x0004u;
    r = controls_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, r.dash_triggered);
    ASSERT_EQ_F(es.balance.world_half_size, gc.player.pos_z);
    ASSERT_EQ_F(0.0f, gc.player.pos_x);
}

TEST(test_dash_repel_radius_boundary_and_untouched_enemies) {
    ElephantState es;
    GoldfishContext gc;
    SimInput in;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 21u);
    es.enemy_count = 5u;
    for (u32 i = 0u; i < (u32)MAX_ENEMIES; i++)
        es.enemies[i].alive = 0u;

    /* Post-dash player at (2, 0); X+ dash. */
    es.enemies[0].alive = 1u;
    es.enemies[0].x = 4.0f;  /* d = 2 <= 6, radial push 3 -> x=7 */
    es.enemies[0].z = 0.0f;
    es.enemies[0].approach_rate = 1.25f;
    es.enemies[0].pad[0] = 7u;

    es.enemies[1].alive = 1u;
    es.enemies[1].x = 8.0f;  /* d = 6 exactly, inclusive -> pushed to 11 */
    es.enemies[1].z = 0.0f;

    es.enemies[2].alive = 1u;
    es.enemies[2].x = 8.5f;  /* d = 6.5 > 6 -> untouched */
    es.enemies[2].z = 0.0f;

    es.enemies[3].alive = 0u;
    es.enemies[3].x = 3.0f;  /* dead within radius -> untouched */
    es.enemies[3].z = 0.0f;

    es.enemies[4].alive = 1u;
    es.enemies[4].x = 2.0f;  /* coincident with post-dash player */
    es.enemies[4].z = 0.0f;

    const Enemy dead_before = es.enemies[3];
    const Enemy outside_before = es.enemies[2];
    in = zero_input();
    in.move_x = 1.0f;
    in.buttons_down = 0x0004u;
    ControlsTickResult r = controls_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, r.dash_triggered);

    ASSERT_NEAR(7.0f, es.enemies[0].x, 1e-4f);
    ASSERT_NEAR(0.0f, es.enemies[0].z, 1e-4f);
    ASSERT_EQ_F(1.25f, es.enemies[0].approach_rate);
    ASSERT_EQ_U32(7u, es.enemies[0].pad[0]);

    ASSERT_NEAR(11.0f, es.enemies[1].x, 1e-4f);

    ASSERT_MEM_EQ(&outside_before, &es.enemies[2], sizeof outside_before);
    ASSERT_MEM_EQ(&dead_before, &es.enemies[3], sizeof dead_before);

    /* Coincident pushes along dash direction (+X). */
    ASSERT_NEAR(5.0f, es.enemies[4].x, 1e-4f);
    ASSERT_NEAR(0.0f, es.enemies[4].z, 1e-4f);
}

TEST(test_dash_cooldown_blocks_and_never_queues) {
    ElephantState es;
    GoldfishContext gc;
    SimInput in;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 30u);
    es.enemy_count = 0u;

    in = zero_input();
    in.move_x = 1.0f;
    in.buttons_down = 0x0004u;
    ControlsTickResult r = controls_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, r.dash_triggered);
    ASSERT_EQ_F(2.0f, gc.player.pos_x);
    ASSERT_EQ_U32(120u, gc.controls.dash_cooldown_ticks);

    /* Press repeatedly during cooldown: ignored, not queued. */
    for (u32 i = 0u; i < 119u; i++) {
        in = zero_input();
        in.move_x = 1.0f;
        in.buttons_down = 0x0004u;
        r = controls_tick(&es, &gc, &in);
        ASSERT_EQ_U32(0u, r.dash_triggered);
    }
    ASSERT_EQ_F(2.0f, gc.player.pos_x);
    ASSERT_EQ_U32(1u, gc.controls.dash_cooldown_ticks);

    /* Cooldown reaches zero on this tick: a fresh press triggers. */
    in = zero_input();
    in.move_x = 1.0f;
    in.buttons_down = 0x0004u;
    r = controls_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, r.dash_triggered);
    ASSERT_NEAR(4.0f, gc.player.pos_x, 1e-5f);
    ASSERT_EQ_U32(120u, gc.controls.dash_cooldown_ticks);

    /* Held-only (no edge) never dashes. */
    in = zero_input();
    in.move_x = 1.0f;
    in.buttons_held = 0x0004u;
    r = controls_tick(&es, &gc, &in);
    ASSERT_EQ_U32(0u, r.dash_triggered);
}

TEST(test_dash_wired_through_sim_tick) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 32u);
    for (u32 i = 0u; i < (u32)MAX_ENEMIES; i++)
        es.enemies[i].alive = 0u;
    es.enemy_count = 1u;
    es.enemies[0].alive = 1u;
    es.enemies[0].x = 0.0f;
    es.enemies[0].z = 4.0f; /* post-dash player (0,2): d = 2 in range */
    /* Keep the campfire light radius ~0 so only dash repel moves the enemy;
     * fuel then hits zero and game over fires at the end of the tick. */
    es.campfire_fuel = 0.004f;

    SimInput in = zero_input();
    in.buttons_down = 0x0004u; /* B, no stick: default yaw 0 faces +Z */
    sim_tick(&es, &gc, &in);
    ASSERT_NEAR(2.0f, gc.player.pos_z, 1e-4f);
    ASSERT_EQ_F(0.0f, gc.player.pos_x);
    /* Repelled to z=7, then one enemy_update approach step at rate 2.2 u/s. */
    ASSERT_NEAR(7.0f - 2.2f * SIM_DT_SEC, es.enemies[0].z, 1e-3f);
    ASSERT_EQ_F(0.0f, es.enemies[0].x);
    ASSERT_EQ_U32(120u, gc.controls.dash_cooldown_ticks);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);
}

TEST(test_dash_ignored_while_paused_or_game_over) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 31u);
    disable_enemies(&es);

    SimInput in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);

    in = zero_input();
    in.move_x = 1.0f;
    in.buttons_down = 0x0004u;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_F(0.0f, gc.player.pos_x);
    ASSERT_EQ_U32(0u, gc.controls.dash_cooldown_ticks);

    /* Resume, trigger game over, then dash input is ignored. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    es.campfire_fuel = 0.01f;
    in = zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);

    in = zero_input();
    in.move_x = 1.0f;
    in.buttons_down = 0x0004u;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_F(0.0f, gc.player.pos_x);
    ASSERT_EQ_U32(0u, gc.controls.dash_cooldown_ticks);
}

/* ---- Swing-to-interact (US4, FR-046) ------------------------------------ */

TEST(test_swing_rising_edge_threshold_noise_and_pickup) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 40u);
    disable_enemies(&es);
    clear_props(&es);
    gc.player.pos_x = 10.0f; /* away from the campfire so swing picks up */
    add_prop(&es, 0u, 10.0f, 0.0f, WOOD_KIND_BRANCH);
    add_prop(&es, 1u, 10.5f, 0.0f, WOOD_KIND_BRANCH);

    SimInput in = zero_input();
    /* Rest ~1g and small noise below 1.6g: no trigger, no pickup. */
    for (int i = 0; i < 20; i++) {
        in = zero_input();
        in.accel_x = (i % 2 == 0) ? 0.4f : -0.4f;
        in.accel_y = 1.0f;
        in.accel_z = (i % 3 == 0) ? 0.3f : -0.3f;
        sim_tick(&es, &gc, &in);
        ASSERT_EQ_U32(0u, gc.controls.swing_cooldown_ticks);
    }
    ASSERT_EQ_U32(0u, gc.carried_count);
    ASSERT_EQ_U32(1u, es.static_props[0].active);
    ASSERT_EQ_U32(1u, es.static_props[1].active);

    /* Deliberate swing: magnitude 2.0 >= 1.6 after previous < 1.6. */
    in = zero_input();
    in.accel_y = 2.0f;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32(0u, es.static_props[0].active); /* picked up */
    ASSERT_EQ_U32(1u, es.static_props[1].active);
    ASSERT_EQ_U32(18u, gc.controls.swing_cooldown_ticks);

    /* Sustained high acceleration does not retrigger. */
    for (int i = 0; i < 5; i++) {
        in = zero_input();
        in.accel_y = 2.5f;
        sim_tick(&es, &gc, &in);
    }
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32(1u, es.static_props[1].active);

    /* Return low, then rise again while debounce active: blocked. */
    in = zero_input();
    in.accel_y = 1.0f;
    sim_tick(&es, &gc, &in);
    in = zero_input();
    in.accel_y = 2.5f;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32(1u, es.static_props[1].active);

    /* Wait out debounce with low acceleration, then new rising edge fires. */
    for (int i = 0; i < 20; i++) {
        in = zero_input();
        in.accel_y = 1.0f;
        sim_tick(&es, &gc, &in);
    }
    ASSERT_EQ_U32(0u, gc.controls.swing_cooldown_ticks);
    in = zero_input();
    in.accel_y = 2.0f;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(2u, gc.carried_count);
    ASSERT_EQ_U32(0u, es.static_props[1].active);
}

TEST(test_swing_and_a_same_tick_executes_one_interact) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 41u);
    disable_enemies(&es);
    clear_props(&es);
    add_prop(&es, 0u, 0.0f, 0.0f, WOOD_KIND_BRANCH);
    add_prop(&es, 1u, 0.25f, 0.0f, WOOD_KIND_BRANCH);
    add_prop(&es, 2u, 0.5f, 0.0f, WOOD_KIND_LOG);

    SimInput in = zero_input();
    in.accel_y = 1.0f;
    sim_tick(&es, &gc, &in); /* previous below threshold */

    in = zero_input();
    in.accel_y = 2.0f;
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);

    /* Exactly one pickup despite both A and swing triggering. */
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32(18u, gc.controls.swing_cooldown_ticks);
    u32 inactive = 0u;
    for (u32 i = 0u; i < 3u; i++) {
        if (!es.static_props[i].active)
            inactive++;
    }
    ASSERT_EQ_U32(1u, inactive);
}

TEST(test_swing_ignored_in_pause_game_over_and_menu) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 42u);
    disable_enemies(&es);
    clear_props(&es);
    add_prop(&es, 0u, 0.0f, 0.0f, WOOD_KIND_BRANCH);

    /* Prime low history sample. */
    SimInput in = zero_input();
    in.accel_y = 1.0f;
    sim_tick(&es, &gc, &in);

    /* Pause. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);
    const GoldfishContext paused_gc = gc;
    for (int i = 0; i < 3; i++) {
        in = zero_input();
        in.accel_y = 3.0f;
        sim_tick(&es, &gc, &in);
    }
    ASSERT_MEM_EQ(&paused_gc, &gc, sizeof gc);
    ASSERT_EQ_U32(0u, gc.carried_count);

    /* Game over freezes swing too. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE; /* resume */
    sim_tick(&es, &gc, &in);
    es.campfire_fuel = 0.01f;
    in = zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);
    const GoldfishContext over_gc = gc;
    for (int i = 0; i < 3; i++) {
        in = zero_input();
        in.accel_y = 3.0f;
        sim_tick(&es, &gc, &in);
    }
    ASSERT_MEM_EQ(&over_gc, &gc, sizeof gc);

    /* Mode-select ignores swing. */
    ElephantState es2;
    GoldfishContext gc2;
    elephant_state_init(&es2, 43u);
    goldfish_ctx_init(&gc2);
    game_flow_init(&gc2);
    const GoldfishContext menu_gc = gc2;
    in = zero_input();
    in.accel_y = 3.0f;
    sim_tick(&es2, &gc2, &in);
    ASSERT_MEM_EQ(&menu_gc, &gc2, sizeof gc2);
}

/* ---- Audio: Chill suppression & paused bed freeze (FR-039, FR-041) ----- */

TEST(test_chill_suppresses_enemy_hiss_keeps_other_cues) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_CHILL, 50u);
    clear_props(&es);
    add_prop(&es, 0u, 0.0f, 0.0f, WOOD_KIND_BRANCH);
    es.campfire_fuel = 10.0f; /* below low threshold (15) = tier 3 Survival */

    SimInput in = zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(0u, gc.audio.proximity_tier);
    ASSERT_EQ_F(0.0f, gc.audio.enemy_pressure);
    ASSERT_EQ_U32(0u, count_cue(&gc, (u32)AUDIO_CUE_ENEMY_HISS, 0u, NULL));

    /* Pickup cue still emitted. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_INTERACT;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(1u, gc.carried_count);
    ASSERT_EQ_U32(1u, count_cue(&gc, (u32)AUDIO_CUE_PICKUP, 0u, NULL));

    /* Fire-out one-shot still emitted at game over. */
    es.campfire_fuel = 0.001f;
    in = zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_GAME_OVER, gc.flow.screen);
    ASSERT_EQ_U32(1u, count_cue(&gc, (u32)AUDIO_CUE_FIRE_OUT, 0u, NULL));
    ASSERT_EQ_U32(0u, count_cue(&gc, (u32)AUDIO_CUE_ENEMY_HISS, 0u, NULL));

    /* Same low fuel in Survival does emit a hiss cue. */
    ElephantState ss;
    GoldfishContext gs;
    start_playing(&ss, &gs, GAME_MODE_SURVIVAL, 51u);
    ss.campfire_fuel = 10.0f;
    in = zero_input();
    sim_tick(&ss, &gs, &in);
    ASSERT_EQ_U32(3u, gs.audio.proximity_tier);
    ASSERT_TRUE(count_cue(&gs, (u32)AUDIO_CUE_ENEMY_HISS, 0u, NULL) > 0u);
}

TEST(test_paused_session_emits_no_audio_cues_and_keeps_beds) {
    ElephantState es;
    GoldfishContext gc;
    start_playing(&es, &gc, GAME_MODE_SURVIVAL, 52u);
    clear_props(&es);
    es.campfire_fuel = 10.0f;

    SimInput in = zero_input();
    in.accel_y = 1.0f;
    sim_tick(&es, &gc, &in); /* emits the low-fuel hiss */

    const ElephantState es_before = es;
    const u32 seq_before = gc.audio_event_seq;
    const AudioState audio_before = gc.audio;
    const u32 head_before = gc.input_head;

    /* Pause tick itself must not advance audio. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);
    ASSERT_MEM_EQ(&es_before, &es, sizeof es);
    ASSERT_EQ_U32(seq_before, gc.audio_event_seq);
    ASSERT_MEM_EQ(&audio_before, &gc.audio, sizeof audio_before);
    ASSERT_EQ_U32(head_before, gc.input_head);

    /* Paused ticks with movement/dash/accel emit nothing and stay frozen. */
    for (int i = 0; i < 120; i++) {
        in = zero_input();
        in.move_x = 1.0f;
        in.buttons_down = SIM_BUTTON_DASH;
        in.accel_y = 3.0f;
        sim_tick(&es, &gc, &in);
        ASSERT_EQ_U32(GAME_SCREEN_PAUSED, gc.flow.screen);
        ASSERT_MEM_EQ(&es_before, &es, sizeof es);
        ASSERT_EQ_U32(seq_before, gc.audio_event_seq);
        ASSERT_MEM_EQ(&audio_before, &gc.audio, sizeof audio_before);
        ASSERT_EQ_U32(head_before, gc.input_head);
    }

    /* Resume with PAUSE edge; beds restore and simulation continues. */
    in = zero_input();
    in.buttons_down = SIM_BUTTON_PAUSE;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_U32(GAME_SCREEN_PLAYING, gc.flow.screen);
    in = zero_input();
    sim_tick(&es, &gc, &in);
    ASSERT_TRUE(es.session_time_sec > es_before.session_time_sec);
    ASSERT_TRUE(gc.audio.fire_intensity > 0.0f);
}

void nf_suite_m6_game_modes_flow_run(void) {
    printf("\n[suite] M6 game modes & flow\n");
    RUN_TEST(test_mode_presets_and_metadata);
    RUN_TEST(test_mode_tunables_change_drain_and_enemies);
    RUN_TEST(test_flow_init_and_mode_select_navigation);
    RUN_TEST(test_game_flow_labels_non_null_and_clamped);
    RUN_TEST(test_start_session_preserves_seed_and_best_times);
    RUN_TEST(test_restart_via_pause_resets_session_exactly);
    RUN_TEST(test_pause_freezes_simulation_and_resume_is_exact);
    RUN_TEST(test_pause_menu_navigation_change_mode_and_exit);
    RUN_TEST(test_game_over_transition_new_record_and_freeze);
    RUN_TEST(test_game_over_retry_and_change_mode);
    RUN_TEST(test_chill_reaches_game_over_with_no_enemies);
    RUN_TEST(test_m6_per_mode_persistence_and_v1_migration);
    RUN_TEST(test_m6_hud_record_and_mode_best);
    RUN_TEST(test_dash_direction_from_stick_yaw_and_clamp);
    RUN_TEST(test_dash_repel_radius_boundary_and_untouched_enemies);
    RUN_TEST(test_dash_cooldown_blocks_and_never_queues);
    RUN_TEST(test_dash_wired_through_sim_tick);
    RUN_TEST(test_dash_ignored_while_paused_or_game_over);
    RUN_TEST(test_swing_rising_edge_threshold_noise_and_pickup);
    RUN_TEST(test_swing_and_a_same_tick_executes_one_interact);
    RUN_TEST(test_swing_ignored_in_pause_game_over_and_menu);
    RUN_TEST(test_chill_suppresses_enemy_hiss_keeps_other_cues);
    RUN_TEST(test_paused_session_emits_no_audio_cues_and_keeps_beds);
}
