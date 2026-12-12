/**
 * parser.c -- Fast CSV parser implementation.
 *
 * Handles RFC 4180 quoted fields, streaming line-by-line parsing,
 * and efficient type conversion for customs declaration data.
 */

#include "parser.h"
#include <errno.h>

/* --------------------------------------------------------------------------
 * Internal helpers
 * -------------------------------------------------------------------------- */

/** Strip leading/trailing whitespace in place, return pointer to start. */
static char *strip_whitespace(char *str)
{
    while (*str == ' ' || *str == '\t') str++;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == ' '  || str[len - 1] == '\t' ||
                       str[len - 1] == '\r'  || str[len - 1] == '\n')) {
        str[--len] = '\0';
    }
    return str;
}

/** Map header column name to parser field index. */
static void map_column(csv_parser_t *parser, const char *name, int col_idx)
{
    if (strcmp(name, "decl_id") == 0)
        parser->col_decl_id = col_idx;
    else if (strcmp(name, "entity_id") == 0)
        parser->col_entity_id = col_idx;
    else if (strcmp(name, "hs_code") == 0)
        parser->col_hs_code = col_idx;
    else if (strcmp(name, "declared_value") == 0)
        parser->col_declared_value = col_idx;
    else if (strcmp(name, "declared_weight") == 0)
        parser->col_declared_weight = col_idx;
    else if (strcmp(name, "origin") == 0)
        parser->col_origin = col_idx;
    else if (strcmp(name, "destination") == 0)
        parser->col_destination = col_idx;
    else if (strcmp(name, "route") == 0)
        parser->col_route = col_idx;
}

/** Parse header line and set up column mapping. */
static rs_error_t parse_header(csv_parser_t *parser)
{
    csv_record_t header;
    rs_error_t err = csv_parser_next_record(parser, &header);
    if (err != RS_OK) return err;

    for (size_t i = 0; i < header.field_count; i++) {
        char *name = strip_whitespace(header.fields[i]);
        map_column(parser, name, (int)i);
    }

    return RS_OK;
}

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

rs_error_t csv_parser_open(csv_parser_t *parser, const char *filepath,
                            bool has_header)
{
    if (parser == NULL || filepath == NULL) return RS_ERR_NULL_PTR;

    memset(parser, 0, sizeof(csv_parser_t));

    parser->fp = fopen(filepath, "r");
    if (parser->fp == NULL) {
        RS_LOG_ERROR("Failed to open file: %s", filepath);
        return RS_ERR_FILE_OPEN;
    }

    parser->has_header = has_header;
    parser->line_number = 0;

    /* Initialize column indices to -1 (unmapped). */
    parser->col_decl_id        = -1;
    parser->col_entity_id      = -1;
    parser->col_hs_code        = -1;
    parser->col_declared_value = -1;
    parser->col_declared_weight = -1;
    parser->col_origin         = -1;
    parser->col_destination    = -1;
    parser->col_route          = -1;

    /* If has header, parse it to set up column mapping. */
    if (has_header) {
        rs_error_t err = parse_header(parser);
        if (err != RS_OK) {
            fclose(parser->fp);
            parser->fp = NULL;
            return err;
        }
    } else {
        /* Assume default column order. */
        parser->col_decl_id        = 0;
        parser->col_entity_id      = 1;
        parser->col_hs_code        = 2;
        parser->col_declared_value = 3;
        parser->col_declared_weight = 4;
        parser->col_origin         = 5;
        parser->col_destination    = 6;
        parser->col_route          = 7;
    }

    return RS_OK;
}

void csv_parser_close(csv_parser_t *parser)
{
    if (parser == NULL) return;
    if (parser->fp != NULL) {
        fclose(parser->fp);
        parser->fp = NULL;
    }
}

rs_error_t csv_parse_line(const char *line, char fields[][MAX_FIELD_LEN],
                           size_t max_fields, size_t *out_count)
{
    if (line == NULL || fields == NULL || out_count == NULL) {
        return RS_ERR_NULL_PTR;
    }

    *out_count = 0;
    size_t field_idx = 0;
    size_t char_idx = 0;
    bool in_quotes = false;
    bool line_ended = false;

    while (*line != '\0' && field_idx < max_fields) {
        char c = *line;

        if (c == '\n' || c == '\r') {
            /* End of line. */
            if (!in_quotes) {
                fields[field_idx][char_idx] = '\0';
                field_idx++;
                line_ended = true;
                break;
            }
            /* Inside quoted field, include the newline. */
            if (char_idx < MAX_FIELD_LEN - 1) {
                fields[field_idx][char_idx++] = c;
            }
            line++;
            continue;
        }

        if (in_quotes) {
            if (c == '"') {
                /* Check for escaped quote (""). */
                if (*(line + 1) == '"') {
                    if (char_idx < MAX_FIELD_LEN - 1) {
                        fields[field_idx][char_idx++] = '"';
                    }
                    line += 2;
                    continue;
                }
                /* End of quoted field. */
                in_quotes = false;
                line++;
                continue;
            }
            if (char_idx < MAX_FIELD_LEN - 1) {
                fields[field_idx][char_idx++] = c;
            }
            line++;
            continue;
        }

        /* Not in quotes. */
        if (c == '"' && char_idx == 0) {
            in_quotes = true;
            line++;
            continue;
        }

        if (c == ',') {
            fields[field_idx][char_idx] = '\0';
            field_idx++;
            char_idx = 0;
            line++;
            continue;
        }

        if (char_idx < MAX_FIELD_LEN - 1) {
            fields[field_idx][char_idx++] = c;
        }
        line++;
    }

    /* Handle last field if line didn't end with newline. */
    if (!line_ended && field_idx < max_fields && (char_idx > 0 || field_idx > 0)) {
        if (char_idx > 0 || (field_idx > 0 && *(line - 1) == ',')) {
            fields[field_idx][char_idx] = '\0';
            field_idx++;
        }
    }

    *out_count = field_idx;
    return RS_OK;
}

