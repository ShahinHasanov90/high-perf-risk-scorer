/**
 * parser.h -- Fast CSV parser for customs declarations.
 *
 * Supports streaming line-by-line parsing, quoted fields (RFC 4180),
 * and efficient type conversion. Designed for minimal allocation overhead.
 */

#ifndef RISK_SCORER_PARSER_H
#define RISK_SCORER_PARSER_H

#include "../include/common.h"
#include "../include/declaration.h"

/* --------------------------------------------------------------------------
 * Types
 * -------------------------------------------------------------------------- */

/** Parsed CSV fields for a single line. */
typedef struct {
    char   fields[MAX_FIELDS][MAX_FIELD_LEN]; /* Extracted field values */
    size_t field_count;                        /* Number of fields parsed */
} csv_record_t;

/** CSV parser state (tracks file handle and header mapping). */
typedef struct {
    FILE  *fp;                          /* Input file handle */
    char   line_buf[MAX_LINE_LEN];      /* Line buffer */
    size_t line_number;                 /* Current line number */
    bool   has_header;                  /* Whether first line is header */

    /* Column index mapping (set after parsing header). */
    int    col_decl_id;
    int    col_entity_id;
    int    col_hs_code;
    int    col_declared_value;
    int    col_declared_weight;
    int    col_origin;
    int    col_destination;
    int    col_route;
} csv_parser_t;

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/**
 * Open a CSV file for parsing.
 *
 * @param parser     Parser state to initialize.
 * @param filepath   Path to the CSV file.
 * @param has_header Whether the first line is a header row.
 * @return           RS_OK on success, RS_ERR_FILE_OPEN on failure.
 */
rs_error_t csv_parser_open(csv_parser_t *parser, const char *filepath,
                            bool has_header);

/**
 * Close the CSV file and release parser resources.
 */
void csv_parser_close(csv_parser_t *parser);

/**
 * Parse the next line into a csv_record_t.
 *
 * @param parser  Parser state.
 * @param record  Output record.
 * @return        RS_OK on success, RS_ERR_FILE_READ at EOF,
 *                RS_ERR_PARSE on malformed line.
 */
rs_error_t csv_parser_next_record(csv_parser_t *parser, csv_record_t *record);

/**
 * Convert a csv_record_t into a declaration_t using the column mapping.
 *
 * @param parser  Parser with column mapping (from header).
 * @param record  Parsed CSV record.
 * @param decl    Output declaration.
 * @return        RS_OK on success, RS_ERR_PARSE on conversion failure.
 */
rs_error_t csv_record_to_declaration(const csv_parser_t *parser,
                                      const csv_record_t *record,
                                      declaration_t *decl);

/**
 * Parse a single CSV line into fields.
 *
 * Handles quoted fields with embedded commas and escaped quotes (RFC 4180).
 * This is a low-level function; prefer csv_parser_next_record() for file parsing.
 *
 * @param line        Input line (null-terminated, may be modified).
 * @param fields      Output array of field strings.
 * @param max_fields  Maximum number of fields to extract.
 * @param out_count   Number of fields actually parsed.
 * @return            RS_OK on success, RS_ERR_PARSE on error.
 */
rs_error_t csv_parse_line(const char *line, char fields[][MAX_FIELD_LEN],
                           size_t max_fields, size_t *out_count);

/**
 * Parse a double from a string field.
 *
 * @param field      Null-terminated string.
 * @param out_value  Parsed double value.
 * @return           RS_OK on success, RS_ERR_PARSE on invalid input.
 */
rs_error_t csv_parse_double(const char *field, double *out_value);

#endif /* RISK_SCORER_PARSER_H */
