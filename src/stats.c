/**
 * stats.c -- Implementation of running statistics and P2 percentile estimation.
 */

#include "stats.h"

/* --------------------------------------------------------------------------
 * Welford's online mean/variance
 * -------------------------------------------------------------------------- */

void stats_init(running_stats_t *stats)
{
    if (stats == NULL) return;
    stats->count   = 0;
    stats->mean    = 0.0;
    stats->m2      = 0.0;
    stats->min_val = INFINITY;
    stats->max_val = -INFINITY;
}

void stats_update(running_stats_t *stats, double value)
{
    if (stats == NULL) return;

    stats->count++;

    if (value < stats->min_val) stats->min_val = value;
    if (value > stats->max_val) stats->max_val = value;

    double delta = value - stats->mean;
    stats->mean += delta / (double)stats->count;
    double delta2 = value - stats->mean;
    stats->m2 += delta * delta2;
}

double stats_mean(const running_stats_t *stats)
{
    if (stats == NULL || stats->count == 0) return 0.0;
    return stats->mean;
}

double stats_variance(const running_stats_t *stats)
{
    if (stats == NULL || stats->count < 1) return 0.0;
    return stats->m2 / (double)stats->count;
}

double stats_sample_variance(const running_stats_t *stats)
{
    if (stats == NULL || stats->count < 2) return 0.0;
    return stats->m2 / (double)(stats->count - 1);
}

double stats_stddev(const running_stats_t *stats)
{
    return sqrt(stats_variance(stats));
}

double stats_sample_stddev(const running_stats_t *stats)
{
    return sqrt(stats_sample_variance(stats));
}

double stats_zscore(const running_stats_t *stats, double value)
{
    if (stats == NULL) return 0.0;
    double sd = stats_stddev(stats);
    if (sd < 1e-12) return 0.0;
    return (value - stats->mean) / sd;
}

/* --------------------------------------------------------------------------
 * P2 percentile estimation
 * -------------------------------------------------------------------------- */

/** Sort an array of 5 doubles (insertion sort). */
static void sort5(double arr[5])
{
    for (int i = 1; i < 5; i++) {
        double key = arr[i];
        int j = i - 1;
        while (j >= 0 && arr[j] > key) {
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

void p2_init(p2_estimator_t *est, double p)
{
    if (est == NULL) return;
    memset(est, 0, sizeof(p2_estimator_t));

    est->p = RS_CLAMP(p, 0.0, 1.0);
    est->initialized = false;
    est->count = 0;

    /* Desired positions for the 5 markers. */
    est->dn[0] = 0.0;
    est->dn[1] = p / 2.0;
    est->dn[2] = p;
    est->dn[3] = (1.0 + p) / 2.0;
    est->dn[4] = 1.0;
}

void p2_update(p2_estimator_t *est, double value)
{
    if (est == NULL) return;

    est->count++;

    /* Collect first 5 observations. */
    if (est->count <= 5) {
        est->q[est->count - 1] = value;

        if (est->count == 5) {
            /* Sort the initial observations to form marker heights. */
            sort5(est->q);

            for (int i = 0; i < 5; i++) {
                est->n[i] = (double)(i + 1);
            }

            est->np[0] = 1.0;
            est->np[1] = 1.0 + 2.0 * est->p;
            est->np[2] = 1.0 + 4.0 * est->p;
            est->np[3] = 3.0 + 2.0 * est->p;
            est->np[4] = 5.0;

            est->initialized = true;
        }
        return;
    }

    /* Find the cell k such that q[k] <= value < q[k+1]. */
    int k = -1;

    if (value < est->q[0]) {
        est->q[0] = value;
        k = 0;
    } else if (value < est->q[1]) {
        k = 0;
    } else if (value < est->q[2]) {
        k = 1;
    } else if (value < est->q[3]) {
        k = 2;
    } else if (value < est->q[4]) {
        k = 3;
    } else {
        est->q[4] = value;
        k = 3;
    }

    /* Increment positions of markers k+1 through 4. */
    for (int i = k + 1; i < 5; i++) {
        est->n[i] += 1.0;
    }

    /* Update desired positions. */
    est->np[0] += est->dn[0];
    est->np[1] += est->dn[1];
    est->np[2] += est->dn[2];
    est->np[3] += est->dn[3];
    est->np[4] += est->dn[4];

    /* Adjust markers 1, 2, 3 using P2 parabolic formula. */
    for (int i = 1; i <= 3; i++) {
        double d = est->np[i] - est->n[i];

        if ((d >= 1.0 && (est->n[i + 1] - est->n[i]) > 1.0) ||
            (d <= -1.0 && (est->n[i - 1] - est->n[i]) < -1.0)) {

            double sign = (d > 0.0) ? 1.0 : -1.0;

            /* Try parabolic interpolation. */
            double qi = est->q[i];
            double qim1 = est->q[i - 1];
            double qip1 = est->q[i + 1];
            double ni = est->n[i];
            double nim1 = est->n[i - 1];
            double nip1 = est->n[i + 1];

            double qp = qi + (sign / (nip1 - nim1)) * (
                (ni - nim1 + sign) * (qip1 - qi) / (nip1 - ni) +
                (nip1 - ni - sign) * (qi - qim1) / (ni - nim1)
            );

            if (qim1 < qp && qp < qip1) {
                est->q[i] = qp;
            } else {
                /* Fall back to linear interpolation. */
                int di = (int)sign;
                est->q[i] = qi + sign *
                    (est->q[i + di] - qi) / (est->n[i + di] - ni);
            }

            est->n[i] += sign;
        }
    }
}

double p2_estimate(const p2_estimator_t *est)
{
    if (est == NULL || est->count == 0) return 0.0;

    if (!est->initialized) {
        /* For fewer than 5 observations, do a simple sort-and-pick. */
        double sorted[5];
        size_t n = est->count;
        for (size_t i = 0; i < n; i++) {
            sorted[i] = est->q[i];
        }
        /* Insertion sort. */
        for (size_t i = 1; i < n; i++) {
            double key = sorted[i];
            size_t j = i;
            while (j > 0 && sorted[j - 1] > key) {
                sorted[j] = sorted[j - 1];
                j--;
            }
            sorted[j] = key;
        }

        double idx = est->p * (double)(n - 1);
        size_t lo = (size_t)idx;
        double frac = idx - (double)lo;
        if (lo >= n - 1) return sorted[n - 1];
        return sorted[lo] + frac * (sorted[lo + 1] - sorted[lo]);
    }

    /* The median marker (index 2) holds the percentile estimate. */
    return est->q[2];
}
