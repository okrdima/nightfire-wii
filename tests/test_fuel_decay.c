/* US1 — fuel decay suite (T004, FR-008/009/010, SC-005/006, quickstart V6).
 *
 * Host-only: asserts the PRD drain law against an independently written
 * double-precision recurrence (research D8), never against IEEE bit patterns.
 * Pinned order (research D1): drain uses the PRE-increment session_time_sec,
 * then the subtraction, then the clamp, then session_time_sec += SIM_DT_SEC.
 */
#include <math.h>
#include <string.h>

#include "test_harness.h"

#include "balance_config.h"
#include "core_types.h"
#include "elephant_state.h"

/* Reference recurrence in double (research D8): fuel(n) = fuel_start -
 * sum_{i=0}^{n-1} (base + i*dt*difficulty) * dt, clamped each step. */
static double reference_fuel(int ticks) {
    const BalanceConfig cfg = balance_config_default();
    const double dt = (double)SIM_DT_SEC;
    double fuel = (double)cfg.fuel_start;
    double t = 0.0;
    for (int i = 0; i < ticks; i++) {
        const double drain = (double)cfg.base_drain_per_sec
                           + t * (double)cfg.difficulty_factor;
        fuel -= drain * dt;
        if (fuel < (double)cfg.fuel_min)
            fuel = (double)cfg.fuel_min;
        else if (fuel > (double)cfg.fuel_max)
            fuel = (double)cfg.fuel_max;
        t += dt;
    }
    return fuel;
}

/* Closed-form root of n*dt*base + difficulty*dt^2*n*(n-1)/2 = fuel_start
 * (SC-005): a*n^2 + b*n + c = 0 with a = diff*dt^2/2,
 * b = base*dt - a, c = -fuel_start. */
static double first_zero_root(void) {
    const BalanceConfig cfg = balance_config_default();
    const double dt = (double)SIM_DT_SEC;
    const double a = (double)cfg.difficulty_factor * dt * dt * 0.5;
    const double b = (double)cfg.base_drain_per_sec * dt - a;
    const double c = -(double)cfg.fuel_start;
    return (-b + sqrt(b * b - 4.0 * a * c)) / (2.0 * a);
}

TEST(test_decay_600_ticks_matches_reference) {
    ElephantState es;
    elephant_state_init(&es, 0x4E465749u);
    for (int i = 0; i < 600; i++)
        elephant_state_tick(&es);

    /* M9 default (0.85 + 0.035 drift) at 600 ticks is 89.7529 (M8 1.0/0.05
     * was 87.50417); keeps the documented tolerance. */
    ASSERT_NEAR(89.7529, (double)es.campfire_fuel, 1e-4);
    /* ...and the independently written double recurrence agrees. */
    ASSERT_NEAR(reference_fuel(600), (double)es.campfire_fuel, 1e-4);
}

TEST(test_first_tick_drains_exactly_base_dt) {
    ElephantState es;
    elephant_state_init(&es, 7u);
    elephant_state_tick(&es);
    const BalanceConfig cfg = balance_config_default();
    const double expected =
        (double)cfg.fuel_start - (double)cfg.base_drain_per_sec
        * (double)SIM_DT_SEC;
    ASSERT_NEAR(expected, (double)es.campfire_fuel, 1e-5);
}

TEST(test_fuel_clamps_to_exactly_zero_and_never_negative) {
    ElephantState es;
    elephant_state_init(&es, 42u);
    for (int i = 0; i < 6000; i++) {
        elephant_state_tick(&es);
        ASSERT_TRUE(es.campfire_fuel >= 0.0f);
    }
    ASSERT_EQ_F(0.0f, es.campfire_fuel);
}

TEST(test_fuel_clamps_to_fuel_max_when_seeded_above) {
    ElephantState es;
    elephant_state_init(&es, 9u);
    es.campfire_fuel = 150.0f;
    elephant_state_tick(&es);
    ASSERT_EQ_F(100.0f, es.campfire_fuel);
    elephant_state_tick(&es);
    ASSERT_TRUE(es.campfire_fuel <= 100.0f);
}

TEST(test_session_time_accumulates_3600_ticks) {
    ElephantState es;
    elephant_state_init(&es, 3u);
    for (int i = 0; i < 3600; i++)
        elephant_state_tick(&es);
    ASSERT_NEAR((double)3600 * (double)SIM_DT_SEC, (double)es.session_time_sec, 1e-3);
    ASSERT_NEAR(60.0, (double)es.session_time_sec, 1e-3);
}

TEST(test_two_3600_tick_elephant_states_memcmp_identical) {
    ElephantState a, b;
    elephant_state_init(&a, 0x4E465749u);
    elephant_state_init(&b, 0x4E465749u);
    for (int i = 0; i < 3600; i++) {
        elephant_state_tick(&a);
        elephant_state_tick(&b);
    }
    ASSERT_MEM_EQ(&a, &b, sizeof a);
    /* SC-006: fuel series is bit-identical over 60 seconds. */
    ASSERT_TRUE(a.campfire_fuel < 100.0f);
}

TEST(test_first_zero_tick_matches_closed_form_root) {
    ElephantState es;
    elephant_state_init(&es, 0x4E465749u);
    int zero_tick = -1;
    for (int i = 1; i <= 4000; i++) {
        elephant_state_tick(&es);
        if (es.campfire_fuel == 0.0f) {
            zero_tick = i;
            break;
        }
    }
    ASSERT_TRUE(zero_tick > 0);
    const double root = first_zero_root();
    ASSERT_NEAR(root, (double)zero_tick, 1.0); /* ±1 tick (SC-005) */
    /* Sanity: M9 default analytic drain time ~55.1 s = ~3,308 ticks
     * (M8 1.0/0.05 was ~2,780 ticks). */
    ASSERT_TRUE(zero_tick >= 3250 && zero_tick <= 3350);
}

void nf_suite_fuel_decay_run(void) {
    printf("\n[suite] fuel decay\n");
    RUN_TEST(test_decay_600_ticks_matches_reference);
    RUN_TEST(test_first_tick_drains_exactly_base_dt);
    RUN_TEST(test_fuel_clamps_to_exactly_zero_and_never_negative);
    RUN_TEST(test_fuel_clamps_to_fuel_max_when_seeded_above);
    RUN_TEST(test_session_time_accumulates_3600_ticks);
    RUN_TEST(test_two_3600_tick_elephant_states_memcmp_identical);
    RUN_TEST(test_first_zero_tick_matches_closed_form_root);
}
