/**
 * main.c -- CLI entry point for the high-performance risk scoring engine.
 *
 * Parses command-line arguments, loads configuration, processes an input
 * CSV file of customs declarations, scores each declaration, and writes
 * the results to an output CSV file.
 *
 * Usage:
 *   risk_scorer -i <input.csv> -o <output.csv> [-c <config.conf>] [-v] [-h]
 */

/* clock_gettime/CLOCK_MONOTONIC are POSIX, not ISO C11 (CMake sets -std=c11). */
#define _POSIX_C_SOURCE 199309L

#include "../include/common.h"
#include "../include/declaration.h"
#include "parser.h"
#include "scorer.h"
#include "config.h"

#include <time.h>
#include <getopt.h>

/* Global verbose flag (referenced by RS_LOG_DEBUG macro in common.h). */
bool rs_verbose_enabled = false;

/* --------------------------------------------------------------------------
 * Usage and version
 * -------------------------------------------------------------------------- */

static void print_usage(const char *progname)
{
    printf("Usage: %s [OPTIONS]\n\n", progname);
    printf("High-Performance Risk Scorer v%s\n\n", RISK_SCORER_VERSION_STRING);
    printf("Options:\n");
    printf("  -i <file>   Input CSV file (required)\n");
    printf("  -o <file>   Output CSV file (required)\n");
    printf("  -c <file>   Configuration file (optional)\n");
    printf("  -v          Verbose output\n");
    printf("  -h          Show this help message\n\n");
    printf("Example:\n");
    printf("  %s -i declarations.csv -o scored.csv -c config/default_rules.conf -v\n",
           progname);
}

/* --------------------------------------------------------------------------
 * Output writer
 * -------------------------------------------------------------------------- */

/**
 * Write the CSV header for the scored output file.
 */
static rs_error_t write_output_header(FILE *fp)
{
    if (fp == NULL) return RS_ERR_NULL_PTR;
    fprintf(fp, "decl_id,composite_score,risk_level,price_dev,weight_anom,"
                "first_time,route_freq,hs_tier\n");
    return RS_OK;
}

/**
 * Write a single score result to the output file.
 */
static rs_error_t write_score_result(FILE *fp, const score_result_t *result)
{
    if (fp == NULL || result == NULL) return RS_ERR_NULL_PTR;
    fprintf(fp, "%s,%.4f,%s,%.4f,%.4f,%.4f,%.4f,%.4f\n",
            result->decl_id,
            result->composite_score,
            risk_level_to_string(result->risk_level),
            result->price_deviation,
            result->weight_anomaly,
            result->first_time_entity,
            result->route_frequency,
            result->hs_code_risk_tier);
    return RS_OK;
}

/* --------------------------------------------------------------------------
 * Processing pipeline
 * -------------------------------------------------------------------------- */

/**
 * First pass: read all declarations and build baselines.
 * Returns the number of declarations read, or -1 on error.
 */
static long first_pass(scorer_t *scorer, const char *input_path)
{
    csv_parser_t parser;
    rs_error_t err = csv_parser_open(&parser, input_path, true);
    if (err != RS_OK) {
        RS_LOG_ERROR("Failed to open input file for first pass: %s", input_path);
        return -1;
    }

    csv_record_t record;
    declaration_t decl;
    long count = 0;

    while (csv_parser_next_record(&parser, &record) == RS_OK) {
        if (record.field_count < 8) continue;

        err = csv_record_to_declaration(&parser, &record, &decl);
        if (err != RS_OK) continue;

        scorer_update_baseline(scorer, &decl);
        count++;
    }

    csv_parser_close(&parser);
    return count;
}

/**
 * Second pass: score all declarations and write output.
 * Returns the number of declarations scored, or -1 on error.
 */
static long second_pass(scorer_t *scorer, const char *input_path,
                         const char *output_path)
{
    csv_parser_t parser;
    rs_error_t err = csv_parser_open(&parser, input_path, true);
    if (err != RS_OK) {
        RS_LOG_ERROR("Failed to open input file for scoring: %s", input_path);
        return -1;
    }

    FILE *out_fp = fopen(output_path, "w");
    if (out_fp == NULL) {
        RS_LOG_ERROR("Failed to open output file: %s", output_path);
        csv_parser_close(&parser);
        return -1;
    }

    write_output_header(out_fp);

    csv_record_t record;
    declaration_t decl;
    score_result_t result;
    long count = 0;

    while (csv_parser_next_record(&parser, &record) == RS_OK) {
        if (record.field_count < 8) continue;

        err = csv_record_to_declaration(&parser, &record, &decl);
        if (err != RS_OK) continue;

        err = scorer_score(scorer, &decl, &result);
        if (err != RS_OK) continue;

        write_score_result(out_fp, &result);
        count++;
    }

    fclose(out_fp);
    csv_parser_close(&parser);
    return count;
}

