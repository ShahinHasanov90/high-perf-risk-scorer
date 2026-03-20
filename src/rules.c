/**
 * rules.c -- Risk scoring rule implementations.
 *
 * Each rule function evaluates a specific risk dimension and returns
 * a normalized score in [0.0, 1.0].
 */

#include "rules.h"

/* --------------------------------------------------------------------------
 * Context management
 * -------------------------------------------------------------------------- */

rule_context_t *rule_context_create(void)
{
    rule_context_t *ctx = malloc(sizeof(rule_context_t));
    if (ctx == NULL) return NULL;

    ctx->entity_seen     = hashmap_create(4096);
    ctx->route_counts    = hashmap_create(256);
    ctx->hs_code_medians = hashmap_create(1024);
    ctx->hs_code_risk    = hashmap_create(256);

    if (ctx->entity_seen == NULL || ctx->route_counts == NULL ||
        ctx->hs_code_medians == NULL || ctx->hs_code_risk == NULL) {
        rule_context_destroy(ctx);
        return NULL;
    }

    stats_init(&ctx->weight_stats);
    ctx->total_declarations = 0.0;

    /* Initialize default HS code risk tiers. */
    rule_init_hs_risk_tiers(ctx);

    return ctx;
}

void rule_context_destroy(rule_context_t *ctx)
{
    if (ctx == NULL) return;
    hashmap_destroy(ctx->entity_seen);
    hashmap_destroy(ctx->route_counts);
    hashmap_destroy(ctx->hs_code_medians);
    hashmap_destroy(ctx->hs_code_risk);
    free(ctx);
}

rs_error_t rule_context_update(rule_context_t *ctx, const declaration_t *decl)
{
    if (ctx == NULL || decl == NULL) return RS_ERR_NULL_PTR;

    ctx->total_declarations += 1.0;

    /* Update entity count. */
    double entity_count = 0.0;
    if (hashmap_get(ctx->entity_seen, decl->entity_id, &entity_count) == RS_OK) {
        entity_count += 1.0;
    } else {
        entity_count = 1.0;
    }
    hashmap_put(ctx->entity_seen, decl->entity_id, entity_count);

    /* Update route count. */
    double route_count = 0.0;
    if (hashmap_get(ctx->route_counts, decl->route, &route_count) == RS_OK) {
        route_count += 1.0;
    } else {
        route_count = 1.0;
    }
    hashmap_put(ctx->route_counts, decl->route, route_count);

    /* Update HS code median (simplified: running average as approximation). */
    double hs_avg = 0.0;
    double hs_count = 0.0;
    char hs_count_key[MAX_FIELD_LEN];
    snprintf(hs_count_key, MAX_FIELD_LEN, "%s_count", decl->hs_code);

    if (hashmap_get(ctx->hs_code_medians, decl->hs_code, &hs_avg) == RS_OK &&
        hashmap_get(ctx->hs_code_medians, hs_count_key, &hs_count) == RS_OK) {
        hs_count += 1.0;
        hs_avg += (decl->declared_value - hs_avg) / hs_count;
    } else {
        hs_avg = decl->declared_value;
        hs_count = 1.0;
    }
    hashmap_put(ctx->hs_code_medians, decl->hs_code, hs_avg);
    hashmap_put(ctx->hs_code_medians, hs_count_key, hs_count);

    /* Update weight statistics. */
    stats_update(&ctx->weight_stats, decl->declared_weight);

    return RS_OK;
}

/* --------------------------------------------------------------------------
 * Rule: Price Deviation
 * -------------------------------------------------------------------------- */

double rule_price_deviation(const rule_context_t *ctx, const declaration_t *decl)
{
    if (ctx == NULL || decl == NULL) return 0.0;

    double median_value = 0.0;
    if (hashmap_get(ctx->hs_code_medians, decl->hs_code, &median_value) != RS_OK) {
        /* No historical data for this HS code -- moderate risk. */
        return 0.5;
    }

    if (median_value < 1e-6) return 0.5;

    /*
     * Deviation ratio: how far the declared value is from the median,
     * normalized by the median. Both under- and over-declarations are risky.
     */
    double ratio = fabs(decl->declared_value - median_value) / median_value;

    /*
     * Map ratio to [0, 1] using a sigmoid:
     *   score = 1 - exp(-ratio * k)
     * With k=2.0, a 50% deviation gives ~0.63 risk, 100% gives ~0.86.
     */
    double score = 1.0 - exp(-ratio * 2.0);
    return RS_CLAMP(score, 0.0, 1.0);
}

