/**
 * stats.h -- Running statistics: online mean/variance and percentile estimation.
 *
 * Provides Welford's algorithm for numerically stable online computation of
 * mean and variance, plus the P2 algorithm for streaming percentile estimation
 * without storing all observations.
 */

#ifndef RISK_SCORER_STATS_H
#define RISK_SCORER_STATS_H

#include "../include/common.h"

/* --------------------------------------------------------------------------
 * Welford's online mean/variance
 * -------------------------------------------------------------------------- */

/** Running statistics accumulator using Welford's algorithm. */
typedef struct {
    size_t count;     /* Number of observations */
    double mean;      /* Running mean */
    double m2;        /* Sum of squared deviations from the mean */
    double min_val;   /* Minimum observed value */
    double max_val;   /* Maximum observed value */
} running_stats_t;

/**
 * Initialize a running statistics accumulator.
 */
void stats_init(running_stats_t *stats);

/**
 * Add a new observation.
 *
 * @param stats  Accumulator to update.
 * @param value  New observation.
 */
void stats_update(running_stats_t *stats, double value);

/**
 * Get the current mean. Returns 0.0 if no observations.
 */
double stats_mean(const running_stats_t *stats);

/**
 * Get the population variance. Returns 0.0 if fewer than 1 observation.
 */
double stats_variance(const running_stats_t *stats);

/**
 * Get the sample variance. Returns 0.0 if fewer than 2 observations.
 */
double stats_sample_variance(const running_stats_t *stats);

/**
 * Get the population standard deviation.
 */
double stats_stddev(const running_stats_t *stats);

/**
 * Get the sample standard deviation.
 */
double stats_sample_stddev(const running_stats_t *stats);

/**
 * Compute the z-score of a value given current statistics.
 * Returns 0.0 if standard deviation is zero.
 */
double stats_zscore(const running_stats_t *stats, double value);

/* --------------------------------------------------------------------------
 * P2 percentile estimation
 * -------------------------------------------------------------------------- */

/**
 * P2 algorithm state for estimating a single percentile from a stream.
 *
 * The P2 algorithm maintains 5 markers that are adjusted as new observations
 * arrive, converging on the desired percentile without storing all data.
 */
typedef struct {
    double p;           /* Desired percentile in [0, 1] */
    double q[5];        /* Marker heights (quantile estimates) */
    double n[5];        /* Marker positions (actual) */
    double np[5];       /* Marker positions (desired) */
    double dn[5];       /* Desired position increments */
    size_t count;       /* Total observations received */
    bool   initialized; /* Whether initial 5 observations are collected */
} p2_estimator_t;

/**
 * Initialize a P2 percentile estimator.
 *
 * @param est  Estimator to initialize.
 * @param p    Desired percentile in [0, 1], e.g. 0.5 for median.
 */
void p2_init(p2_estimator_t *est, double p);

/**
 * Add a new observation to the P2 estimator.
 *
 * @param est    Estimator to update.
 * @param value  New observation.
 */
void p2_update(p2_estimator_t *est, double value);

/**
 * Get the current percentile estimate.
 *
 * @param est  The estimator.
 * @return     Estimated percentile value. Returns 0.0 if no observations.
 */
double p2_estimate(const p2_estimator_t *est);

#endif /* RISK_SCORER_STATS_H */
