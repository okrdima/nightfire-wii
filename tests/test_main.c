/* Host test runner entry point (research D1).
 *
 * Runs every suite, prints the number of tests executed, and exits non-zero
 * if any test failed. Built by `make test` with native clang only (no
 * devkitPro include paths — research D2).
 */
#include "test_harness.h"

int nf_tests_run = 0;
int nf_tests_failed = 0;
int nf_asserts_failed = 0;

void nf_report_true_fail(const char *file, int line, const char *expr) {
    nf_asserts_failed++;
    printf("    %s:%d: assertion failed: %s\n", file, line, expr);
}

void nf_report_eq_int_fail(const char *file, int line, const char *exp_expr,
                           const char *act_expr, long long expected, long long actual) {
    nf_asserts_failed++;
    printf("    %s:%d: %s == %s failed (expected %lld, actual %lld)\n",
           file, line, exp_expr, act_expr, expected, actual);
}

void nf_report_eq_f_fail(const char *file, int line, const char *exp_expr,
                         const char *act_expr, double expected, double actual) {
    nf_asserts_failed++;
    printf("    %s:%d: %s == %s failed (expected %f, actual %f)\n",
           file, line, exp_expr, act_expr, expected, actual);
}

void nf_report_mem_fail(const char *file, int line, const char *exp_expr,
                        const char *act_expr, size_t n) {
    nf_asserts_failed++;
    printf("    %s:%d: memcmp(%s, %s, %lu) != 0\n",
           file, line, exp_expr, act_expr, (unsigned long)n);
}

/* Suite entry points — one per tests/test_*.c file. */
void nf_suite_boundary_smoke_run(void);
void nf_suite_egm_state_run(void);
void nf_suite_determinism_run(void);
void nf_suite_fuel_decay_run(void);
void nf_suite_campfire_light_run(void);
void nf_suite_hud_format_run(void);
void nf_suite_save_codec_run(void);
void nf_suite_wood_gathering_run(void);
void nf_suite_m4_shadows_audio_run(void);
void nf_suite_m6_game_modes_flow_run(void);
void nf_suite_m7_visual_identity_run(void);
void nf_suite_m8_reference_art_run(void);
void nf_suite_m9_polish_run(void);

int main(void) {
    printf("nightfire host tests (no devkitPro required)\n");

    nf_suite_boundary_smoke_run();
    nf_suite_egm_state_run();
    nf_suite_determinism_run();
    nf_suite_fuel_decay_run();
    nf_suite_campfire_light_run();
    nf_suite_hud_format_run();
    nf_suite_save_codec_run();
    nf_suite_wood_gathering_run();
    nf_suite_m4_shadows_audio_run();
    nf_suite_m6_game_modes_flow_run();
    nf_suite_m7_visual_identity_run();
    nf_suite_m8_reference_art_run();
    nf_suite_m9_polish_run();

    printf("\n%d test(s) run, %d failed, %d assertion failure(s)\n",
           nf_tests_run, nf_tests_failed, nf_asserts_failed);
    return nf_tests_failed != 0 ? 1 : 0;
}
