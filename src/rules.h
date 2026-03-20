/**
 * rules.h -- Risk scoring rules for customs declarations.
 *
 * Each rule evaluates a specific risk factor and returns a score in [0.0, 1.0],
 * where 0.0 indicates no risk and 1.0 indicates maximum risk.
 *
 * Rules:
 *   - price_deviation:   Declared value vs. historical median for the HS code.
 *   - weight_anomaly:    Z-score of declared weight vs. historical distribution.
 *   - first_time_entity: Whether the entity has been seen before.
 *   - route_frequency:   How common the trade route is (rare routes = higher risk).
 *   - hs_code_risk_tier: Inherent risk tier of the HS code category.
 */

#ifndef RISK_SCORER_RULES_H
#define RISK_SCORER_RULES_H

#include "../include/common.h"
#include "../include/declaration.h"
#include "hashmap.h"
#include "stats.h"

/* --------------------------------------------------------------------------
 * Rule context
 * -------------------------------------------------------------------------- */

/**
 * Shared context for rule evaluation, containing historical baselines
 * and lookup tables built from past declarations.
 */
typedef struct {
    hashmap_t      *entity_seen;       /* Entity ID -> count (first-time detection) */
    hashmap_t      *route_counts;      /* Route -> occurrence count */
    hashmap_t      *hs_code_medians;   /* HS code -> median declared value */
    hashmap_t      *hs_code_risk;      /* HS code prefix -> risk tier (0-1) */
    running_stats_t weight_stats;      /* Running stats for declared weights */
    double          total_declarations; /* Total declarations processed */
} rule_context_t;

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/**
 * Create and initialize a new rule context.
 *
 * @return  Pointer to new context, or NULL on allocation failure.
 */
rule_context_t *rule_context_create(void);

/**
 * Destroy a rule context and free all resources.
 */
void rule_context_destroy(rule_context_t *ctx);

/**
 * Update the rule context with a new declaration (for building baselines).
 *
 * Call this for each declaration during a first pass to build historical
 * baselines, before scoring.
 *
 * @param ctx   Rule context.
 * @param decl  Declaration to incorporate.
 * @return      RS_OK on success.
 */
rs_error_t rule_context_update(rule_context_t *ctx, const declaration_t *decl);

/**
 * Compute price deviation score.
 *
 * Compares declared value against the historical median for the same HS code.
 * Large deviations (both under and over) produce higher scores.
 *
 * @param ctx   Rule context with HS code medians.
 * @param decl  Declaration to evaluate.
 * @return      Score in [0.0, 1.0].
 */
double rule_price_deviation(const rule_context_t *ctx, const declaration_t *decl);

/**
 * Compute weight anomaly score.
 *
 * Uses z-score of the declared weight relative to the running statistics.
 * Maps absolute z-score to [0, 1] using a sigmoid-like transform.
 *
 * @param ctx   Rule context with weight statistics.
 * @param decl  Declaration to evaluate.
 * @return      Score in [0.0, 1.0].
 */
double rule_weight_anomaly(const rule_context_t *ctx, const declaration_t *decl);

/**
 * Compute first-time entity score.
 *
 * Returns 1.0 if the entity has never been seen before, decaying toward 0.0
 * as the entity accumulates more declarations.
 *
 * @param ctx   Rule context with entity lookup.
 * @param decl  Declaration to evaluate.
 * @return      Score in [0.0, 1.0].
 */
double rule_first_time_entity(const rule_context_t *ctx, const declaration_t *decl);

/**
 * Compute route frequency score.
 *
 * Rare trade routes receive higher risk scores. The score is inversely
 * proportional to the route's frequency relative to total declarations.
 *
 * @param ctx   Rule context with route counts.
 * @param decl  Declaration to evaluate.
 * @return      Score in [0.0, 1.0].
 */
double rule_route_frequency(const rule_context_t *ctx, const declaration_t *decl);

/**
 * Compute HS code risk tier score.
 *
 * Maps the HS code's first 2 digits to a predefined risk tier.
 * Certain commodity categories (e.g., electronics, textiles, chemicals)
 * carry inherently higher risk.
 *
 * @param ctx   Rule context with HS code risk tiers.
 * @param decl  Declaration to evaluate.
 * @return      Score in [0.0, 1.0].
 */
double rule_hs_code_risk_tier(const rule_context_t *ctx, const declaration_t *decl);

/**
 * Initialize default HS code risk tiers in the context.
 *
 * Populates the hs_code_risk hashmap with standard risk tiers based on
 * HS code chapter (first 2 digits).
 *
 * @param ctx  Rule context to populate.
 * @return     RS_OK on success.
 */
rs_error_t rule_init_hs_risk_tiers(rule_context_t *ctx);

#endif /* RISK_SCORER_RULES_H */
