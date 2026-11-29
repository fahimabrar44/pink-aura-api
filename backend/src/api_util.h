#ifndef CROSSCART_API_UTIL_H
#define CROSSCART_API_UTIL_H

#include "civetweb.h"
#include "db.h"
#include "http.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stddef.h>

#define CC_API_MAX_BODY 65536u

/*
 * Read and parse a bounded JSON object body (max CC_API_MAX_BODY bytes).
 * On failure a 400/413 response has already been sent and the HTTP status is
 * returned; on success 0 is returned and *out owns a json object.
 */
int cc_api_read_json(struct mg_connection *conn, json_object **out);

/*
 * Extract the suffix after prefix from local_uri.
 * Returns 0 when the URI matched and the suffix starts with '/' or is empty.
 */
int cc_api_path_suffix(
    struct mg_connection *conn,
    const char *prefix,
    char *out,
    size_t out_size
);

/* URL-decode a path segment (does not treat '+' as a space). */
int cc_api_decode_path(const char *input, char *out, size_t out_size);

/*
 * First value of a query parameter, URL-decoded.
 * Returns 1 when found, 0 when absent, -1 when the value is too large.
 */
int cc_api_query_param(
    struct mg_connection *conn,
    const char *name,
    char *out,
    size_t out_size
);

/* Strict long parser for query values. Returns 0 on success. */
int cc_api_parse_long(const char *text, long minimum, long maximum, long *out);

/* Accepts true/false/1/0. Returns 0 on success. */
int cc_api_parse_bool(const char *text, int *out);

/* JSON field helpers: 0 absent, 1 string, 2 null, -1 wrong type. */
int cc_api_json_field_string(json_object *object, const char *key, const char **out);

/* JSON field helper: 0 absent, 1 valid bool, -1 wrong type. */
int cc_api_json_field_bool(json_object *object, const char *key, int *out);

/*
 * JSON field helper for integer values.
 * Returns 0 absent, 1 valid, -1 wrong type/out of range.
 */
int cc_api_json_field_int64(
    json_object *object,
    const char *key,
    long long minimum,
    long long maximum,
    long long *out
);

/* JSON field helper: 0 absent, 1 object, 2 null, -1 wrong type. */
int cc_api_json_field_object(json_object *object, const char *key, json_object **out);

/*
 * Parse the page/limit query parameters.
 * Returns 0 on success, -1 when either value is malformed.
 */
int cc_api_pagination(
    struct mg_connection *conn,
    int default_limit,
    int maximum_limit,
    int *page,
    int *limit
);

/* PostgreSQL text/number helpers. SQL NULL yields NULL. */
json_object *cc_api_pg_string(const PGresult *result, int row, int column);
json_object *cc_api_pg_int64(const PGresult *result, int row, int column);
json_object *cc_api_pg_double(const PGresult *result, int row, int column);

/* True for PostgreSQL boolean 't'. */
int cc_api_pg_bool(const PGresult *result, int row, int column);

/* Add a nullable string/number/bool to an object. */
void cc_api_add_pg_string(
    json_object *object,
    const char *key,
    const PGresult *result,
    int row,
    int column
);
void cc_api_add_pg_int64(
    json_object *object,
    const char *key,
    const PGresult *result,
    int row,
    int column
);
void cc_api_add_pg_bool(
    json_object *object,
    const char *key,
    const PGresult *result,
    int row,
    int column
);

/* Parse a json/jsonb column; SQL NULL/invalid JSON yields an empty object. */
json_object *cc_api_parse_jsonb(const PGresult *result, int row, int column);

/* Log a safe SQLSTATE-only diagnostic and send 503 SERVICE_UNAVAILABLE. */
int cc_api_send_db_error(
    struct mg_connection *conn,
    const char *operation,
    const PGresult *result,
    const cc_db *db
);

#endif /* CROSSCART_API_UTIL_H */
