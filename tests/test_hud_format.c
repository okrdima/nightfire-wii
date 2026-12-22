/* US3 — HUD formatting suite (T007, FR-012, quickstart V7).
 *
 * Host-only: pins the exact strings the platform draws, including the
 * placeholder record and the 99:59 clamp (research D4). Every formatter must
 * NUL-terminate and never write past its declared capacity.
 */
#include <string.h>

#include "test_harness.h"

#include "core_types.h"
#include "elephant_state.h"
#include "hud_format.h"

static void check_str(const char *file, int line, const char *expected,
                      const char *actual) {
    if (strcmp(expected, actual) != 0) {
        printf("    %s:%d: expected \"%s\", got \"%s\"\n",
               file, line, expected, actual);
        nf_report_true_fail(file, line, "string equality");
    }
}

#define ASSERT_STR_EQ(expected, actual) \
    check_str(__FILE__, __LINE__, (expected), (actual))

TEST(test_fuel_format_pinned_table) {
    char buf[HUD_TEXT_FUEL];
    hud_format_fuel(100.0f, buf, sizeof buf);
    ASSERT_STR_EQ("100 / 100", buf);
    hud_format_fuel(87.504f, buf, sizeof buf);
    ASSERT_STR_EQ("87 / 100", buf);
    hud_format_fuel(0.0f, buf, sizeof buf);
    ASSERT_STR_EQ("0 / 100", buf);
}

TEST(test_fuel_format_truncates_and_clamps) {
    char buf[HUD_TEXT_FUEL];
    hud_format_fuel(99.99f, buf, sizeof buf);
    ASSERT_STR_EQ("99 / 100", buf); /* truncation, not rounding */
    hud_format_fuel(-20.0f, buf, sizeof buf);
    ASSERT_STR_EQ("0 / 100", buf);
    hud_format_fuel(150.0f, buf, sizeof buf);
    ASSERT_STR_EQ("100 / 100", buf);
    hud_format_fuel(0.999f, buf, sizeof buf);
    ASSERT_STR_EQ("0 / 100", buf);
}

TEST(test_time_format_pinned_table) {
    char buf[HUD_TEXT_TIME];
    hud_format_time(0.0f, buf, sizeof buf);
    ASSERT_STR_EQ("00:00", buf);
    hud_format_time(59.99f, buf, sizeof buf);
    ASSERT_STR_EQ("00:59", buf);
    hud_format_time(3599.0f, buf, sizeof buf);
    ASSERT_STR_EQ("59:59", buf);
    hud_format_time(6000.0f, buf, sizeof buf);
    ASSERT_STR_EQ("99:59", buf);
}

TEST(test_time_format_negative_and_minutes) {
    char buf[HUD_TEXT_TIME];
    hud_format_time(-5.0f, buf, sizeof buf);
    ASSERT_STR_EQ("00:00", buf);
    hud_format_time(61.0f, buf, sizeof buf);
    ASSERT_STR_EQ("01:01", buf);
    hud_format_time(3599.99f, buf, sizeof buf);
    ASSERT_STR_EQ("59:59", buf);
    hud_format_time(1e9f, buf, sizeof buf);
    ASSERT_STR_EQ("99:59", buf);
}

TEST(test_snapshot_build_pinned_strings) {
    ElephantState es;
    elephant_state_init(&es, 0x4E465749u);
    es.campfire_fuel = 87.504f;
    es.session_time_sec = 3599.0f;
    es.best_times[es.mode] = 0.0f;

    HudSnapshot snap;
    memset(&snap, 0xAA, sizeof snap);
    hud_snapshot_build(&es, &snap);

    ASSERT_STR_EQ("87 / 100", snap.fuel_text);
    ASSERT_STR_EQ("59:59", snap.timer_text);
    ASSERT_STR_EQ("Best: --:--", snap.best_text);
}

TEST(test_snapshot_build_with_record) {
    ElephantState es;
    elephant_state_init(&es, 1u);
    es.campfire_fuel = 100.0f;
    es.session_time_sec = 0.0f;
    es.best_times[es.mode] = 92.4f;

    HudSnapshot snap;
    hud_snapshot_build(&es, &snap);

    ASSERT_STR_EQ("100 / 100", snap.fuel_text);
    ASSERT_STR_EQ("00:00", snap.timer_text);
    ASSERT_STR_EQ("Best: 01:32", snap.best_text);
}

TEST(test_best_line_clamps_and_placeholder_rules) {
    ElephantState es;
    elephant_state_init(&es, 1u);

    HudSnapshot snap;
    es.best_times[es.mode] = -1.0f;
    hud_snapshot_build(&es, &snap);
    ASSERT_STR_EQ("Best: --:--", snap.best_text);

    es.best_times[es.mode] = 0.01f; /* any positive record is a real time */
    hud_snapshot_build(&es, &snap);
    ASSERT_STR_EQ("Best: 00:00", snap.best_text);

    es.best_times[es.mode] = 7000.0f;
    hud_snapshot_build(&es, &snap);
    ASSERT_STR_EQ("Best: 99:59", snap.best_text);
}

