/**
 * scorer.h -- Core scoring engine for customs declarations.
 *
 * Computes composite risk scores by evaluating all enabled rules,
 * applying configured weights, and classifying the result into
 * risk levels (LOW, MEDIUM, HIGH, CRITICAL).
 */

#ifndef RISK_SCORER_SCORER_H
#define RISK_SCORER_SCORER_H

#include "../include/common.h"
#include "../include/declaration.h"
#include "config.h"
#include "rules.h"

/* --------------------------------------------------------------------------
 * Scorer context
 * -------------------------------------------------------------------------- */

/** Scorer engine state. */
typedef struct {
    config_t        config;    /* Active configuration */
    rule_context_t *rule_ctx;  /* Rule evaluation context */
    size_t          scored;    /* Number of declarations scored */
    size_t          errors;    /* Number of scoring errors */
} scorer_t;

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/**
 * Create and initialize a new scorer.
 *
 * @param config  Configuration to use (copied internally).
 * @return        Pointer to new scorer, or NULL on failure.
 */
scorer_t *scorer_create(const config_t *config);

/**
 * Destroy a scorer and free all resources.
 */
void scorer_destroy(scorer_t *scorer);

/**
 * Update the scorer's rule context with a declaration (baseline building).
 *
 * Call this for each declaration in a first pass to build historical
 * baselines before scoring.
 *
 * @param scorer  Scorer instance.
 * @param decl    Declaration to incorporate.
 * @return        RS_OK on success.
 */
rs_error_t scorer_update_baseline(scorer_t *scorer, const declaration_t *decl);

/**
 * Score a single declaration.
 *
 * Evaluates all enabled rules, computes the weighted composite score,
 * and classifies the result into a risk level.
 *
 * @param scorer  Scorer instance.
 * @param decl    Declaration to score.
 * @param result  Output score result.
 * @return        RS_OK on success.
 */
rs_error_t scorer_score(scorer_t *scorer, const declaration_t *decl,
                         score_result_t *result);

/**
 * Classify a composite score into a risk level using configured thresholds.
 *
 * @param scorer  Scorer instance (for threshold access).
 * @param score   Composite score in [0, 1].
 * @return        Risk level classification.
 */
risk_level_t scorer_classify(const scorer_t *scorer, double score);

/**
 * Get the number of declarations scored so far.
 */
size_t scorer_get_count(const scorer_t *scorer);

/**
 * Get the number of scoring errors encountered.
 */
size_t scorer_get_errors(const scorer_t *scorer);

#endif /* RISK_SCORER_SCORER_H */
