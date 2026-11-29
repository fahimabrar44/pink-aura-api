#include "api_util.h"

#include "util/log.h"
#include "util/strings.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Returns 0 on success, 1 when the body is too large, -1 when it is malformed. */
static int read_request_body(
    struct mg_connection *conn,
    char **out_body,
    size_t *out_length
)
{
    const char *content_length_header = mg_get_header(conn, "Content-Length");
    size_t expected_length = 0;
    int has_content_length = 0;

    if (content_length_header != NULL) {
        if (content_length_header[0] == '\0' || content_length_header[0] == '-') {
            return -1;
        }

        errno = 0;
        char *end = NULL;
        const unsigned long long parsed = strtoull(content_length_header, &end, 10);

        if (end == content_length_header || *end != '\0') {
            return -1;
        }
        if (errno != 0 || parsed > CC_API_MAX_BODY) {
            return 1;
        }

        expected_length = (size_t)parsed;
        has_content_length = 1;
    }

    char *buffer = malloc(CC_API_MAX_BODY + 1);

    if (buffer == NULL) {
        return -1;
    }

    size_t total = 0;

    while (total <= CC_API_MAX_BODY) {
        const size_t remaining = (CC_API_MAX_BODY + 1) - total;

        if (remaining == 0) {
            break;
        }

        const int chunk = mg_read(conn, buffer + total, (int)remaining);

        if (chunk < 0) {
            free(buffer);
            return -1;
        }
        if (chunk == 0) {
            break;
        }

        total += (size_t)chunk;

        if (has_content_length && total >= expected_length) {
            break;
        }
    }

    if (total > CC_API_MAX_BODY) {
        free(buffer);
        return 1;
    }

    if (has_content_length && total != expected_length) {
        free(buffer);
        return -1;
    }

    buffer[total] = '\0';
    *out_body = buffer;
    *out_length = total;
    return 0;
}

static int send_body_too_large(struct mg_connection *conn)
{
    return cc_http_send_error(
        conn,
        413,
        "PAYLOAD_TOO_LARGE",
        "The request body exceeds the 64 KiB limit."
    );
}

static int send_invalid_json(struct mg_connection *conn)
{
    return cc_http_send_error(
        conn,
        400,
        "INVALID_JSON",
        "The request body must be a valid JSON object."
    );
}

int cc_api_read_json(struct mg_connection *conn, json_object **out)
{
    if (out == NULL) {
        return 500;
    }

    *out = NULL;

    size_t body_length = 0;
    char *body = NULL;
    const int read_result = read_request_body(conn, &body, &body_length);

    if (read_result == 1) {
        return send_body_too_large(conn);
    }
    if (read_result != 0) {
        return send_invalid_json(conn);
    }

    if (body_length == 0) {
        free(body);
        return send_invalid_json(conn);
    }

    if (body_length > (size_t)INT_MAX) {
        free(body);
        return send_invalid_json(conn);
    }

    json_tokener *tokener = json_tokener_new();

    if (tokener == NULL) {
        free(body);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not parse the request.");
    }

    json_tokener_set_flags(tokener, JSON_TOKENER_STRICT);

    json_object *parsed = json_tokener_parse_ex(tokener, body, (int)body_length);

    if (parsed == NULL) {
        json_tokener_free(tokener);
        free(body);
        return send_invalid_json(conn);
    }

    size_t parsed_end = json_tokener_get_parse_end(tokener);

    while (parsed_end < body_length && isspace((unsigned char)body[parsed_end])) {
        parsed_end += 1;
    }

    const enum json_tokener_error parse_error = json_tokener_get_error(tokener);

    json_tokener_free(tokener);
    free(body);

    if (parse_error != json_tokener_success || parsed_end != body_length
        || !json_object_is_type(parsed, json_type_object)) {
        json_object_put(parsed);
        return send_invalid_json(conn);
    }

    *out = parsed;
    return 0;
}