/* --------------------------------------------------------------------------
 * Rule: Weight Anomaly
 * -------------------------------------------------------------------------- */

double rule_weight_anomaly(const rule_context_t *ctx, const declaration_t *decl)
{
    if (ctx == NULL || decl == NULL) return 0.0;
    if (ctx->weight_stats.count < 2) return 0.5;

    double z = stats_zscore(&ctx->weight_stats, decl->declared_weight);
    double abs_z = fabs(z);

    /*
     * Map absolute z-score to [0, 1]:
     *   z < 1.0  -> low risk
     *   z = 2.0  -> ~0.76 risk
     *   z = 3.0  -> ~0.95 risk
     * Using: score = 2 * (1 / (1 + exp(-abs_z + 1.5))) - 0.5, clamped.
     */
    double score = 2.0 * (1.0 / (1.0 + exp(-(abs_z - 1.5)))) - 0.5;
    return RS_CLAMP(score, 0.0, 1.0);
}

/* --------------------------------------------------------------------------
 * Rule: First-Time Entity
 * -------------------------------------------------------------------------- */

double rule_first_time_entity(const rule_context_t *ctx, const declaration_t *decl)
{
    if (ctx == NULL || decl == NULL) return 0.0;

    double count = 0.0;
    if (hashmap_get(ctx->entity_seen, decl->entity_id, &count) != RS_OK) {
        /* Never seen -- highest risk. */
        return 1.0;
    }

    /*
     * Decay function: score = 1 / (1 + count * 0.5)
     * First time (count=1): 0.67, after 5 declarations: 0.29, after 10: 0.17
     */
    double score = 1.0 / (1.0 + count * 0.5);
    return RS_CLAMP(score, 0.0, 1.0);
}

/* --------------------------------------------------------------------------
 * Rule: Route Frequency
 * -------------------------------------------------------------------------- */

double rule_route_frequency(const rule_context_t *ctx, const declaration_t *decl)
{
    if (ctx == NULL || decl == NULL) return 0.0;
    if (ctx->total_declarations < 1.0) return 0.5;

    double route_count = 0.0;
    if (hashmap_get(ctx->route_counts, decl->route, &route_count) != RS_OK) {
        /* Unknown route -- highest risk. */
        return 1.0;
    }

    /*
     * Frequency ratio: fraction of total declarations using this route.
     * Rare routes get higher scores.
     *
     * score = 1 - (route_count / total)^0.3
     * The exponent < 1 makes the curve steep for very rare routes.
     */
    double freq = route_count / ctx->total_declarations;
    double score = 1.0 - pow(freq, 0.3);
    return RS_CLAMP(score, 0.0, 1.0);
}

/* --------------------------------------------------------------------------
 * Rule: HS Code Risk Tier
 * -------------------------------------------------------------------------- */

double rule_hs_code_risk_tier(const rule_context_t *ctx, const declaration_t *decl)
{
    if (ctx == NULL || decl == NULL) return 0.0;

    /* Extract first 2 digits of HS code (chapter). */
    char chapter[4] = {0};
    if (strlen(decl->hs_code) >= 2) {
        chapter[0] = decl->hs_code[0];
        chapter[1] = decl->hs_code[1];
        chapter[2] = '\0';
    } else {
        return 0.5; /* Unknown HS code format. */
    }

    double risk = 0.0;
    if (hashmap_get(ctx->hs_code_risk, chapter, &risk) == RS_OK) {
        return RS_CLAMP(risk, 0.0, 1.0);
    }

    /* No mapping found; moderate default risk. */
    return 0.3;
}

/* --------------------------------------------------------------------------
 * HS Code Risk Tier Initialization
 * -------------------------------------------------------------------------- */

