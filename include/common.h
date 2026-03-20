/**
 * common.h -- Common types, macros, and error codes for the risk scoring engine.
 *
 * This header provides shared definitions used across all modules.
 */

#ifndef RISK_SCORER_COMMON_H
#define RISK_SCORER_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* --------------------------------------------------------------------------
 * Version
 * -------------------------------------------------------------------------- */
#define RISK_SCORER_VERSION_MAJOR 1
#define RISK_SCORER_VERSION_MINOR 0
#define RISK_SCORER_VERSION_PATCH 0
#define RISK_SCORER_VERSION_STRING "1.0.0"

/* --------------------------------------------------------------------------
 * Limits
 * -------------------------------------------------------------------------- */
#define MAX_FIELD_LEN       256
#define MAX_LINE_LEN        4096
#define MAX_FIELDS          32
#define MAX_RULES           16
#define MAX_PATH_LEN        1024
#define MAX_CONFIG_LINE_LEN 512
#define MAX_CONFIG_KEY_LEN  128
#define MAX_CONFIG_VAL_LEN  256

/* --------------------------------------------------------------------------
 * Error codes
 * -------------------------------------------------------------------------- */
typedef enum {
    RS_OK                = 0,
    RS_ERR_NULL_PTR      = -1,
    RS_ERR_INVALID_ARG   = -2,
    RS_ERR_FILE_OPEN     = -3,
    RS_ERR_FILE_READ     = -4,
    RS_ERR_FILE_WRITE    = -5,
    RS_ERR_PARSE         = -6,
    RS_ERR_CONFIG        = -7,
    RS_ERR_ALLOC         = -8,
    RS_ERR_OVERFLOW      = -9,
    RS_ERR_NOT_FOUND     = -10,
    RS_ERR_HASHMAP_FULL  = -11
} rs_error_t;

/* --------------------------------------------------------------------------
 * Risk levels
 * -------------------------------------------------------------------------- */
typedef enum {
    RISK_LOW      = 0,
    RISK_MEDIUM   = 1,
    RISK_HIGH     = 2,
    RISK_CRITICAL = 3
} risk_level_t;

/* --------------------------------------------------------------------------
 * Utility macros
 * -------------------------------------------------------------------------- */
#define RS_MIN(a, b)  ((a) < (b) ? (a) : (b))
#define RS_MAX(a, b)  ((a) > (b) ? (a) : (b))
#define RS_CLAMP(x, lo, hi)  RS_MIN(RS_MAX((x), (lo)), (hi))
#define RS_ARRAY_SIZE(arr)    (sizeof(arr) / sizeof((arr)[0]))

#define RS_UNUSED(x)  ((void)(x))

/* --------------------------------------------------------------------------
 * Logging macros
 * -------------------------------------------------------------------------- */
#define RS_LOG_ERROR(fmt, ...) \
    fprintf(stderr, "[ERROR] %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__)

#define RS_LOG_WARN(fmt, ...) \
    fprintf(stderr, "[WARN]  %s:%d: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__)

#define RS_LOG_INFO(fmt, ...) \
    fprintf(stdout, "[INFO]  " fmt "\n", ##__VA_ARGS__)

#define RS_LOG_DEBUG(fmt, ...) \
    do { if (rs_verbose_enabled) \
        fprintf(stdout, "[DEBUG] " fmt "\n", ##__VA_ARGS__); \
    } while (0)

/* Global verbose flag (defined in main.c) */
extern bool rs_verbose_enabled;

/* --------------------------------------------------------------------------
 * Safe string copy
 * -------------------------------------------------------------------------- */
static inline void rs_strncpy(char *dst, const char *src, size_t dst_size)
{
    if (dst == NULL || src == NULL || dst_size == 0) return;
    size_t len = strlen(src);
    if (len >= dst_size) len = dst_size - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

/**
 * Convert a risk level enum to its string representation.
 */
static inline const char *risk_level_to_string(risk_level_t level)
{
    switch (level) {
        case RISK_LOW:      return "LOW";
        case RISK_MEDIUM:   return "MEDIUM";
        case RISK_HIGH:     return "HIGH";
        case RISK_CRITICAL: return "CRITICAL";
        default:            return "UNKNOWN";
    }
}

#endif /* RISK_SCORER_COMMON_H */
