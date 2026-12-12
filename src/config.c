/**
 * config.c -- Configuration file parser implementation.
 *
 * Parses INI-style configuration files with [section] headers and key = value pairs.
 */

/* strcasecmp is POSIX (<strings.h>), not ISO C11 (CMake sets -std=c11). */
#define _POSIX_C_SOURCE 200809L

#include "config.h"
#include <ctype.h>
#include <strings.h>

/* --------------------------------------------------------------------------
 * Internal helpers
 * -------------------------------------------------------------------------- */

/** Configuration sections. */
typedef enum {
    SECTION_NONE,
    SECTION_WEIGHTS,
    SECTION_THRESHOLDS,
    SECTION_RULES
} config_section_t;

/** Trim leading and trailing whitespace. Returns pointer into the string. */
static char *trim(char *str)
{
    while (isspace((unsigned char)*str)) str++;
    if (*str == '\0') return str;
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) *end-- = '\0';
    return str;
}

/** Parse a boolean value (true/false, yes/no, 1/0, on/off). */
static bool parse_bool(const char *val)
{
    if (strcasecmp(val, "true") == 0 || strcasecmp(val, "yes") == 0 ||
        strcasecmp(val, "1") == 0    || strcasecmp(val, "on") == 0) {
        return true;
    }
    return false;
}

/** Apply a key-value pair to the given section. */
static rs_error_t apply_config_value(config_t *config, config_section_t section,
                                      const char *key, const char *value)
{
    double dval;

    switch (section) {
    case SECTION_WEIGHTS:
        dval = atof(value);
        if (strcmp(key, "price_deviation") == 0)
            config->weights.price_deviation = dval;
        else if (strcmp(key, "weight_anomaly") == 0)
            config->weights.weight_anomaly = dval;
        else if (strcmp(key, "first_time_entity") == 0)
            config->weights.first_time_entity = dval;
        else if (strcmp(key, "route_frequency") == 0)
            config->weights.route_frequency = dval;
        else if (strcmp(key, "hs_code_risk_tier") == 0)
            config->weights.hs_code_risk_tier = dval;
        else {
            RS_LOG_WARN("Unknown weight key: %s", key);
        }
        break;

    case SECTION_THRESHOLDS:
        dval = atof(value);
        if (strcmp(key, "low") == 0)
            config->thresholds.low = dval;
        else if (strcmp(key, "medium") == 0)
            config->thresholds.medium = dval;
        else if (strcmp(key, "high") == 0)
            config->thresholds.high = dval;
        else {
            RS_LOG_WARN("Unknown threshold key: %s", key);
        }
        break;

    case SECTION_RULES:
        if (strcmp(key, "price_deviation") == 0)
            config->enables.price_deviation = parse_bool(value);
        else if (strcmp(key, "weight_anomaly") == 0)
            config->enables.weight_anomaly = parse_bool(value);
        else if (strcmp(key, "first_time_entity") == 0)
            config->enables.first_time_entity = parse_bool(value);
        else if (strcmp(key, "route_frequency") == 0)
            config->enables.route_frequency = parse_bool(value);
        else if (strcmp(key, "hs_code_risk_tier") == 0)
            config->enables.hs_code_risk_tier = parse_bool(value);
        else {
            RS_LOG_WARN("Unknown rule key: %s", key);
        }
        break;

    case SECTION_NONE:
        RS_LOG_WARN("Key '%s' found outside of any section", key);
        break;
    }

    return RS_OK;
}

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

void config_init_defaults(config_t *config)
{
    if (config == NULL) return;

    /* Default weights (sum = 1.0). */
    config->weights.price_deviation   = 0.30;
    config->weights.weight_anomaly    = 0.20;
    config->weights.first_time_entity = 0.15;
    config->weights.route_frequency   = 0.15;
    config->weights.hs_code_risk_tier = 0.20;

    /* Default thresholds. */
    config->thresholds.low    = 0.25;
    config->thresholds.medium = 0.50;
    config->thresholds.high   = 0.75;

    /* All rules enabled by default. */
    config->enables.price_deviation   = true;
    config->enables.weight_anomaly    = true;
    config->enables.first_time_entity = true;
    config->enables.route_frequency   = true;
    config->enables.hs_code_risk_tier = true;
}

