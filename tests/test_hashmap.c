/**
 * test_hashmap.c -- Unit tests for the open-addressing hashmap.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>

#include "../include/common.h"
#include "../src/hashmap.h"

/* Import test macros from test_main.c (linked together). */
extern int tests_run, tests_passed, tests_failed;

#define TEST_ASSERT(cond) \
    do { \
        tests_run++; \
        if (!(cond)) { \
            tests_failed++; \
            fprintf(stderr, "  FAIL: %s (line %d): %s\n", \
                    __func__, __LINE__, #cond); \
            return; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#define TEST_ASSERT_DOUBLE_EQ(a, b, eps) \
    do { \
        tests_run++; \
        if (fabs((a) - (b)) > (eps)) { \
            tests_failed++; \
            fprintf(stderr, "  FAIL: %s (line %d): %.6f != %.6f (eps=%.6f)\n", \
                    __func__, __LINE__, (double)(a), (double)(b), (double)(eps)); \
            return; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

/* --------------------------------------------------------------------------
 * Tests
 * -------------------------------------------------------------------------- */

void test_hashmap_create(void)
{
    hashmap_t *map = hashmap_create(64);
    TEST_ASSERT(map != NULL);
    TEST_ASSERT(hashmap_size(map) == 0);
    hashmap_destroy(map);
}

void test_hashmap_put_get(void)
{
    hashmap_t *map = hashmap_create(64);
    TEST_ASSERT(map != NULL);

    rs_error_t err = hashmap_put(map, "key1", 42.0);
    TEST_ASSERT(err == RS_OK);

    err = hashmap_put(map, "key2", 99.5);
    TEST_ASSERT(err == RS_OK);

    double val = 0.0;
    err = hashmap_get(map, "key1", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 42.0, 0.001);

    err = hashmap_get(map, "key2", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 99.5, 0.001);

    TEST_ASSERT(hashmap_size(map) == 2);

    hashmap_destroy(map);
}

void test_hashmap_update(void)
{
    hashmap_t *map = hashmap_create(64);

    hashmap_put(map, "counter", 1.0);
    hashmap_put(map, "counter", 2.0);
    hashmap_put(map, "counter", 3.0);

    double val = 0.0;
    rs_error_t err = hashmap_get(map, "counter", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 3.0, 0.001);

    /* Size should still be 1 (updates, not new entries). */
    TEST_ASSERT(hashmap_size(map) == 1);

    hashmap_destroy(map);
}

void test_hashmap_not_found(void)
{
    hashmap_t *map = hashmap_create(64);

    double val = 0.0;
    rs_error_t err = hashmap_get(map, "nonexistent", &val);
    TEST_ASSERT(err == RS_ERR_NOT_FOUND);

    hashmap_put(map, "exists", 1.0);
    err = hashmap_get(map, "doesnt_exist", &val);
    TEST_ASSERT(err == RS_ERR_NOT_FOUND);

    hashmap_destroy(map);
}

void test_hashmap_contains(void)
{
    hashmap_t *map = hashmap_create(64);

    hashmap_put(map, "alpha", 1.0);
    hashmap_put(map, "beta", 2.0);

    TEST_ASSERT(hashmap_contains(map, "alpha") == true);
    TEST_ASSERT(hashmap_contains(map, "beta") == true);
    TEST_ASSERT(hashmap_contains(map, "gamma") == false);

    hashmap_destroy(map);
}

void test_hashmap_clear(void)
{
    hashmap_t *map = hashmap_create(64);

    hashmap_put(map, "a", 1.0);
    hashmap_put(map, "b", 2.0);
    hashmap_put(map, "c", 3.0);
    TEST_ASSERT(hashmap_size(map) == 3);

    hashmap_clear(map);
    TEST_ASSERT(hashmap_size(map) == 0);
    TEST_ASSERT(hashmap_contains(map, "a") == false);
    TEST_ASSERT(hashmap_contains(map, "b") == false);

    /* Can insert after clear. */
    hashmap_put(map, "d", 4.0);
    TEST_ASSERT(hashmap_size(map) == 1);

    double val = 0.0;
    TEST_ASSERT(hashmap_get(map, "d", &val) == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 4.0, 0.001);

    hashmap_destroy(map);
}

void test_hashmap_many_entries(void)
{
    hashmap_t *map = hashmap_create(16); /* Small initial capacity to force resizes. */

    /* Insert 1000 entries. */
    char key[64];
    for (int i = 0; i < 1000; i++) {
        snprintf(key, sizeof(key), "key_%d", i);
        rs_error_t err = hashmap_put(map, key, (double)i);
        TEST_ASSERT(err == RS_OK);
    }

    TEST_ASSERT(hashmap_size(map) == 1000);

    /* Verify all entries are retrievable. */
    for (int i = 0; i < 1000; i++) {
        snprintf(key, sizeof(key), "key_%d", i);
        double val = -1.0;
        rs_error_t err = hashmap_get(map, key, &val);
        TEST_ASSERT(err == RS_OK);
        TEST_ASSERT_DOUBLE_EQ(val, (double)i, 0.001);
    }

    hashmap_destroy(map);
}

void test_hashmap_null_safety(void)
{
    /* NULL map operations should not crash. */
    TEST_ASSERT(hashmap_size(NULL) == 0);
    TEST_ASSERT(hashmap_contains(NULL, "key") == false);
    TEST_ASSERT(hashmap_get(NULL, "key", NULL) == RS_ERR_NULL_PTR);
    TEST_ASSERT(hashmap_put(NULL, "key", 1.0) == RS_ERR_NULL_PTR);

    hashmap_t *map = hashmap_create(64);
    TEST_ASSERT(hashmap_put(map, NULL, 1.0) == RS_ERR_NULL_PTR);
    TEST_ASSERT(hashmap_get(map, NULL, NULL) == RS_ERR_NULL_PTR);

    hashmap_destroy(map);
    hashmap_destroy(NULL); /* Should not crash. */
}
