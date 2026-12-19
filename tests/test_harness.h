/* Minimal zero-dependency C11 test harness (research D1).
 *
 * Host-only: tests/ is never part of the Wii build (the Makefile SOURCES
 * wildcard covers src/src/core/src/platform only), so these macros never
 * reach the console binary.
 *
 * Usage:
 *   TEST(test_something) { ASSERT_EQ_INT(2, 1 + 1); }
 *   void nf_suite_x_run(void) { RUN_TEST(test_something); }
 *
 * Assertions are non-fatal: one run surfaces every failing assertion, and
 * the runner exits non-zero if any test had a failure (FR-002).
 */
#ifndef NF_TEST_HARNESS_H
#define NF_TEST_HARNESS_H

#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* Counters defined in tests/test_main.c. */
extern int nf_tests_run;
extern int nf_tests_failed;
extern int nf_asserts_failed;

/* Assertion reporters: print a named diagnostic, never abort the test. */
void nf_report_true_fail(const char *file, int line, const char *expr);
void nf_report_eq_int_fail(const char *file, int line, const char *exp_expr,
                           const char *act_expr, long long expected, long long actual);
void nf_report_eq_f_fail(const char *file, int line, const char *exp_expr,
                         const char *act_expr, double expected, double actual);
void nf_report_mem_fail(const char *file, int line, const char *exp_expr,
                        const char *act_expr, size_t n);

/* Define a test body: TEST(name) { ... } */
#define TEST(name) static void name(void)

#define ASSERT_TRUE(expr) \
    do { \
        if (!(expr)) \
            nf_report_true_fail(__FILE__, __LINE__, #expr); \
    } while (0)

#define ASSERT_FALSE(expr) ASSERT_TRUE(!(expr))

#define ASSERT_EQ_INT(expected, actual) \
    do { \
        long long nf_e_ = (long long)(expected); \
        long long nf_a_ = (long long)(actual); \
        if (nf_e_ != nf_a_) \
            nf_report_eq_int_fail(__FILE__, __LINE__, #expected, #actual, nf_e_, nf_a_); \
    } while (0)

#define ASSERT_EQ_U32(expected, actual) \
    do { \
        unsigned long long nf_e_ = (unsigned long long)(expected); \
        unsigned long long nf_a_ = (unsigned long long)(actual); \
        if (nf_e_ != nf_a_) \
            nf_report_eq_int_fail(__FILE__, __LINE__, #expected, #actual, \
                                  (long long)nf_e_, (long long)nf_a_); \
    } while (0)

/* Float comparison with a small epsilon (derived values such as SIM_DT_SEC
 * may not be bit-equal to a differently-spelled literal). */
#define ASSERT_EQ_F(expected, actual) \
    do { \
        double nf_e_ = (double)(expected); \
        double nf_a_ = (double)(actual); \
        double nf_d_ = nf_e_ - nf_a_; \
        double nf_m_ = nf_d_ < 0.0 ? -nf_d_ : nf_d_; \
        if (nf_m_ > 1e-6) \
            nf_report_eq_f_fail(__FILE__, __LINE__, #expected, #actual, nf_e_, nf_a_); \
    } while (0)

/* Explicit-epsilon float comparison (accumulated float steps need slack). */
#define ASSERT_NEAR(expected, actual, eps) \
    do { \
        double nf_e_ = (double)(expected); \
        double nf_a_ = (double)(actual); \
        double nf_d_ = nf_e_ - nf_a_; \
        double nf_m_ = nf_d_ < 0.0 ? -nf_d_ : nf_d_; \
        if (nf_m_ > (double)(eps)) \
            nf_report_eq_f_fail(__FILE__, __LINE__, #expected, #actual, nf_e_, nf_a_); \
    } while (0)

/* Byte-exact comparison — the determinism suite (SC-003) relies on memcmp. */
#define ASSERT_MEM_EQ(expected_ptr, actual_ptr, n) \
    do { \
        if (memcmp((expected_ptr), (actual_ptr), (size_t)(n)) != 0) \
            nf_report_mem_fail(__FILE__, __LINE__, #expected_ptr, #actual_ptr, (size_t)(n)); \
    } while (0)

/* Run one test function; count it and report PASS/FAIL by name. */
#define RUN_TEST(test_fn) \
    do { \
        int nf_failed_before_ = nf_asserts_failed; \
        nf_tests_run++; \
        test_fn(); \
        if (nf_asserts_failed != nf_failed_before_) { \
            nf_tests_failed++; \
            printf("  FAIL %s\n", #test_fn); \
        } else { \
            printf("  PASS %s\n", #test_fn); \
        } \
    } while (0)

#endif /* NF_TEST_HARNESS_H */