/* --------------------------------------------------------------------------
 * Main
 * -------------------------------------------------------------------------- */

int main(int argc, char *argv[])
{
    char input_path[MAX_PATH_LEN]  = {0};
    char output_path[MAX_PATH_LEN] = {0};
    char config_path[MAX_PATH_LEN] = {0};

    /* Parse command-line arguments. */
    int opt;
    while ((opt = getopt(argc, argv, "i:o:c:vh")) != -1) {
        switch (opt) {
        case 'i':
            rs_strncpy(input_path, optarg, MAX_PATH_LEN);
            break;
        case 'o':
            rs_strncpy(output_path, optarg, MAX_PATH_LEN);
            break;
        case 'c':
            rs_strncpy(config_path, optarg, MAX_PATH_LEN);
            break;
        case 'v':
            rs_verbose_enabled = true;
            break;
        case 'h':
            print_usage(argv[0]);
            return 0;
        default:
            print_usage(argv[0]);
            return 1;
        }
    }

    /* Validate required arguments. */
    if (input_path[0] == '\0' || output_path[0] == '\0') {
        RS_LOG_ERROR("Input (-i) and output (-o) paths are required.");
        print_usage(argv[0]);
        return 1;
    }

    RS_LOG_INFO("High-Performance Risk Scorer v%s", RISK_SCORER_VERSION_STRING);

    /* Load configuration. */
    config_t config;
    if (config_path[0] != '\0') {
        RS_LOG_INFO("Loading config from: %s", config_path);
        rs_error_t err = config_load(&config, config_path);
        if (err != RS_OK) {
            RS_LOG_ERROR("Failed to load configuration.");
            return 1;
        }
    } else {
        RS_LOG_INFO("Using default configuration.");
        config_init_defaults(&config);
    }

    /* Validate configuration. */
    rs_error_t err = config_validate(&config);
    if (err != RS_OK) {
        RS_LOG_ERROR("Configuration validation failed.");
        return 1;
    }

    if (rs_verbose_enabled) {
        config_print(&config);
    }

    /* Create scorer. */
    scorer_t *scorer = scorer_create(&config);
    if (scorer == NULL) {
        RS_LOG_ERROR("Failed to create scorer (out of memory?).");
        return 1;
    }

    /* First pass: build baselines. */
    RS_LOG_INFO("Pass 1: Building baselines from %s ...", input_path);
    struct timespec t_start, t_end;
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    long baseline_count = first_pass(scorer, input_path);
    if (baseline_count < 0) {
        RS_LOG_ERROR("First pass failed.");
        scorer_destroy(scorer);
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &t_end);
    double pass1_sec = (double)(t_end.tv_sec - t_start.tv_sec)
                     + (double)(t_end.tv_nsec - t_start.tv_nsec) / 1e9;
    RS_LOG_INFO("Pass 1 complete: %ld declarations in %.3f sec (%.0f decl/sec)",
                baseline_count, pass1_sec,
                pass1_sec > 0.0 ? (double)baseline_count / pass1_sec : 0.0);

    /* Second pass: score and write output. */
    RS_LOG_INFO("Pass 2: Scoring declarations ...");
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    long scored_count = second_pass(scorer, input_path, output_path);
    if (scored_count < 0) {
        RS_LOG_ERROR("Second pass failed.");
        scorer_destroy(scorer);
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &t_end);
    double pass2_sec = (double)(t_end.tv_sec - t_start.tv_sec)
                     + (double)(t_end.tv_nsec - t_start.tv_nsec) / 1e9;
    RS_LOG_INFO("Pass 2 complete: %ld declarations scored in %.3f sec (%.0f decl/sec)",
                scored_count, pass2_sec,
                pass2_sec > 0.0 ? (double)scored_count / pass2_sec : 0.0);

    RS_LOG_INFO("Output written to: %s", output_path);

    /* Summary. */
    double total_sec = pass1_sec + pass2_sec;
    RS_LOG_INFO("Total: %.3f sec | Throughput: %.0f decl/sec",
                total_sec,
                total_sec > 0.0 ? (double)scored_count / total_sec : 0.0);

    scorer_destroy(scorer);
    return 0;
}
