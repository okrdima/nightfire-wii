/* US2 — campfire light mapping suite (T011, FR-011, quickstart V5).
 *
 * Host-only: pins the linear fuel → (radius, intensity) endpoints and the
 * monotonicity of the mapping (research D3), plus the sim_tick wiring that
 * stores the derived value in GoldfishContext.
 */
#include <string.h>

#include "test_harness.h"

#include "balance_config.h"
#include "campfire_light.h"
#include "core_types.h"
#include "elephant_state.h"
#include "goldfish_ctx.h"
#include "sim.h"

TEST(test_light_endpoints_100_50_0) {
    const BalanceConfig cfg = balance_config_default();

    CampfireLight full = campfire_light_from_fuel(100.0f, &cfg);
    ASSERT_NEAR(18.0f, full.radius, 1e-5f);
    ASSERT_NEAR(1.0f, full.intensity, 1e-5f);

    CampfireLight half = campfire_light_from_fuel(50.0f, &cfg);
    ASSERT_NEAR(9.0f, half.radius, 1e-5f);
    ASSERT_NEAR(0.5f, half.intensity, 1e-5f);

    CampfireLight empty = campfire_light_from_fuel(0.0f, &cfg);
    ASSERT_EQ_F(0.0f, empty.radius);
    ASSERT_EQ_F(0.0f, empty.intensity);
}

TEST(test_light_out_of_range_fuel_clamps) {
    const BalanceConfig cfg = balance_config_default();

    CampfireLight below = campfire_light_from_fuel(-50.0f, &cfg);
    ASSERT_EQ_F(0.0f, below.radius);
    ASSERT_EQ_F(0.0f, below.intensity);

    CampfireLight above = campfire_light_from_fuel(150.0f, &cfg);
    ASSERT_NEAR(18.0f, above.radius, 1e-5f);
    ASSERT_NEAR(1.0f, above.intensity, 1e-5f);
}

TEST(test_light_is_monotonic_non_increasing) {
    const BalanceConfig cfg = balance_config_default();
    f32 prev_radius = campfire_light_from_fuel(0.0f, &cfg).radius;
    f32 prev_intensity = campfire_light_from_fuel(0.0f, &cfg).intensity;
    for (int fuel = 1; fuel <= 100; fuel++) {
        CampfireLight l = campfire_light_from_fuel((f32)fuel, &cfg);
        ASSERT_TRUE(l.radius >= prev_radius);
        ASSERT_TRUE(l.intensity >= prev_intensity);
        ASSERT_TRUE(l.radius >= 0.0f && l.radius <= cfg.campfire_light_radius_max);
        ASSERT_TRUE(l.intensity >= 0.0f &&
                    l.intensity <= cfg.campfire_light_intensity_max);
        prev_radius = l.radius;
        prev_intensity = l.intensity;
    }
}

TEST(test_light_uses_config_endpoints) {
    /* No literals in logic: shifting the config endpoints shifts the output. */
    BalanceConfig cfg = balance_config_default();
    cfg.campfire_light_radius_max = 32.0f;
    cfg.campfire_light_intensity_max = 0.5f;
    CampfireLight l = campfire_light_from_fuel(50.0f, &cfg);
    ASSERT_NEAR(16.0f, l.radius, 1e-5f);
    ASSERT_NEAR(0.25f, l.intensity, 1e-5f);
}

TEST(test_goldfish_light_zeroed_by_init) {
    GoldfishContext gc;
    memset(&gc, 0x5A, sizeof gc);
    goldfish_ctx_init(&gc);
    ASSERT_EQ_F(0.0f, gc.campfire_light.radius);
    ASSERT_EQ_F(0.0f, gc.campfire_light.intensity);
}

TEST(test_sim_tick_derives_campfire_light) {
    ElephantState es;
    GoldfishContext gc;
    elephant_state_init(&es, 0x4E465749u);
    goldfish_ctx_init(&gc);

    SimInput in;
    memset(&in, 0, sizeof in);

    /* Full fuel: after one tick the light tracks the post-tick fuel. */
    sim_tick(&es, &gc, &in);
    CampfireLight expected = campfire_light_from_fuel(es.campfire_fuel, &es.balance);
    ASSERT_EQ_F(expected.radius, gc.campfire_light.radius);
    ASSERT_EQ_F(expected.intensity, gc.campfire_light.intensity);
    ASSERT_TRUE(gc.campfire_light.radius > 17.0f);

    /* Drive to empty: light reaches exactly zero. */
    for (int i = 0; i < 4000; i++)
        sim_tick(&es, &gc, &in);
    ASSERT_EQ_F(0.0f, es.campfire_fuel);
    ASSERT_EQ_F(0.0f, gc.campfire_light.radius);
    ASSERT_EQ_F(0.0f, gc.campfire_light.intensity);
}

void nf_suite_campfire_light_run(void) {
    printf("\n[suite] campfire light\n");
    RUN_TEST(test_light_endpoints_100_50_0);
    RUN_TEST(test_light_out_of_range_fuel_clamps);
    RUN_TEST(test_light_is_monotonic_non_increasing);
    RUN_TEST(test_light_uses_config_endpoints);
    RUN_TEST(test_goldfish_light_zeroed_by_init);
    RUN_TEST(test_sim_tick_derives_campfire_light);
}
