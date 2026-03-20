/**
 * scorer.c -- Core scoring engine implementation.
 *
 * Evaluates all enabled rules, computes weighted composite scores,
 * and classifies declarations into risk levels.
 */

#include "scorer.h"

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

scorer_t *scorer_create(const config_t *config)
{
    if (config == NULL) return NULL;

    scorer_t *scorer = malloc(sizeof(scorer_t));
    if (scorer == NULL) return NULL;

    scorer->config = *config;
    scorer->scored = 0;
    scorer->errors = 0;

    scorer->rule_ctx = rule_context_create();
    if (scorer->rule_ctx == NULL) {
        free(scorer);
        return NULL;
    }

    return scorer;
}

void scorer_destroy(scorer_t *scorer)
{
    if (scorer == NULL) return;
    rule_context_destroy(scorer->rule_ctx);
    free(scorer);
}

rs_error_t scorer_update_baseline(scorer_t *scorer, const declaration_t *decl)
{
    if (scorer == NULL || decl == NULL) return RS_ERR_NULL_PTR;
    return rule_context_update(scorer->rule_ctx, decl);
}

rs_error_t scorer_score(scorer_t *scorer, const declaration_t *decl,
                         score_result_t *result)
{
    if (scorer == NULL || decl == NULL || result == NULL) {
        return RS_ERR_NULL_PTR;
    }

    score_result_init(result);
    rs_strncpy(result->decl_id, decl->decl_id, MAX_FIELD_LEN);

    const config_t *cfg = &scorer->config;
    double composite = 0.0;
    double total_weight = 0.0;

    /* Evaluate each enabled rule. */
    if (cfg->enables.price_deviation) {
        result->price_deviation = rule_price_deviation(scorer->rule_ctx, decl);
        composite += result->price_deviation * cfg->weights.price_deviation;
        total_weight += cfg->weights.price_deviation;
    }

    if (cfg->enables.weight_anomaly) {
        result->weight_anomaly = rule_weight_anomaly(scorer->rule_ctx, decl);
        composite += result->weight_anomaly * cfg->weights.weight_anomaly;
        total_weight += cfg->weights.weight_anomaly;
    }

    if (cfg->enables.first_time_entity) {
        result->first_time_entity = rule_first_time_entity(scorer->rule_ctx, decl);
        composite += result->first_time_entity * cfg->weights.first_time_entity;
        total_weight += cfg->weights.first_time_entity;
    }

    if (cfg->enables.route_frequency) {
        result->route_frequency = rule_route_frequency(scorer->rule_ctx, decl);
        composite += result->route_frequency * cfg->weights.route_frequency;
        total_weight += cfg->weights.route_frequency;
    }

    if (cfg->enables.hs_code_risk_tier) {
        result->hs_code_risk_tier = rule_hs_code_risk_tier(scorer->rule_ctx, decl);
        composite += result->hs_code_risk_tier * cfg->weights.hs_code_risk_tier;
        total_weight += cfg->weights.hs_code_risk_tier;
    }

    /* Normalize composite score if not all rules are enabled. */
    if (total_weight > 1e-6) {
        result->composite_score = composite / total_weight;
    } else {
        result->composite_score = 0.0;
    }

    result->composite_score = RS_CLAMP(result->composite_score, 0.0, 1.0);
    result->risk_level = scorer_classify(scorer, result->composite_score);

    scorer->scored++;
    return RS_OK;
}

risk_level_t scorer_classify(const scorer_t *scorer, double score)
{
    if (scorer == NULL) return RISK_LOW;

    const risk_thresholds_t *t = &scorer->config.thresholds;

    if (score < t->low)    return RISK_LOW;
    if (score < t->medium) return RISK_MEDIUM;
    if (score < t->high)   return RISK_HIGH;
    return RISK_CRITICAL;
}

size_t scorer_get_count(const scorer_t *scorer)
{
    if (scorer == NULL) return 0;
    return scorer->scored;
}

size_t scorer_get_errors(const scorer_t *scorer)
{
    if (scorer == NULL) return 0;
    return scorer->errors;
}
