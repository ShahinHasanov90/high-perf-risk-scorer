/**
 * test_stats.c -- Unit tests for running statistics and P2 percentile estimator.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>

#include "../include/common.h"
#include "../src/stats.h"

/* Import test macros from test_main.c (linked together). */
extern int tests_run, tests_passed, tests_failed;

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

/* --------------------------------------------------------------------------
 * Tests
 * -------------------------------------------------------------------------- */

void test_stats_init(void)
{
    running_stats_t stats;
    stats_init(&stats);
    TEST_ASSERT(stats.count == 0);
    TEST_ASSERT_DOUBLE_EQ(stats_mean(&stats), 0.0, 0.001);
    TEST_ASSERT_DOUBLE_EQ(stats_variance(&stats), 0.0, 0.001);
    TEST_ASSERT_DOUBLE_EQ(stats_stddev(&stats), 0.0, 0.001);
}

void test_stats_single_value(void)
{
    running_stats_t stats;
    stats_init(&stats);
    stats_update(&stats, 42.0);

    TEST_ASSERT(stats.count == 1);
    TEST_ASSERT_DOUBLE_EQ(stats_mean(&stats), 42.0, 0.001);
    TEST_ASSERT_DOUBLE_EQ(stats_variance(&stats), 0.0, 0.001);
    TEST_ASSERT_DOUBLE_EQ(stats_sample_variance(&stats), 0.0, 0.001);
}

void test_stats_mean_variance(void)
{
    running_stats_t stats;
    stats_init(&stats);

    /* Data: 2, 4, 4, 4, 5, 5, 7, 9 */
    double data[] = {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0};
    for (int i = 0; i < 8; i++) {
        stats_update(&stats, data[i]);
    }

    TEST_ASSERT(stats.count == 8);
    /* Mean = 40/8 = 5.0 */
    TEST_ASSERT_DOUBLE_EQ(stats_mean(&stats), 5.0, 0.001);

    /* Population variance = 4.0 */
    TEST_ASSERT_DOUBLE_EQ(stats_variance(&stats), 4.0, 0.001);

    /* Sample variance = 32/7 ~ 4.571 */
    TEST_ASSERT_DOUBLE_EQ(stats_sample_variance(&stats), 32.0 / 7.0, 0.001);

    /* Population stddev = 2.0 */
    TEST_ASSERT_DOUBLE_EQ(stats_stddev(&stats), 2.0, 0.001);
}

void test_stats_zscore(void)
{
    running_stats_t stats;
    stats_init(&stats);

    /* Create a dataset with mean=100, stddev~10. */
    double data[] = {90.0, 95.0, 100.0, 105.0, 110.0};
    for (int i = 0; i < 5; i++) {
        stats_update(&stats, data[i]);
    }

    /* Mean should be 100. */
    TEST_ASSERT_DOUBLE_EQ(stats_mean(&stats), 100.0, 0.001);

    /* Z-score of the mean should be 0. */
    TEST_ASSERT_DOUBLE_EQ(stats_zscore(&stats, 100.0), 0.0, 0.001);

    /* Z-score of value above mean should be positive. */
    double z_above = stats_zscore(&stats, 110.0);
    TEST_ASSERT(z_above > 0.0);

    /* Z-score of value below mean should be negative. */
    double z_below = stats_zscore(&stats, 90.0);
    TEST_ASSERT(z_below < 0.0);

    /* Symmetric z-scores. */
    TEST_ASSERT_DOUBLE_EQ(z_above, -z_below, 0.001);
}

void test_stats_min_max(void)
{
    running_stats_t stats;
    stats_init(&stats);

    stats_update(&stats, 5.0);
    stats_update(&stats, 2.0);
    stats_update(&stats, 8.0);
    stats_update(&stats, 1.0);
    stats_update(&stats, 9.0);

    TEST_ASSERT_DOUBLE_EQ(stats.min_val, 1.0, 0.001);
    TEST_ASSERT_DOUBLE_EQ(stats.max_val, 9.0, 0.001);
}

void test_p2_median(void)
{
    p2_estimator_t est;
    p2_init(&est, 0.5); /* Median estimator. */

    /* Feed in values 1 through 100. The true median is ~50.5. */
    for (int i = 1; i <= 100; i++) {
        p2_update(&est, (double)i);
    }

    double median = p2_estimate(&est);

    /* P2 is approximate; allow reasonable tolerance. */
    TEST_ASSERT(median > 40.0);
    TEST_ASSERT(median < 60.0);

    /* Test with fewer than 5 observations. */
    p2_estimator_t est2;
    p2_init(&est2, 0.5);
    p2_update(&est2, 10.0);
    p2_update(&est2, 20.0);
    p2_update(&est2, 30.0);

    double med2 = p2_estimate(&est2);
    TEST_ASSERT_DOUBLE_EQ(med2, 20.0, 0.001);
}