rs_error_t rule_init_hs_risk_tiers(rule_context_t *ctx)
{
    if (ctx == NULL) return RS_ERR_NULL_PTR;

    /*
     * Risk tiers based on HS code chapters (first 2 digits).
     * Higher values indicate categories more commonly associated with
     * customs fraud, undervaluation, or smuggling.
     */

    /* Ch 01-05: Live animals, animal products -- moderate */
    hashmap_put(ctx->hs_code_risk, "01", 0.4);
    hashmap_put(ctx->hs_code_risk, "02", 0.4);
    hashmap_put(ctx->hs_code_risk, "03", 0.5);
    hashmap_put(ctx->hs_code_risk, "04", 0.3);
    hashmap_put(ctx->hs_code_risk, "05", 0.3);

    /* Ch 06-14: Vegetable products -- low to moderate */
    hashmap_put(ctx->hs_code_risk, "06", 0.2);
    hashmap_put(ctx->hs_code_risk, "07", 0.2);
    hashmap_put(ctx->hs_code_risk, "08", 0.2);
    hashmap_put(ctx->hs_code_risk, "09", 0.3);
    hashmap_put(ctx->hs_code_risk, "10", 0.2);
    hashmap_put(ctx->hs_code_risk, "11", 0.2);
    hashmap_put(ctx->hs_code_risk, "12", 0.2);
    hashmap_put(ctx->hs_code_risk, "13", 0.3);
    hashmap_put(ctx->hs_code_risk, "14", 0.2);

    /* Ch 25-27: Mineral products -- moderate */
    hashmap_put(ctx->hs_code_risk, "25", 0.3);
    hashmap_put(ctx->hs_code_risk, "26", 0.4);
    hashmap_put(ctx->hs_code_risk, "27", 0.5);

    /* Ch 28-38: Chemicals -- high */
    hashmap_put(ctx->hs_code_risk, "28", 0.7);
    hashmap_put(ctx->hs_code_risk, "29", 0.7);
    hashmap_put(ctx->hs_code_risk, "30", 0.8);  /* Pharmaceuticals */
    hashmap_put(ctx->hs_code_risk, "31", 0.4);
    hashmap_put(ctx->hs_code_risk, "32", 0.5);
    hashmap_put(ctx->hs_code_risk, "33", 0.6);  /* Perfumery, cosmetics */
    hashmap_put(ctx->hs_code_risk, "34", 0.4);
    hashmap_put(ctx->hs_code_risk, "35", 0.4);
    hashmap_put(ctx->hs_code_risk, "36", 0.8);  /* Explosives */
    hashmap_put(ctx->hs_code_risk, "37", 0.5);
    hashmap_put(ctx->hs_code_risk, "38", 0.6);

    /* Ch 50-63: Textiles -- high (commonly undervalued) */
    hashmap_put(ctx->hs_code_risk, "50", 0.6);
    hashmap_put(ctx->hs_code_risk, "51", 0.6);
    hashmap_put(ctx->hs_code_risk, "52", 0.6);
    hashmap_put(ctx->hs_code_risk, "53", 0.5);
    hashmap_put(ctx->hs_code_risk, "54", 0.6);
    hashmap_put(ctx->hs_code_risk, "55", 0.6);
    hashmap_put(ctx->hs_code_risk, "56", 0.5);
    hashmap_put(ctx->hs_code_risk, "57", 0.5);
    hashmap_put(ctx->hs_code_risk, "58", 0.5);
    hashmap_put(ctx->hs_code_risk, "59", 0.5);
    hashmap_put(ctx->hs_code_risk, "60", 0.6);
    hashmap_put(ctx->hs_code_risk, "61", 0.7);
    hashmap_put(ctx->hs_code_risk, "62", 0.7);  /* Apparel */
    hashmap_put(ctx->hs_code_risk, "63", 0.6);

    /* Ch 64-67: Footwear, headgear -- high */
    hashmap_put(ctx->hs_code_risk, "64", 0.7);
    hashmap_put(ctx->hs_code_risk, "65", 0.5);
    hashmap_put(ctx->hs_code_risk, "66", 0.4);
    hashmap_put(ctx->hs_code_risk, "67", 0.4);

    /* Ch 71: Precious metals/stones -- very high */
    hashmap_put(ctx->hs_code_risk, "71", 0.9);

    /* Ch 84-85: Machinery, electronics -- high */
    hashmap_put(ctx->hs_code_risk, "84", 0.7);
    hashmap_put(ctx->hs_code_risk, "85", 0.8);

    /* Ch 87: Vehicles -- high */
    hashmap_put(ctx->hs_code_risk, "87", 0.7);

    /* Ch 90: Optical, medical instruments -- moderate-high */
    hashmap_put(ctx->hs_code_risk, "90", 0.6);

    /* Ch 93: Arms and ammunition -- very high */
    hashmap_put(ctx->hs_code_risk, "93", 0.95);

    /* Ch 95: Toys, games -- moderate */
    hashmap_put(ctx->hs_code_risk, "95", 0.4);

    /* Ch 97: Works of art -- high (valuation difficult) */
    hashmap_put(ctx->hs_code_risk, "97", 0.8);

    return RS_OK;
}
