/* US1 boundary smoke test (FR-002/FR-003, quickstart V2).
 *
 * Proves the host toolchain compiles and runs core translation units with
 * zero devkitPro headers, and that the boundary type SimInput crosses into a
 * core TU (sim.c) and links.
 */
#include "test_harness.h"

#include "elephant_state.h"
#include "goldfish_ctx.h"
#include "sim.h"

TEST(test_trivial_arithmetic) {
    ASSERT_EQ_INT(2, 1 + 1);
}

TEST(test_core_tu_links_and_runs) {
    /* sim.c is a core TU: the boundary type must cross into it and the tick
     * must run against real EGM state instances. */
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 1u);
    goldfish_ctx_init(&gc);

    SimInput input;
    memset(&input, 0, sizeof input);
    input.move_x = 0.5f;
    input.move_z = -0.25f;
    sim_tick(&es, &gc, &input);

    ASSERT_EQ_INT(1, (int)gc.telemetry.tick_index);
    ASSERT_TRUE(gc.player.pos_x > 0.0f);
    ASSERT_TRUE(gc.player.pos_z < 0.0f);
}

TEST(test_sim_input_plain_data) {
    SimInput in;
    memset(&in, 0, sizeof in);
    in.move_x = 0.5f;
    in.move_z = -0.25f;
    ASSERT_EQ_F(0.5f, in.move_x);
    ASSERT_EQ_F(-0.25f, in.move_z);
    ASSERT_FALSE(in.aim_valid);
    ASSERT_EQ_U32(0u, in.buttons_held);
}

void nf_suite_boundary_smoke_run(void) {
    printf("\n[suite] boundary smoke\n");
    RUN_TEST(test_trivial_arithmetic);
    RUN_TEST(test_core_tu_links_and_runs);
    RUN_TEST(test_sim_input_plain_data);
}
