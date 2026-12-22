/* US2 — determinism suite (T021, SC-003, quickstart V4).
 *
 * Two ElephantState+GoldfishContext pairs built from identical seeds, driven
 * through the same scripted 3,600-tick input sequence, compared with memcmp
 * for bit-identity. Also asserts FR-007 movement rules (deadzone, diagonal
 * normalization, defensive clamp, world clamp) and fuel clamping.
 */
#include <string.h>

#include "test_harness.h"

#include "balance_config.h"
#include "core_types.h"
#include "elephant_state.h"
#include "goldfish_ctx.h"
#include "prop_scatter.h"
#include "sim.h"

/* Deterministic integer-driven scripted input (no trig, no wall clock). */
static void scripted_input(int tick, SimInput *in) {
    memset(in, 0, sizeof *in);
    in->move_x = (f32)((tick * 37) % 201 - 100) / 100.0f; /* [-1,1] */
    in->move_z = (f32)((tick * 53) % 201 - 100) / 100.0f;
    in->aim_valid = ((tick % 7) == 0);
    in->aim_screen_x = (f32)((tick * 11) % 1024);
    in->aim_screen_y = (f32)((tick * 17) % 768);
    in->buttons_held = ((tick % 3) == 0) ? 0x0001u : 0u;
    in->buttons_down = ((tick % 5) == 0) ? 0x0002u : 0u;
}

TEST(test_bit_identical_3600_tick_runs_with_game_over_freeze) {
    ElephantState ea, eb;
    GoldfishContext ga, gb;
    elephant_state_init(&ea, 0x12345678u);
    elephant_state_init(&eb, 0x12345678u);
    goldfish_ctx_init(&ga);
    goldfish_ctx_init(&gb);

    SimInput in;
    for (int tick = 0; tick < 3600; tick++) {
        scripted_input(tick, &in);
        sim_tick(&ea, &ga, &in);
        sim_tick(&eb, &gb, &in);
    }

    ASSERT_MEM_EQ(&ea, &eb, sizeof ea);
    ASSERT_MEM_EQ(&ga, &gb, sizeof ga);
    /* M6: the round ends when fuel reaches zero (~tick 2,780) and freezes;
     * both runs stay bit-identical through the freeze. */
    ASSERT_EQ_U32((u32)GAME_SCREEN_GAME_OVER, ga.flow.screen);
    ASSERT_EQ_F(0.0f, ea.campfire_fuel);
    ASSERT_TRUE(ga.telemetry.tick_index > 0u);
    ASSERT_TRUE(ga.telemetry.tick_index < 3600u);
    ASSERT_NEAR((f32)ga.telemetry.tick_index * SIM_DT_SEC,
                ea.session_time_sec, 1e-3f);
    ASSERT_TRUE(ea.best_times[GAME_MODE_SURVIVAL] > 0.0f);
}

TEST(test_elephant_tick_3600_seconds_and_determinism) {
    /* Direct elephant_state_tick coverage preserves the 60 s fuel budget
     * after M6's game-over freeze stops sim_tick earlier. */
    ElephantState a, b;
    elephant_state_init(&a, 0x12345678u);
    elephant_state_init(&b, 0x12345678u);
    for (int tick = 0; tick < 3600; tick++) {
        elephant_state_tick(&a);
        elephant_state_tick(&b);
    }
    ASSERT_MEM_EQ(&a, &b, sizeof a);
    ASSERT_NEAR(60.0f, a.session_time_sec, 0.01f);
    ASSERT_EQ_F(0.0f, a.campfire_fuel);
}

TEST(test_distinct_seeds_diverge_but_stay_stable) {
    ElephantState a, b, a2;
    GoldfishContext ga, gb, ga2;
    elephant_state_init(&a, 0u);
    elephant_state_init(&b, UINT32_MAX);
    elephant_state_init(&a2, 0u);
    goldfish_ctx_init(&ga);
    goldfish_ctx_init(&gb);
    goldfish_ctx_init(&ga2);

    SimInput in;
    for (int tick = 0; tick < 600; tick++) {
        scripted_input(tick, &in);
        sim_tick(&a, &ga, &in);
        sim_tick(&b, &gb, &in);
        sim_tick(&a2, &ga2, &in);
    }

    ASSERT_TRUE(memcmp(&a, &b, sizeof a) != 0); /* seeds differ */
    ASSERT_MEM_EQ(&a, &a2, sizeof a);           /* stable re-run */
    ASSERT_MEM_EQ(&ga, &ga2, sizeof ga);
}

/* ---- FR-007 movement rules ---------------------------------------------- */

TEST(test_deadzone_blocks_small_input) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 5u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.move_x = 0.15f; /* == deadzone, not > */
    in.move_z = 0.0f;
    for (int i = 0; i < 10; i++)
        sim_tick(&es, &gc, &in);
    ASSERT_EQ_F(0.0f, gc.player.pos_x);
    ASSERT_EQ_F(0.0f, gc.player.pos_z);
}

TEST(test_full_speed_move_is_normalized_and_stepped) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 5u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.move_x = 0.6f;
    in.move_z = 0.8f; /* magnitude 1.0 */
    sim_tick(&es, &gc, &in);
    const f32 step = 8.0f * SIM_DT_SEC;
    ASSERT_NEAR(0.6f * step, gc.player.pos_x, 1e-5f);
    ASSERT_NEAR(0.8f * step, gc.player.pos_z, 1e-5f);
}