rs_error_t config_load(config_t *config, const char *filepath)
{
    if (config == NULL || filepath == NULL) return RS_ERR_NULL_PTR;

    /* Start with defaults. */
    config_init_defaults(config);

    FILE *fp = fopen(filepath, "r");
    if (fp == NULL) {
        RS_LOG_ERROR("Cannot open config file: %s", filepath);
        return RS_ERR_FILE_OPEN;
    }

    char line[MAX_CONFIG_LINE_LEN];
    config_section_t current_section = SECTION_NONE;
    int line_num = 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
        line_num++;
        char *trimmed = trim(line);

        /* Skip empty lines and comments. */
        if (*trimmed == '\0' || *trimmed == '#' || *trimmed == ';') {
            continue;
        }

        /* Section header. */
        if (*trimmed == '[') {
            char *end = strchr(trimmed, ']');
            if (end == NULL) {
                RS_LOG_ERROR("Malformed section header at line %d", line_num);
                fclose(fp);
                return RS_ERR_CONFIG;
            }
            *end = '\0';
            char *section_name = trim(trimmed + 1);

            if (strcmp(section_name, "weights") == 0)
                current_section = SECTION_WEIGHTS;
            else if (strcmp(section_name, "thresholds") == 0)
                current_section = SECTION_THRESHOLDS;
            else if (strcmp(section_name, "rules") == 0)
                current_section = SECTION_RULES;
            else {
                RS_LOG_WARN("Unknown section: [%s] at line %d", section_name, line_num);
                current_section = SECTION_NONE;
            }
            continue;
        }

        /* Key = value pair. */
        char *eq = strchr(trimmed, '=');
        if (eq == NULL) {
            RS_LOG_WARN("Malformed line %d: %s", line_num, trimmed);
            continue;
        }

        *eq = '\0';
        char *key = trim(trimmed);
        char *value = trim(eq + 1);

        rs_error_t err = apply_config_value(config, current_section, key, value);
        if (err != RS_OK) {
            fclose(fp);
            return err;
        }
    }

    fclose(fp);
    return RS_OK;
}

rs_error_t config_validate(const config_t *config)
{
    if (config == NULL) return RS_ERR_NULL_PTR;

    /* Check weight sum. */
    double sum = config->weights.price_deviation +
                 config->weights.weight_anomaly +
                 config->weights.first_time_entity +
                 config->weights.route_frequency +
                 config->weights.hs_code_risk_tier;

    if (fabs(sum - 1.0) > 0.05) {
        RS_LOG_WARN("Rule weights sum to %.3f (expected ~1.0)", sum);
    }

    /* Check threshold ordering. */
    if (config->thresholds.low >= config->thresholds.medium ||
        config->thresholds.medium >= config->thresholds.high) {
        RS_LOG_ERROR("Thresholds must be ordered: low < medium < high");
        return RS_ERR_CONFIG;
    }

    /* Check threshold range. */
    if (config->thresholds.low < 0.0 || config->thresholds.high > 1.0) {
        RS_LOG_ERROR("Thresholds must be in [0, 1]");
        return RS_ERR_CONFIG;
    }

    return RS_OK;
}

void config_print(const config_t *config)
{
    if (config == NULL) return;

    printf("=== Configuration ===\n");
    printf("[weights]\n");
    printf("  price_deviation   = %.3f\n", config->weights.price_deviation);
    printf("  weight_anomaly    = %.3f\n", config->weights.weight_anomaly);
    printf("  first_time_entity = %.3f\n", config->weights.first_time_entity);
    printf("  route_frequency   = %.3f\n", config->weights.route_frequency);
    printf("  hs_code_risk_tier = %.3f\n", config->weights.hs_code_risk_tier);
    printf("[thresholds]\n");
    printf("  low    = %.3f\n", config->thresholds.low);
    printf("  medium = %.3f\n", config->thresholds.medium);
    printf("  high   = %.3f\n", config->thresholds.high);
    printf("[rules]\n");
    printf("  price_deviation   = %s\n", config->enables.price_deviation   ? "on" : "off");
    printf("  weight_anomaly    = %s\n", config->enables.weight_anomaly    ? "on" : "off");
    printf("  first_time_entity = %s\n", config->enables.first_time_entity ? "on" : "off");
    printf("  route_frequency   = %s\n", config->enables.route_frequency   ? "on" : "off");
    printf("  hs_code_risk_tier = %s\n", config->enables.hs_code_risk_tier ? "on" : "off");
    printf("=====================\n");
}
