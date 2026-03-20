/**
 * test_parser.c -- Unit tests for the CSV parser.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>

#include "../include/common.h"
#include "../src/parser.h"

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

#define TEST_ASSERT_STR_EQ(a, b) \
    do { \
        tests_run++; \
        if (strcmp((a), (b)) != 0) { \
            tests_failed++; \
            fprintf(stderr, "  FAIL: %s (line %d): \"%s\" != \"%s\"\n", \
                    __func__, __LINE__, (a), (b)); \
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

void test_parse_simple_line(void)
{
    char fields[MAX_FIELDS][MAX_FIELD_LEN];
    size_t count = 0;
    const char *line = "D001,E100,8471.30,15000.00,250.5,CN,US,CN-US\n";

    rs_error_t err = csv_parse_line(line, fields, MAX_FIELDS, &count);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT(count == 8);
    TEST_ASSERT_STR_EQ(fields[0], "D001");
    TEST_ASSERT_STR_EQ(fields[1], "E100");
    TEST_ASSERT_STR_EQ(fields[2], "8471.30");
    TEST_ASSERT_STR_EQ(fields[3], "15000.00");
    TEST_ASSERT_STR_EQ(fields[4], "250.5");
    TEST_ASSERT_STR_EQ(fields[5], "CN");
    TEST_ASSERT_STR_EQ(fields[6], "US");
    TEST_ASSERT_STR_EQ(fields[7], "CN-US");
}

void test_parse_quoted_field(void)
{
    char fields[MAX_FIELDS][MAX_FIELD_LEN];
    size_t count = 0;
    const char *line = "D001,\"Company, Inc.\",8471.30\n";

    rs_error_t err = csv_parse_line(line, fields, MAX_FIELDS, &count);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT(count == 3);
    TEST_ASSERT_STR_EQ(fields[0], "D001");
    TEST_ASSERT_STR_EQ(fields[1], "Company, Inc.");
    TEST_ASSERT_STR_EQ(fields[2], "8471.30");
}

void test_parse_escaped_quotes(void)
{
    char fields[MAX_FIELDS][MAX_FIELD_LEN];
    size_t count = 0;
    const char *line = "D001,\"She said \"\"hello\"\"\",done\n";

    rs_error_t err = csv_parse_line(line, fields, MAX_FIELDS, &count);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT(count == 3);
    TEST_ASSERT_STR_EQ(fields[0], "D001");
    TEST_ASSERT_STR_EQ(fields[1], "She said \"hello\"");
    TEST_ASSERT_STR_EQ(fields[2], "done");
}

void test_parse_empty_fields(void)
{
    char fields[MAX_FIELDS][MAX_FIELD_LEN];
    size_t count = 0;
    const char *line = "D001,,8471.30,,250.5\n";

    rs_error_t err = csv_parse_line(line, fields, MAX_FIELDS, &count);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT(count == 5);
    TEST_ASSERT_STR_EQ(fields[0], "D001");
    TEST_ASSERT_STR_EQ(fields[1], "");
    TEST_ASSERT_STR_EQ(fields[2], "8471.30");
    TEST_ASSERT_STR_EQ(fields[3], "");
    TEST_ASSERT_STR_EQ(fields[4], "250.5");
}

void test_parse_double_valid(void)
{
    double val = 0.0;
    rs_error_t err;

    err = csv_parse_double("123.45", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 123.45, 0.001);

    err = csv_parse_double("0", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 0.0, 0.001);

    err = csv_parse_double("-42.5", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, -42.5, 0.001);

    err = csv_parse_double("1e3", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 1000.0, 0.001);
}

void test_parse_double_invalid(void)
{
    double val = 0.0;
    rs_error_t err;

    err = csv_parse_double("", &val);
    TEST_ASSERT(err == RS_ERR_PARSE);

    err = csv_parse_double("abc", &val);
    TEST_ASSERT(err == RS_ERR_PARSE);

    err = csv_parse_double(NULL, &val);
    TEST_ASSERT(err == RS_ERR_NULL_PTR);
}

void test_parse_double_whitespace(void)
{
    double val = 0.0;
    rs_error_t err;

    err = csv_parse_double("  99.9  ", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 99.9, 0.001);

    err = csv_parse_double("\t42\n", &val);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT_DOUBLE_EQ(val, 42.0, 0.001);
}

void test_parse_many_fields(void)
{
    char fields[MAX_FIELDS][MAX_FIELD_LEN];
    size_t count = 0;
    const char *line = "a,b,c,d,e,f,g,h,i,j,k,l\n";

    rs_error_t err = csv_parse_line(line, fields, MAX_FIELDS, &count);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT(count == 12);
    TEST_ASSERT_STR_EQ(fields[0], "a");
    TEST_ASSERT_STR_EQ(fields[11], "l");
}

void test_parse_trailing_comma(void)
{
    char fields[MAX_FIELDS][MAX_FIELD_LEN];
    size_t count = 0;
    const char *line = "a,b,c,\n";

    rs_error_t err = csv_parse_line(line, fields, MAX_FIELDS, &count);
    TEST_ASSERT(err == RS_OK);
    TEST_ASSERT(count == 4);
    TEST_ASSERT_STR_EQ(fields[0], "a");
    TEST_ASSERT_STR_EQ(fields[3], "");
}
