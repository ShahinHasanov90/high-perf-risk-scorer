/**
 * hashmap.h -- Simple open-addressing hashmap for entity lookup.
 *
 * Used for first-time entity detection and storing historical baselines
 * (e.g., median prices per HS code). Uses linear probing with Robin Hood
 * hashing for reduced variance in probe lengths.
 */

#ifndef RISK_SCORER_HASHMAP_H
#define RISK_SCORER_HASHMAP_H

#include "../include/common.h"

/* --------------------------------------------------------------------------
 * Types
 * -------------------------------------------------------------------------- */

/** A single entry in the hashmap. */
typedef struct {
    char    key[MAX_FIELD_LEN];   /* String key */
    double  value;                 /* Associated numeric value */
    bool    occupied;              /* Whether this slot is in use */
    size_t  probe_dist;            /* Distance from ideal position */
} hashmap_entry_t;

/** Open-addressing hashmap. */
typedef struct {
    hashmap_entry_t *entries;      /* Array of entries */
    size_t           capacity;     /* Total number of slots */
    size_t           count;        /* Number of occupied slots */
    double           load_factor;  /* Maximum load factor before resize */
} hashmap_t;

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/**
 * Create a new hashmap with the given initial capacity.
 *
 * @param capacity  Initial number of slots (will be rounded up to power of 2).
 * @return          Pointer to new hashmap, or NULL on allocation failure.
 */
hashmap_t *hashmap_create(size_t capacity);

/**
 * Destroy a hashmap and free all associated memory.
 *
 * @param map  Hashmap to destroy (may be NULL).
 */
void hashmap_destroy(hashmap_t *map);

/**
 * Insert or update a key-value pair.
 *
 * @param map    Target hashmap.
 * @param key    Null-terminated string key.
 * @param value  Value to associate with the key.
 * @return       RS_OK on success, RS_ERR_HASHMAP_FULL if load factor exceeded
 *               and reallocation failed, RS_ERR_NULL_PTR if map or key is NULL.
 */
rs_error_t hashmap_put(hashmap_t *map, const char *key, double value);

/**
 * Look up a value by key.
 *
 * @param map        Source hashmap.
 * @param key        Null-terminated string key.
 * @param out_value  Pointer to store the retrieved value (may be NULL to
 *                   check existence only).
 * @return           RS_OK if found, RS_ERR_NOT_FOUND if not present,
 *                   RS_ERR_NULL_PTR if map or key is NULL.
 */
rs_error_t hashmap_get(const hashmap_t *map, const char *key, double *out_value);

/**
 * Check whether a key exists in the hashmap.
 *
 * @param map  Source hashmap.
 * @param key  Null-terminated string key.
 * @return     true if the key is present, false otherwise.
 */
bool hashmap_contains(const hashmap_t *map, const char *key);

/**
 * Return the number of entries in the hashmap.
 */
size_t hashmap_size(const hashmap_t *map);

/**
 * Remove all entries from the hashmap without freeing the backing array.
 */
void hashmap_clear(hashmap_t *map);

#endif /* RISK_SCORER_HASHMAP_H */
