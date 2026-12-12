/**
 * test_main.c -- Test runner and assertion macros for unit tests.
 *
 * Provides a simple, self-contained testing framework with colored output,
 * test counting, and descriptive failure messages.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>

/* --------------------------------------------------------------------------
 * Test framework macros
 * -------------------------------------------------------------------------- */

/* Shared with the other test_*.c files via `extern`. */
int tests_run    = 0;
int tests_passed = 0;
int tests_failed = 0;

#define TEST_ASSERT(cond) \
    do { \
        tests_run++; \
        if (!(cond)) { \
            tests_failed++; \
            fprintf(stderr, "  FAIL: %s (line %d): %s\n", \
                    __func__, __LINE__, #cond); \
            return; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#define TEST_ASSERT_MSG(cond, msg) \
    do { \
        tests_run++; \
        if (!(cond)) { \
            tests_failed++; \
            fprintf(stderr, "  FAIL: %s (line %d): %s -- %s\n", \
                    __func__, __LINE__, #cond, msg); \
            return; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#define TEST_ASSERT_DOUBLE_EQ(a, b, eps) \
    do { \
        tests_run++; \
        if (fabs((a) - (b)) > (eps)) { \
            tests_failed++; \
            fprintf(stderr, "  FAIL: %s (line %d): %.6f != %.6f (eps=%.6f)\n", \
                    __func__, __LINE__, (double)(a), (double)(b), (double)(eps)); \
            return; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#define TEST_ASSERT_STR_EQ(a, b) \
    do { \
        tests_run++; \
        if (strcmp((a), (b)) != 0) { \
            tests_failed++; \
            fprintf(stderr, "  FAIL: %s (line %d): \"%s\" != \"%s\"\n", \
                    __func__, __LINE__, (a), (b)); \
            return; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#define RUN_TEST(test_func) \
    do { \
        int prev_failed = tests_failed; \
        test_func(); \
        if (tests_failed == prev_failed) { \
            printf("  PASS: %s\n", #test_func); \
        } \
    } while (0)

#define TEST_SUITE_BEGIN(name) \
    printf("\n=== %s ===\n", name)

#define TEST_SUITE_END() \
    /* no-op */

/* Global verbose flag required by common.h */
bool rs_verbose_enabled = false;

/* --------------------------------------------------------------------------
 * Forward declarations of test suites
 * -------------------------------------------------------------------------- */

/* test_scorer.c */
extern void test_scorer_create(void);
extern void test_scorer_destroy_null(void);
extern void test_scorer_score_basic(void);
extern void test_scorer_score_high_risk(void);
extern void test_scorer_score_low_risk(void);
extern void test_scorer_classify_low(void);
extern void test_scorer_classify_medium(void);
extern void test_scorer_classify_high(void);
extern void test_scorer_classify_critical(void);
extern void test_scorer_disabled_rules(void);
extern void test_scorer_count(void);
extern void test_scorer_composite_range(void);

/* test_parser.c */
extern void test_parse_simple_line(void);
extern void test_parse_quoted_field(void);
extern void test_parse_escaped_quotes(void);
extern void test_parse_empty_fields(void);
extern void test_parse_double_valid(void);
extern void test_parse_double_invalid(void);
extern void test_parse_double_whitespace(void);
extern void test_parse_many_fields(void);
extern void test_parse_trailing_comma(void);

/* test_hashmap.c */
extern void test_hashmap_create(void);
extern void test_hashmap_put_get(void);
extern void test_hashmap_update(void);
extern void test_hashmap_not_found(void);
extern void test_hashmap_contains(void);
extern void test_hashmap_clear(void);
extern void test_hashmap_many_entries(void);
extern void test_hashmap_null_safety(void);

/* test_stats.c */
extern void test_stats_init(void);
extern void test_stats_single_value(void);
extern void test_stats_mean_variance(void);
extern void test_stats_zscore(void);
extern void test_stats_min_max(void);
extern void test_p2_median(void);

/* --------------------------------------------------------------------------
 * Main
 * -------------------------------------------------------------------------- */

int main(void)
{
    printf("Running risk_scorer unit tests...\n");

    TEST_SUITE_BEGIN("Scorer Tests");
    RUN_TEST(test_scorer_create);
    RUN_TEST(test_scorer_destroy_null);
    RUN_TEST(test_scorer_score_basic);
    RUN_TEST(test_scorer_score_high_risk);
    RUN_TEST(test_scorer_score_low_risk);
    RUN_TEST(test_scorer_classify_low);
    RUN_TEST(test_scorer_classify_medium);
    RUN_TEST(test_scorer_classify_high);
    RUN_TEST(test_scorer_classify_critical);
    RUN_TEST(test_scorer_disabled_rules);
    RUN_TEST(test_scorer_count);
    RUN_TEST(test_scorer_composite_range);
    TEST_SUITE_END();

    TEST_SUITE_BEGIN("Parser Tests");
    RUN_TEST(test_parse_simple_line);
    RUN_TEST(test_parse_quoted_field);
    RUN_TEST(test_parse_escaped_quotes);
    RUN_TEST(test_parse_empty_fields);
    RUN_TEST(test_parse_double_valid);
    RUN_TEST(test_parse_double_invalid);
    RUN_TEST(test_parse_double_whitespace);
    RUN_TEST(test_parse_many_fields);
    RUN_TEST(test_parse_trailing_comma);
    TEST_SUITE_END();

    TEST_SUITE_BEGIN("Hashmap Tests");
    RUN_TEST(test_hashmap_create);
    RUN_TEST(test_hashmap_put_get);
    RUN_TEST(test_hashmap_update);
    RUN_TEST(test_hashmap_not_found);
    RUN_TEST(test_hashmap_contains);
    RUN_TEST(test_hashmap_clear);
    RUN_TEST(test_hashmap_many_entries);
    RUN_TEST(test_hashmap_null_safety);
    TEST_SUITE_END();

    TEST_SUITE_BEGIN("Statistics Tests");
    RUN_TEST(test_stats_init);
    RUN_TEST(test_stats_single_value);
    RUN_TEST(test_stats_mean_variance);
    RUN_TEST(test_stats_zscore);
    RUN_TEST(test_stats_min_max);
    RUN_TEST(test_p2_median);
    TEST_SUITE_END();

    /* Summary. */
    printf("\n============================================\n");
    printf("Tests run: %d | Passed: %d | Failed: %d\n",
           tests_run, tests_passed, tests_failed);
    printf("============================================\n");

    return tests_failed > 0 ? 1 : 0;
}
