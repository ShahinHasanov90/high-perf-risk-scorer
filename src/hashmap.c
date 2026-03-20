/**
 * hashmap.c -- Open-addressing hashmap implementation.
 *
 * Uses FNV-1a hashing with linear probing and Robin Hood insertion
 * for consistent probe-length distribution.
 */

#include "hashmap.h"

/* --------------------------------------------------------------------------
 * Internal helpers
 * -------------------------------------------------------------------------- */

/** FNV-1a hash for null-terminated strings. */
static uint64_t fnv1a_hash(const char *key)
{
    uint64_t hash = 14695981039346656037ULL;
    for (const char *p = key; *p != '\0'; p++) {
        hash ^= (uint64_t)(unsigned char)(*p);
        hash *= 1099511628211ULL;
    }
    return hash;
}

/** Round up to the next power of two. */
static size_t next_power_of_two(size_t n)
{
    if (n == 0) return 1;
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    n |= n >> 8;
    n |= n >> 16;
    n |= n >> 32;
    return n + 1;
}

/** Compute slot index from hash (capacity must be power of 2). */
static inline size_t slot_index(uint64_t hash, size_t capacity)
{
    return (size_t)(hash & (uint64_t)(capacity - 1));
}

/**
 * Internal insert without checking load factor or triggering resize.
 * Used during resize operations.
 */
static void hashmap_insert_internal(hashmap_entry_t *entries, size_t capacity,
                                     const char *key, double value)
{
    uint64_t hash = fnv1a_hash(key);
    size_t idx = slot_index(hash, capacity);
    size_t dist = 0;

    hashmap_entry_t incoming;
    rs_strncpy(incoming.key, key, MAX_FIELD_LEN);
    incoming.value = value;
    incoming.occupied = true;
    incoming.probe_dist = dist;

    for (;;) {
        if (!entries[idx].occupied) {
            incoming.probe_dist = dist;
            entries[idx] = incoming;
            return;
        }

        /* Robin Hood: swap if incoming has traveled further */
        if (entries[idx].probe_dist < dist) {
            incoming.probe_dist = dist;
            hashmap_entry_t tmp = entries[idx];
            entries[idx] = incoming;
            incoming = tmp;
            dist = incoming.probe_dist;
        }

        idx = (idx + 1) & (capacity - 1);
        dist++;
    }
}

/**
 * Resize the hashmap to a new capacity.
 */
static rs_error_t hashmap_resize(hashmap_t *map, size_t new_capacity)
{
    new_capacity = next_power_of_two(new_capacity);

    hashmap_entry_t *new_entries = calloc(new_capacity, sizeof(hashmap_entry_t));
    if (new_entries == NULL) {
        return RS_ERR_ALLOC;
    }

    /* Re-insert all existing entries. */
    for (size_t i = 0; i < map->capacity; i++) {
        if (map->entries[i].occupied) {
            hashmap_insert_internal(new_entries, new_capacity,
                                    map->entries[i].key,
                                    map->entries[i].value);
        }
    }

    free(map->entries);
    map->entries = new_entries;
    map->capacity = new_capacity;

    return RS_OK;
}

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

hashmap_t *hashmap_create(size_t capacity)
{
    hashmap_t *map = malloc(sizeof(hashmap_t));
    if (map == NULL) return NULL;

    map->capacity = next_power_of_two(capacity < 16 ? 16 : capacity);
    map->count = 0;
    map->load_factor = 0.70;

    map->entries = calloc(map->capacity, sizeof(hashmap_entry_t));
    if (map->entries == NULL) {
        free(map);
        return NULL;
    }

    return map;
}

void hashmap_destroy(hashmap_t *map)
{
    if (map == NULL) return;
    free(map->entries);
    free(map);
}

rs_error_t hashmap_put(hashmap_t *map, const char *key, double value)
{
    if (map == NULL || key == NULL) return RS_ERR_NULL_PTR;

    /* Check if key already exists; if so, update in place. */
    uint64_t hash = fnv1a_hash(key);
    size_t idx = slot_index(hash, map->capacity);

    for (size_t dist = 0; dist < map->capacity; dist++) {
        if (!map->entries[idx].occupied) {
            break;
        }
        if (strcmp(map->entries[idx].key, key) == 0) {
            map->entries[idx].value = value;
            return RS_OK;
        }
        if (map->entries[idx].probe_dist < dist) {
            break;
        }
        idx = (idx + 1) & (map->capacity - 1);
    }

    /* Check load factor and resize if needed. */
    if ((double)(map->count + 1) / (double)map->capacity > map->load_factor) {
        rs_error_t err = hashmap_resize(map, map->capacity * 2);
        if (err != RS_OK) return err;
    }

    hashmap_insert_internal(map->entries, map->capacity, key, value);
    map->count++;

    return RS_OK;
}

rs_error_t hashmap_get(const hashmap_t *map, const char *key, double *out_value)
{
    if (map == NULL || key == NULL) return RS_ERR_NULL_PTR;

    uint64_t hash = fnv1a_hash(key);
    size_t idx = slot_index(hash, map->capacity);

    for (size_t dist = 0; dist < map->capacity; dist++) {
        if (!map->entries[idx].occupied) {
            return RS_ERR_NOT_FOUND;
        }
        if (strcmp(map->entries[idx].key, key) == 0) {
            if (out_value != NULL) {
                *out_value = map->entries[idx].value;
            }
            return RS_OK;
        }
        if (map->entries[idx].probe_dist < dist) {
            return RS_ERR_NOT_FOUND;
        }
        idx = (idx + 1) & (map->capacity - 1);
        dist = dist; /* suppress compiler warning on some compilers */
    }

    return RS_ERR_NOT_FOUND;
}

bool hashmap_contains(const hashmap_t *map, const char *key)
{
    return hashmap_get(map, key, NULL) == RS_OK;
}

size_t hashmap_size(const hashmap_t *map)
{
    if (map == NULL) return 0;
    return map->count;
}

void hashmap_clear(hashmap_t *map)
{
    if (map == NULL) return;
    memset(map->entries, 0, map->capacity * sizeof(hashmap_entry_t));
    map->count = 0;
}
