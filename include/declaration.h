/**
 * declaration.h -- Declaration struct definition for customs risk scoring.
 *
 * Represents a single customs declaration with all relevant fields
 * needed for risk assessment.
 */

#ifndef RISK_SCORER_DECLARATION_H
#define RISK_SCORER_DECLARATION_H

#include "common.h"

/* --------------------------------------------------------------------------
 * Declaration structure
 * -------------------------------------------------------------------------- */

/**
 * Customs declaration record.
 *
 * All string fields are fixed-size to avoid heap allocation per record,
 * enabling cache-friendly sequential processing.
 */
typedef struct {
    char     decl_id[MAX_FIELD_LEN];        /* Declaration identifier */
    char     entity_id[MAX_FIELD_LEN];      /* Importer/exporter entity ID */
    char     hs_code[MAX_FIELD_LEN];        /* Harmonized System code */
    double   declared_value;                 /* Declared monetary value */
    double   declared_weight;                /* Declared weight in kg */
    char     origin[MAX_FIELD_LEN];         /* Country of origin (ISO 3166) */
    char     destination[MAX_FIELD_LEN];    /* Country of destination (ISO 3166) */
    char     route[MAX_FIELD_LEN];          /* Route identifier (e.g., "CN-US") */
} declaration_t;

/* --------------------------------------------------------------------------
 * Score result structure
 * -------------------------------------------------------------------------- */

/**
 * Individual rule scores and composite result for a single declaration.
 */
typedef struct {
    char         decl_id[MAX_FIELD_LEN];    /* Copied from declaration */
    double       price_deviation;            /* Price deviation score [0,1] */
    double       weight_anomaly;             /* Weight anomaly score [0,1] */
    double       first_time_entity;          /* First-time entity score [0,1] */
    double       route_frequency;            /* Route frequency score [0,1] */
    double       hs_code_risk_tier;          /* HS code risk tier score [0,1] */
    double       composite_score;            /* Weighted composite score [0,1] */
    risk_level_t risk_level;                 /* Classification result */
} score_result_t;

/* --------------------------------------------------------------------------
 * Helper functions
 * -------------------------------------------------------------------------- */

/**
 * Initialize a declaration struct to safe defaults.
 */
static inline void declaration_init(declaration_t *decl)
{
    if (decl == NULL) return;
    memset(decl, 0, sizeof(declaration_t));
}

/**
 * Initialize a score result struct to safe defaults.
 */
static inline void score_result_init(score_result_t *result)
{
    if (result == NULL) return;
    memset(result, 0, sizeof(score_result_t));
    result->risk_level = RISK_LOW;
}

#endif /* RISK_SCORER_DECLARATION_H */