int cc_api_path_suffix(
    struct mg_connection *conn,
    const char *prefix,
    char *out,
    size_t out_size
)
{
    if (prefix == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    const struct mg_request_info *request = mg_get_request_info(conn);

    if (request == NULL || request->local_uri == NULL) {
        return -1;
    }

    const size_t prefix_length = strlen(prefix);

    if (strncmp(request->local_uri, prefix, prefix_length) != 0) {
        return -1;
    }

    const char *suffix = request->local_uri + prefix_length;

    if (suffix[0] != '\0' && suffix[0] != '/') {
        return -1;
    }

    if (cc_strlcpy(out, suffix, out_size) >= out_size) {
        return -1;
    }

    return 0;
}

int cc_api_decode_path(const char *input, char *out, size_t out_size)
{
    if (input == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    const size_t input_length = strlen(input);

    if (input_length > (size_t)INT_MAX || out_size > (size_t)INT_MAX) {
        return -1;
    }

    const int decoded = mg_url_decode(
        input,
        (int)input_length,
        out,
        (int)out_size,
        0
    );

    return decoded >= 0 ? 0 : -1;
}

int cc_api_query_param(
    struct mg_connection *conn,
    const char *name,
    char *out,
    size_t out_size
)
{
    if (name == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    const struct mg_request_info *request = mg_get_request_info(conn);

    if (request == NULL || request->query_string == NULL || request->query_string[0] == '\0') {
        return 0;
    }

    const size_t name_length = strlen(name);
    const char *cursor = request->query_string;

    while (*cursor != '\0') {
        const char *ampersand = strchr(cursor, '&');
        const size_t pair_length = ampersand != NULL
            ? (size_t)(ampersand - cursor)
            : strlen(cursor);

        const char *equals = memchr(cursor, '=', pair_length);

        if (equals != NULL && (size_t)(equals - cursor) == name_length
            && strncmp(cursor, name, name_length) == 0) {
            const char *value = equals + 1;
            const size_t value_length = pair_length - (size_t)(equals - cursor) - 1;

            if (value_length > (size_t)INT_MAX || out_size > (size_t)INT_MAX) {
                return -1;
            }

            const int decoded = mg_url_decode(
                value,
                (int)value_length,
                out,
                (int)out_size,
                1
            );

            return decoded >= 0 ? 1 : -1;
        }

        if (ampersand == NULL) {
            break;
        }
        cursor = ampersand + 1;
    }

    return 0;
}

int cc_api_parse_long(const char *text, long minimum, long maximum, long *out)
{
    if (text == NULL || text[0] == '\0' || out == NULL) {
        return -1;
    }

    errno = 0;
    char *end = NULL;
    const long parsed = strtol(text, &end, 10);

    if (errno != 0 || end == text || *end != '\0' || parsed < minimum || parsed > maximum) {
        return -1;
    }

    *out = parsed;
    return 0;
}

int cc_api_parse_bool(const char *text, int *out)
{
    if (text == NULL || out == NULL) {
        return -1;
    }

    if (strcmp(text, "true") == 0 || strcmp(text, "1") == 0) {
        *out = 1;
        return 0;
    }
    if (strcmp(text, "false") == 0 || strcmp(text, "0") == 0) {
        *out = 0;
        return 0;
    }

    return -1;
}

int cc_api_json_field_string(json_object *object, const char *key, const char **out)
{
    if (object == NULL || key == NULL || out == NULL) {
        return -1;
    }

    json_object *value = NULL;

    if (!json_object_object_get_ex(object, key, &value)) {
        return 0;
    }

    if (value == NULL || json_object_is_type(value, json_type_null)) {
        return 2;
    }

    if (!json_object_is_type(value, json_type_string)) {
        return -1;
    }

    *out = json_object_get_string(value);
    return *out != NULL ? 1 : -1;
}

int cc_api_json_field_bool(json_object *object, const char *key, int *out)
{
    if (object == NULL || key == NULL || out == NULL) {
        return -1;
    }

    json_object *value = NULL;

    if (!json_object_object_get_ex(object, key, &value)) {
        return 0;
    }

    if (value == NULL || !json_object_is_type(value, json_type_boolean)) {
        return -1;
    }

    *out = json_object_get_boolean(value) ? 1 : 0;
    return 1;
}

int cc_api_json_field_int64(
    json_object *object,
    const char *key,
    long long minimum,
    long long maximum,
    long long *out
)
{
    if (object == NULL || key == NULL || out == NULL) {
        return -1;
    }

    json_object *value = NULL;

    if (!json_object_object_get_ex(object, key, &value)) {
        return 0;
    }

    if (value == NULL || !json_object_is_type(value, json_type_int)) {
        return -1;
    }

    const long long parsed = (long long)json_object_get_int64(value);

    if (parsed < minimum || parsed > maximum) {
        return -1;
    }

    *out = parsed;
    return 1;
}

int cc_api_json_field_object(json_object *object, const char *key, json_object **out)
{
    if (object == NULL || key == NULL || out == NULL) {
        return -1;
    }

    *out = NULL;

    json_object *value = NULL;

    if (!json_object_object_get_ex(object, key, &value)) {
        return 0;
    }

    if (value == NULL || json_object_is_type(value, json_type_null)) {
        return 2;
    }

    if (!json_object_is_type(value, json_type_object)) {
        return -1;
    }

    *out = value;
    return 1;
}

int cc_api_pagination(
    struct mg_connection *conn,
    int default_limit,
    int maximum_limit,
    int *page,
    int *limit
)
{
    if (page == NULL || limit == NULL || default_limit < 1 || maximum_limit < default_limit) {
        return -1;
    }

    char value[32];
    int found = cc_api_query_param(conn, "page", value, sizeof value);

    if (found < 0) {
        return -1;
    }

    *page = 1;

    if (found == 1) {
        long parsed = 0;

        if (cc_api_parse_long(value, 1, 1000000, &parsed) != 0) {
            return -1;
        }
        *page = (int)parsed;
    }

    found = cc_api_query_param(conn, "limit", value, sizeof value);

    if (found < 0) {
        return -1;
    }

    *limit = default_limit;

    if (found == 1) {
        long parsed = 0;

        if (cc_api_parse_long(value, 1, maximum_limit, &parsed) != 0) {
            return -1;
        }
        *limit = (int)parsed;
    }

    return 0;
}

json_object *cc_api_pg_string(const PGresult *result, int row, int column)
{
    if (result == NULL || PQgetisnull(result, row, column)) {
        return NULL;
    }

    return json_object_new_string(PQgetvalue(result, row, column));
}

json_object *cc_api_pg_int64(const PGresult *result, int row, int column)
{
    if (result == NULL || PQgetisnull(result, row, column)) {
        return NULL;
    }

    errno = 0;
    const long long parsed = strtoll(PQgetvalue(result, row, column), NULL, 10);
    return json_object_new_int64(errno == 0 ? parsed : 0);
}

json_object *cc_api_pg_double(const PGresult *result, int row, int column)
{
    if (result == NULL || PQgetisnull(result, row, column)) {
        return NULL;
    }

    errno = 0;
    const double parsed = strtod(PQgetvalue(result, row, column), NULL);
    return json_object_new_double(errno == 0 ? parsed : 0.0);
}

int cc_api_pg_bool(const PGresult *result, int row, int column)
{
    if (result == NULL || PQgetisnull(result, row, column)) {
        return 0;
    }

    return PQgetvalue(result, row, column)[0] == 't';
}

void cc_api_add_pg_string(
    json_object *object,
    const char *key,
    const PGresult *result,
    int row,
    int column
)
{
    json_object_object_add(object, key, cc_api_pg_string(result, row, column));
}

void cc_api_add_pg_int64(
    json_object *object,
    const char *key,
    const PGresult *result,
    int row,
    int column
)
{
    json_object_object_add(object, key, cc_api_pg_int64(result, row, column));
}

void cc_api_add_pg_bool(
    json_object *object,
    const char *key,
    const PGresult *result,
    int row,
    int column
)
{
    json_object_object_add(object, key, json_object_new_boolean(cc_api_pg_bool(result, row, column)));
}

json_object *cc_api_parse_jsonb(const PGresult *result, int row, int column)
{
    if (result == NULL || PQgetisnull(result, row, column)) {
        return json_object_new_object();
    }

    const char *text = PQgetvalue(result, row, column);
    json_object *parsed = json_tokener_parse(text);

    if (parsed == NULL) {
        return json_object_new_object();
    }

    return parsed;
}

int cc_api_send_db_error(
    struct mg_connection *conn,
    const char *operation,
    const PGresult *result,
    const cc_db *db
)
{
    const char *sqlstate = cc_db_sqlstate(result);
    (void)db;

    cc_log_error(
        "database operation failed during %s (sqlstate=%s)",
        operation != NULL ? operation : "unknown",
        sqlstate != NULL ? sqlstate : "none"
    );

    return cc_http_send_error(
        conn,
        503,
        "SERVICE_UNAVAILABLE",
        "The database is temporarily unavailable."
    );
}