rs_error_t csv_parser_next_record(csv_parser_t *parser, csv_record_t *record)
{
    if (parser == NULL || record == NULL) return RS_ERR_NULL_PTR;
    if (parser->fp == NULL) return RS_ERR_FILE_READ;

    memset(record, 0, sizeof(csv_record_t));

    if (fgets(parser->line_buf, MAX_LINE_LEN, parser->fp) == NULL) {
        return RS_ERR_FILE_READ; /* EOF or error */
    }

    parser->line_number++;

    return csv_parse_line(parser->line_buf, record->fields, MAX_FIELDS,
                           &record->field_count);
}

rs_error_t csv_parse_double(const char *field, double *out_value)
{
    if (field == NULL || out_value == NULL) return RS_ERR_NULL_PTR;

    /* Skip leading whitespace. */
    while (*field == ' ' || *field == '\t') field++;

    if (*field == '\0') return RS_ERR_PARSE;

    char *endptr = NULL;
    errno = 0;
    double val = strtod(field, &endptr);

    if (errno == ERANGE || endptr == field) {
        return RS_ERR_PARSE;
    }

    /* Allow trailing whitespace. */
    while (*endptr == ' ' || *endptr == '\t' || *endptr == '\r' || *endptr == '\n') {
        endptr++;
    }

    *out_value = val;
    return RS_OK;
}

rs_error_t csv_record_to_declaration(const csv_parser_t *parser,
                                      const csv_record_t *record,
                                      declaration_t *decl)
{
    if (parser == NULL || record == NULL || decl == NULL) {
        return RS_ERR_NULL_PTR;
    }

    declaration_init(decl);

    int nfields = (int)record->field_count;

    /* Copy string fields. */
    if (parser->col_decl_id >= 0 && parser->col_decl_id < nfields) {
        rs_strncpy(decl->decl_id, record->fields[parser->col_decl_id], MAX_FIELD_LEN);
    }
    if (parser->col_entity_id >= 0 && parser->col_entity_id < nfields) {
        rs_strncpy(decl->entity_id, record->fields[parser->col_entity_id], MAX_FIELD_LEN);
    }
    if (parser->col_hs_code >= 0 && parser->col_hs_code < nfields) {
        rs_strncpy(decl->hs_code, record->fields[parser->col_hs_code], MAX_FIELD_LEN);
    }
    if (parser->col_origin >= 0 && parser->col_origin < nfields) {
        rs_strncpy(decl->origin, record->fields[parser->col_origin], MAX_FIELD_LEN);
    }
    if (parser->col_destination >= 0 && parser->col_destination < nfields) {
        rs_strncpy(decl->destination, record->fields[parser->col_destination], MAX_FIELD_LEN);
    }
    if (parser->col_route >= 0 && parser->col_route < nfields) {
        rs_strncpy(decl->route, record->fields[parser->col_route], MAX_FIELD_LEN);
    }

    /* Parse numeric fields. */
    rs_error_t err;

    if (parser->col_declared_value >= 0 && parser->col_declared_value < nfields) {
        err = csv_parse_double(record->fields[parser->col_declared_value],
                               &decl->declared_value);
        if (err != RS_OK) {
            RS_LOG_ERROR("Failed to parse declared_value at line %zu",
                         ((csv_parser_t *)parser)->line_number);
            return RS_ERR_PARSE;
        }
    }

    if (parser->col_declared_weight >= 0 && parser->col_declared_weight < nfields) {
        err = csv_parse_double(record->fields[parser->col_declared_weight],
                               &decl->declared_weight);
        if (err != RS_OK) {
            RS_LOG_ERROR("Failed to parse declared_weight at line %zu",
                         ((csv_parser_t *)parser)->line_number);
            return RS_ERR_PARSE;
        }
    }

    return RS_OK;
}