TEST(test_diagonal_input_is_normalized) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 5u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.move_x = 0.5f;
    in.move_z = 0.5f; /* magnitude 0.7071 */
    sim_tick(&es, &gc, &in);
    const f32 expected = (0.5f / 0.70710678f) * 8.0f * SIM_DT_SEC;
    ASSERT_NEAR(expected, gc.player.pos_x, 1e-4f);
    ASSERT_NEAR(expected, gc.player.pos_z, 1e-4f);
}

TEST(test_move_input_clamped_defensively) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 5u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.move_x = 5.0f; /* out of contract; treated as 1.0 */
    in.move_z = 0.0f;
    sim_tick(&es, &gc, &in);
    ASSERT_NEAR(8.0f * SIM_DT_SEC, gc.player.pos_x, 1e-5f);
    ASSERT_EQ_F(0.0f, gc.player.pos_z);
}

TEST(test_position_clamped_to_world_bounds) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 5u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    in.move_x = 1.0f;
    for (int i = 0; i < 600; i++) /* 600 × 0.1333 = 80 > 30 */
        sim_tick(&es, &gc, &in);
    ASSERT_EQ_F(30.0f, gc.player.pos_x);
    ASSERT_EQ_F(0.0f, gc.player.pos_z);
}

TEST(test_fuel_clamped_each_tick) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 5u);
    goldfish_ctx_init(&gc);
    SimInput in;
    memset(&in, 0, sizeof in);
    es.campfire_fuel = 250.0f;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_F(100.0f, es.campfire_fuel);
    es.campfire_fuel = -250.0f;
    sim_tick(&es, &gc, &in);
    ASSERT_EQ_F(0.0f, es.campfire_fuel);
}

/* ---- M3 seeded prop scattering determinism (FR-015, SC-009) -------------- */

TEST(test_scatter_same_seed_bit_identical) {
    ElephantState a, b;
    elephant_state_init(&a, 0x12345678u);
    elephant_state_init(&b, 0x12345678u);
    prop_scatter_apply(&a);
    prop_scatter_apply(&b);
    ASSERT_MEM_EQ(a.static_props, b.static_props, sizeof a.static_props);
    ASSERT_MEM_EQ(&a, &b, sizeof a);
}

TEST(test_scatter_100_runs_bit_identical) {
    StaticProp first[MAX_PROPS];
    StaticProp cur[MAX_PROPS];
    const BalanceConfig cfg = balance_config_default();
    const u32 n0 = prop_scatter_generate(first, 0xC0FFEEu, &cfg, 30.0f);
    ASSERT_EQ_U32(32u, n0);
    for (int run = 0; run < 100; run++) {
        const u32 n = prop_scatter_generate(cur, 0xC0FFEEu, &cfg, 30.0f);
        ASSERT_EQ_U32(n0, n);
        ASSERT_MEM_EQ(first, cur, sizeof first);
    }
}

TEST(test_scatter_distinct_seeds_differ) {
    ElephantState a, b, c;
    elephant_state_init(&a, 0u);
    elephant_state_init(&b, UINT32_MAX);
    elephant_state_init(&c, 0x12345678u);
    prop_scatter_apply(&a);
    prop_scatter_apply(&b);
    prop_scatter_apply(&c);
    ASSERT_TRUE(memcmp(a.static_props, b.static_props,
                       sizeof a.static_props) != 0);
    ASSERT_TRUE(memcmp(a.static_props, c.static_props,
                       sizeof a.static_props) != 0);
    ASSERT_TRUE(memcmp(b.static_props, c.static_props,
                       sizeof a.static_props) != 0);
}

TEST(test_scatter_seed_edge_cases_non_degenerate) {
    const u32 seeds[2] = {0u, UINT32_MAX};
    const BalanceConfig cfg = balance_config_default();
    for (int s = 0; s < 2; s++) {
        ElephantState es;
        elephant_state_init(&es, seeds[s]);
        prop_scatter_apply(&es);
        u32 active = 0u;
        for (int i = 0; i < MAX_PROPS; i++) {
            if (es.static_props[i].active)
                active++;
        }
        ASSERT_EQ_U32(cfg.prop_count, active);
    }
}

void nf_suite_determinism_run(void) {
    printf("\n[suite] determinism\n");
    RUN_TEST(test_bit_identical_3600_tick_runs_with_game_over_freeze);
    RUN_TEST(test_elephant_tick_3600_seconds_and_determinism);
    RUN_TEST(test_distinct_seeds_diverge_but_stay_stable);
    RUN_TEST(test_deadzone_blocks_small_input);
    RUN_TEST(test_full_speed_move_is_normalized_and_stepped);
    RUN_TEST(test_diagonal_input_is_normalized);
    RUN_TEST(test_move_input_clamped_defensively);
    RUN_TEST(test_position_clamped_to_world_bounds);
    RUN_TEST(test_fuel_clamped_each_tick);
    RUN_TEST(test_scatter_same_seed_bit_identical);
    RUN_TEST(test_scatter_100_runs_bit_identical);
    RUN_TEST(test_scatter_distinct_seeds_differ);
    RUN_TEST(test_scatter_seed_edge_cases_non_degenerate);
}
