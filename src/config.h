/**
 * config.h -- Configuration parser for risk scoring rules.
 *
 * Parses a simple INI/YAML-like configuration file that specifies
 * rule weights, thresholds, and enable/disable toggles.
 *
 * Configuration file format:
 *   [section]
 *   key = value
 *   # comments
 */

#ifndef RISK_SCORER_CONFIG_H
#define RISK_SCORER_CONFIG_H

#include "../include/common.h"

/* --------------------------------------------------------------------------
 * Configuration structure
 * -------------------------------------------------------------------------- */

/** Rule weights (must sum to ~1.0 for meaningful composite scores). */
typedef struct {
    double price_deviation;
    double weight_anomaly;
    double first_time_entity;
    double route_frequency;
    double hs_code_risk_tier;
} rule_weights_t;

/** Risk level thresholds. */
typedef struct {
    double low;       /* Score below this -> LOW */
    double medium;    /* Score below this -> MEDIUM */
    double high;      /* Score below this -> HIGH, above -> CRITICAL */
} risk_thresholds_t;

/** Rule enable/disable flags. */
typedef struct {
    bool price_deviation;
    bool weight_anomaly;
    bool first_time_entity;
    bool route_frequency;
    bool hs_code_risk_tier;
} rule_enables_t;

/** Complete configuration. */
typedef struct {
    rule_weights_t    weights;
    risk_thresholds_t thresholds;
    rule_enables_t    enables;
} config_t;

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/**
 * Initialize configuration with sensible defaults.
 *
 * @param config  Configuration to initialize.
 */
void config_init_defaults(config_t *config);

/**
 * Load configuration from a file.
 *
 * @param config    Configuration to populate.
 * @param filepath  Path to the configuration file.
 * @return          RS_OK on success, RS_ERR_FILE_OPEN if file cannot be opened,
 *                  RS_ERR_CONFIG on parse error.
 */
rs_error_t config_load(config_t *config, const char *filepath);

/**
 * Validate that weights sum to approximately 1.0 and thresholds are ordered.
 *
 * @param config  Configuration to validate.
 * @return        RS_OK if valid, RS_ERR_CONFIG if validation fails.
 */
rs_error_t config_validate(const config_t *config);

/**
 * Print configuration to stdout (for debugging/verbose mode).
 */
void config_print(const config_t *config);

#endif /* RISK_SCORER_CONFIG_H */