TEST(test_snapshot_fields_are_always_nul_terminated) {
    /* Sweep extremes: no field may ever be left unterminated (contract). */
    const f32 values[] = {-1000.0f, -0.5f, 0.0f, 0.4f, 50.5f, 99.999f,
                          100.0f, 5999.0f, 6000.0f, 999999.0f};
    for (u32 i = 0; i < sizeof values / sizeof values[0]; i++) {
        ElephantState es;
        elephant_state_init(&es, 1u);
        es.campfire_fuel = values[i];
        es.session_time_sec = values[i];
        es.best_times[es.mode] = values[i];
        HudSnapshot snap;
        memset(&snap, 0xAA, sizeof snap);
        hud_snapshot_build(&es, &snap);
        ASSERT_TRUE(memchr(snap.fuel_text, '\0', HUD_TEXT_FUEL) != NULL);
        ASSERT_TRUE(memchr(snap.timer_text, '\0', HUD_TEXT_TIME) != NULL);
        ASSERT_TRUE(memchr(snap.best_text, '\0', HUD_TEXT_BEST) != NULL);
    }
}

TEST(test_formatters_never_write_past_capacity) {
    /* Canary test: bytes beyond `cap` must stay untouched and the buffer must
     * hold a NUL within `cap` (or no write at all when cap == 0). */
    unsigned char canary[16];
    memset(canary, 0xA5, sizeof canary);
    hud_format_fuel(100.0f, (char *)canary, 4u); /* "100" + NUL fits in 4 */
    ASSERT_EQ_INT('1', canary[0]);
    ASSERT_EQ_INT('0', canary[1]);
    ASSERT_EQ_INT('0', canary[2]);
    ASSERT_EQ_INT('\0', canary[3]);
    for (int i = 4; i < 16; i++)
        ASSERT_EQ_INT(0xA5, canary[i]);

    memset(canary, 0xA5, sizeof canary);
    hud_format_time(3599.0f, (char *)canary, 3u); /* "59" + NUL */
    ASSERT_EQ_INT('5', canary[0]);
    ASSERT_EQ_INT('9', canary[1]);
    ASSERT_EQ_INT('\0', canary[2]);
    for (int i = 3; i < 16; i++)
        ASSERT_EQ_INT(0xA5, canary[i]);

    memset(canary, 0xA5, sizeof canary);
    hud_format_fuel(50.0f, (char *)canary, 0u); /* capacity 0: no write */
    for (int i = 0; i < 16; i++)
        ASSERT_EQ_INT(0xA5, canary[i]);
}

/* ---- M6 record/best formatters and per-mode best ------------------------- */

TEST(test_record_and_best_formatters) {
    char rec[HUD_TEXT_TIME];
    char best[HUD_TEXT_BEST];

    hud_format_record(0.0f, rec, sizeof rec);
    ASSERT_STR_EQ("--:--", rec);
    hud_format_record(-3.0f, rec, sizeof rec);
    ASSERT_STR_EQ("--:--", rec);
    hud_format_record(92.4f, rec, sizeof rec);
    ASSERT_STR_EQ("01:32", rec);
    hud_format_record(6000.0f, rec, sizeof rec);
    ASSERT_STR_EQ("99:59", rec);

    hud_format_best(0.0f, best, sizeof best);
    ASSERT_STR_EQ("Best: --:--", best);
    hud_format_best(92.4f, best, sizeof best);
    ASSERT_STR_EQ("Best: 01:32", best);
}

TEST(test_snapshot_uses_active_mode_best) {
    ElephantState es;
    elephant_state_init(&es, 1u);
    es.best_times[GAME_MODE_SURVIVAL] = 61.0f;
    es.best_times[GAME_MODE_CHILL] = 125.0f;
    es.best_times[GAME_MODE_HARDCORE] = 2.0f;

    HudSnapshot snap;
    es.mode = GAME_MODE_SURVIVAL;
    hud_snapshot_build(&es, &snap);
    ASSERT_STR_EQ("Best: 01:01", snap.best_text);

    es.mode = GAME_MODE_CHILL;
    hud_snapshot_build(&es, &snap);
    ASSERT_STR_EQ("Best: 02:05", snap.best_text);

    es.mode = GAME_MODE_HARDCORE;
    hud_snapshot_build(&es, &snap);
    ASSERT_STR_EQ("Best: 00:02", snap.best_text);

    /* Invalid active mode shows the placeholder (elephant_best_time helper). */
    es.mode = (GameMode)99;
    hud_snapshot_build(&es, &snap);
    ASSERT_STR_EQ("Best: --:--", snap.best_text);
}

void nf_suite_hud_format_run(void) {
    printf("\n[suite] HUD format\n");
    RUN_TEST(test_fuel_format_pinned_table);
    RUN_TEST(test_fuel_format_truncates_and_clamps);
    RUN_TEST(test_time_format_pinned_table);
    RUN_TEST(test_time_format_negative_and_minutes);
    RUN_TEST(test_snapshot_build_pinned_strings);
    RUN_TEST(test_snapshot_build_with_record);
    RUN_TEST(test_best_line_clamps_and_placeholder_rules);
    RUN_TEST(test_snapshot_fields_are_always_nul_terminated);
    RUN_TEST(test_formatters_never_write_past_capacity);
    RUN_TEST(test_record_and_best_formatters);
    RUN_TEST(test_snapshot_uses_active_mode_best);
}
