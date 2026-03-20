/**
 * test_scorer.c -- Unit tests for the scoring engine.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>

#include "../include/common.h"
#include "../include/declaration.h"
#include "../src/config.h"
#include "../src/scorer.h"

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
 * Helper: create a test declaration
 * -------------------------------------------------------------------------- */

static declaration_t make_decl(const char *id, const char *entity,
                                const char *hs, double value, double weight,
                                const char *origin, const char *dest,
                                const char *route)
{
    declaration_t d;
    declaration_init(&d);
    rs_strncpy(d.decl_id, id, MAX_FIELD_LEN);
    rs_strncpy(d.entity_id, entity, MAX_FIELD_LEN);
    rs_strncpy(d.hs_code, hs, MAX_FIELD_LEN);
    d.declared_value = value;
    d.declared_weight = weight;
    rs_strncpy(d.origin, origin, MAX_FIELD_LEN);
    rs_strncpy(d.destination, dest, MAX_FIELD_LEN);
    rs_strncpy(d.route, route, MAX_FIELD_LEN);
    return d;
}

/* --------------------------------------------------------------------------
 * Tests
 * -------------------------------------------------------------------------- */

void test_scorer_create(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);
    TEST_ASSERT(s != NULL);
    TEST_ASSERT(scorer_get_count(s) == 0);
    TEST_ASSERT(scorer_get_errors(s) == 0);
    scorer_destroy(s);
}

void test_scorer_destroy_null(void)
{
    /* Should not crash. */
    scorer_destroy(NULL);
    TEST_ASSERT(1); /* Reached here without crashing. */
}

void test_scorer_score_basic(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);

    /* Build baseline with several declarations. */
    declaration_t d1 = make_decl("D001", "E100", "8471.30", 15000.0, 250.0, "CN", "US", "CN-US");
    declaration_t d2 = make_decl("D002", "E100", "8471.30", 14500.0, 240.0, "CN", "US", "CN-US");
    declaration_t d3 = make_decl("D003", "E200", "6204.62", 800.0, 12.0, "BD", "DE", "BD-DE");

    scorer_update_baseline(s, &d1);
    scorer_update_baseline(s, &d2);
    scorer_update_baseline(s, &d3);

    /* Score a declaration. */
    score_result_t result;
    rs_error_t err = scorer_score(s, &d1, &result);

    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT(result.composite_score >= 0.0);
    TEST_ASSERT(result.composite_score <= 1.0);
    TEST_ASSERT(strlen(result.decl_id) > 0);

    scorer_destroy(s);
}

void test_scorer_score_high_risk(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);

    /* Build baseline with normal prices ~1000. */
    for (int i = 0; i < 20; i++) {
        declaration_t d = make_decl("BL", "E100", "8471.30",
                                     1000.0 + (double)(i % 5) * 10.0,
                                     100.0, "CN", "US", "CN-US");
        scorer_update_baseline(s, &d);
    }

    /* Highly anomalous declaration: extreme price, new entity, rare route. */
    declaration_t anomaly = make_decl("D999", "E_UNKNOWN", "9301.00",
                                       50.0, 5000.0, "XX", "YY", "XX-YY");
    score_result_t result;
    scorer_score(s, &anomaly, &result);

    /* Should be high risk due to multiple factors. */
    TEST_ASSERT(result.composite_score > 0.5);
    TEST_ASSERT(result.risk_level >= RISK_HIGH || result.risk_level == RISK_MEDIUM);

    scorer_destroy(s);
}

void test_scorer_score_low_risk(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);

    /* Build baseline with identical declarations. */
    for (int i = 0; i < 50; i++) {
        declaration_t d = make_decl("BL", "E100", "0701.00",
                                     500.0, 100.0, "NL", "DE", "NL-DE");
        scorer_update_baseline(s, &d);
    }

    /* Score a very normal declaration. */
    declaration_t normal = make_decl("D100", "E100", "0701.00",
                                      500.0, 100.0, "NL", "DE", "NL-DE");
    score_result_t result;
    scorer_score(s, &normal, &result);

    /* Price deviation should be ~0, weight anomaly ~0. */
    TEST_ASSERT(result.price_deviation < 0.15);

    scorer_destroy(s);
}

void test_scorer_classify_low(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);
    TEST_ASSERT(scorer_classify(s, 0.10) == RISK_LOW);
    scorer_destroy(s);
}

void test_scorer_classify_medium(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);
    TEST_ASSERT(scorer_classify(s, 0.35) == RISK_MEDIUM);
    scorer_destroy(s);
}

void test_scorer_classify_high(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);
    TEST_ASSERT(scorer_classify(s, 0.60) == RISK_HIGH);
    scorer_destroy(s);
}

void test_scorer_classify_critical(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);
    TEST_ASSERT(scorer_classify(s, 0.85) == RISK_CRITICAL);
    scorer_destroy(s);
}

void test_scorer_disabled_rules(void)
{
    config_t cfg;
    config_init_defaults(&cfg);

    /* Disable all rules except price_deviation. */
    cfg.enables.weight_anomaly    = false;
    cfg.enables.first_time_entity = false;
    cfg.enables.route_frequency   = false;
    cfg.enables.hs_code_risk_tier = false;

    scorer_t *s = scorer_create(&cfg);

    declaration_t d = make_decl("D001", "E100", "8471.30", 1000.0, 100.0, "CN", "US", "CN-US");
    scorer_update_baseline(s, &d);

    score_result_t result;
    scorer_score(s, &d, &result);

    /* Only price_deviation should be non-zero factor. */
    TEST_ASSERT(result.weight_anomaly == 0.0);
    TEST_ASSERT(result.first_time_entity == 0.0);
    TEST_ASSERT(result.route_frequency == 0.0);
    TEST_ASSERT(result.hs_code_risk_tier == 0.0);
    TEST_ASSERT(result.composite_score >= 0.0);
    TEST_ASSERT(result.composite_score <= 1.0);

    scorer_destroy(s);
}

void test_scorer_count(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);

    declaration_t d = make_decl("D001", "E100", "8471.30", 1000.0, 100.0, "CN", "US", "CN-US");
    scorer_update_baseline(s, &d);

    score_result_t result;
    scorer_score(s, &d, &result);
    scorer_score(s, &d, &result);
    scorer_score(s, &d, &result);

    TEST_ASSERT(scorer_get_count(s) == 3);

    scorer_destroy(s);
}

void test_scorer_composite_range(void)
{
    config_t cfg;
    config_init_defaults(&cfg);
    scorer_t *s = scorer_create(&cfg);

    /* Build diverse baseline. */
    const char *entities[] = {"E1", "E2", "E3", "E4", "E5"};
    const char *routes[] = {"CN-US", "BD-DE", "IN-GB", "VN-JP", "TH-AU"};
    for (int i = 0; i < 100; i++) {
        declaration_t d = make_decl("BL", entities[i % 5], "8471.30",
                                     1000.0 + (double)i * 10.0,
                                     50.0 + (double)i * 2.0,
                                     "CN", "US", routes[i % 5]);
        scorer_update_baseline(s, &d);
    }

    /* Score many declarations and verify all scores are in [0, 1]. */
    for (int i = 0; i < 50; i++) {
        declaration_t d = make_decl("TST", entities[i % 5], "8471.30",
                                     500.0 + (double)i * 50.0,
                                     30.0 + (double)i * 5.0,
                                     "CN", "US", routes[i % 5]);
        score_result_t result;
        scorer_score(s, &d, &result);
        TEST_ASSERT(result.composite_score >= 0.0);
        TEST_ASSERT(result.composite_score <= 1.0);
    }

    scorer_destroy(s);
}
