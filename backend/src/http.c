#include "http.h"

#include "util/ids.h"
#include "util/strings.h"

#include <json-c/json.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static char g_cors_origins[512];

void cc_http_set_cors(const char *origins)
{
    if (origins == NULL) {
        g_cors_origins[0] = '\0';
        return;
    }

    (void)cc_strlcpy(g_cors_origins, origins, sizeof g_cors_origins);
}

static int origin_is_allowed(const char *origin)
{
    if (origin == NULL || origin[0] == '\0' || g_cors_origins[0] == '\0') {
        return 0;
    }

    const size_t origin_len = strlen(origin);
    const char *cursor = g_cors_origins;

    while (*cursor != '\0') {
        const char *comma = strchr(cursor, ',');
        const size_t raw_len = comma != NULL ? (size_t)(comma - cursor) : strlen(cursor);

        const char *start = cursor;
        size_t len = raw_len;

        while (len > 0 && isspace((unsigned char)*start)) {
            ++start;
            --len;
        }
        while (len > 0 && isspace((unsigned char)start[len - 1])) {
            --len;
        }

        if (len == origin_len && strncmp(start, origin, len) == 0) {
            return 1;
        }

        if (comma == NULL) {
            break;
        }
        cursor = comma + 1;
    }

    return 0;
}

int cc_http_is_method(struct mg_connection *conn, const char *method)
{
    const struct mg_request_info *request = mg_get_request_info(conn);
    return request != NULL && request->request_method != NULL && method != NULL
        && strcmp(request->request_method, method) == 0;
}

void cc_http_request_id(struct mg_connection *conn, char *out, size_t out_size)
{
    if (out == NULL || out_size == 0) {
        return;
    }

    const char *incoming = mg_get_header(conn, "X-Request-ID");

    if (incoming != NULL && incoming[0] != '\0' && strlen(incoming) <= 64) {
        (void)cc_strlcpy(out, incoming, out_size);
        return;
    }

    if (cc_request_id(out) != 0) {
        (void)cc_strlcpy(out, "req-unavailable", out_size);
    }
}

static void add_cors_headers(struct mg_connection *conn)
{
    const char *origin = mg_get_header(conn, "Origin");

    if (origin == NULL || !origin_is_allowed(origin)) {
        return;
    }

    (void)mg_response_header_add(conn, "Access-Control-Allow-Origin", origin, -1);
    (void)mg_response_header_add(conn, "Access-Control-Allow-Credentials", "true", -1);
    (void)mg_response_header_add(conn, "Vary", "Origin", -1);
}

static void add_extra_headers(
    struct mg_connection *conn,
    const cc_http_header *headers,
    size_t header_count
)
{
    if (headers == NULL) {
        return;
    }

    for (size_t index = 0; index < header_count; ++index) {
        if (headers[index].name == NULL || headers[index].value == NULL) {
            continue;
        }
        (void)mg_response_header_add(
            conn,
            headers[index].name,
            headers[index].value,
            -1
        );
    }
}

static int send_json_with_id(
    struct mg_connection *conn,
    int status,
    const char *body,
    const char *request_id,
    const cc_http_header *headers,
    size_t header_count
)
{
    if (body == NULL) {
        body = "{}";
    }

    if (mg_response_header_start(conn, status) != 0) {
        return 500;
    }

    const size_t body_len = strlen(body);
    char content_length[32];
    (void)snprintf(content_length, sizeof content_length, "%lu", (unsigned long)body_len);

    (void)mg_response_header_add(conn, "Content-Type", "application/json; charset=utf-8", -1);
    (void)mg_response_header_add(conn, "Content-Length", content_length, -1);
    (void)mg_response_header_add(conn, "Cache-Control", "no-store", -1);
    (void)mg_response_header_add(conn, "X-Content-Type-Options", "nosniff", -1);
    (void)mg_response_header_add(conn, "X-Request-ID", request_id, -1);

    add_extra_headers(conn, headers, header_count);
    add_cors_headers(conn);

    if (mg_response_header_send(conn) != 0) {
        return 500;
    }

    if (!cc_http_is_method(conn, "HEAD")) {
        (void)mg_write(conn, body, body_len);
    }

    return status;
}

int cc_http_send_json_ex(
    struct mg_connection *conn,
    int status,
    const char *body,
    const cc_http_header *headers,
    size_t header_count
)
{
    char request_id[65];
    cc_http_request_id(conn, request_id, sizeof request_id);
    return send_json_with_id(conn, status, body, request_id, headers, header_count);
}

int cc_http_send_json(struct mg_connection *conn, int status, const char *body)
{
    return cc_http_send_json_ex(conn, status, body, NULL, 0);
}

int cc_http_send_error_ex(
    struct mg_connection *conn,
    int status,
    const char *code,
    const char *message,
    const cc_http_header *headers,
    size_t header_count
)
{
    char request_id[65];
    cc_http_request_id(conn, request_id, sizeof request_id);

    json_object *root = json_object_new_object();
    json_object *error = json_object_new_object();

    if (root == NULL || error == NULL) {
        json_object_put(root);
        json_object_put(error);
        const char *fallback =
            "{\"error\":{\"code\":\"INTERNAL_ERROR\",\"message\":\"Out of memory\"},"
            "\"request_id\":\"req-unavailable\"}";
        return send_json_with_id(conn, 500, fallback, "req-unavailable", headers, header_count);
    }

    json_object_object_add(error, "code", json_object_new_string(code != NULL ? code : "ERROR"));
    json_object_object_add(
        error,
        "message",
        json_object_new_string(message != NULL ? message : "Request failed")
    );
    json_object_object_add(root, "error", error);
    json_object_object_add(root, "request_id", json_object_new_string(request_id));

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int result = send_json_with_id(
        conn,
        status,
        body,
        request_id,
        headers,
        header_count
    );

    json_object_put(root);

    return result;
}

int cc_http_send_error(
    struct mg_connection *conn,
    int status,
    const char *code,
    const char *message
)
{
    return cc_http_send_error_ex(conn, status, code, message, NULL, 0);
}

int cc_http_send_empty_ex(
    struct mg_connection *conn,
    int status,
    const cc_http_header *headers,
    size_t header_count
)
{
    char request_id[65];
    cc_http_request_id(conn, request_id, sizeof request_id);

    if (status < 200 || status > 599) {
        status = 204;
    }

    if (mg_response_header_start(conn, status) != 0) {
        return 500;
    }

    (void)mg_response_header_add(conn, "Content-Length", "0", -1);
    (void)mg_response_header_add(conn, "Cache-Control", "no-store", -1);
    (void)mg_response_header_add(conn, "X-Content-Type-Options", "nosniff", -1);
    (void)mg_response_header_add(conn, "X-Request-ID", request_id, -1);

    add_extra_headers(conn, headers, header_count);
    add_cors_headers(conn);

    if (mg_response_header_send(conn) != 0) {
        return 500;
    }

    return status;
}

int cc_http_send_preflight(struct mg_connection *conn)
{
    char request_id[65];
    cc_http_request_id(conn, request_id, sizeof request_id);

    if (mg_response_header_start(conn, 204) != 0) {
        return 500;
    }

    (void)mg_response_header_add(conn, "Content-Length", "0", -1);
    (void)mg_response_header_add(conn, "Cache-Control", "no-store", -1);
    (void)mg_response_header_add(conn, "X-Request-ID", request_id, -1);
    (void)mg_response_header_add(
        conn,
        "Access-Control-Allow-Methods",
        "GET, HEAD, POST, PATCH, DELETE, OPTIONS",
        -1
    );
    (void)mg_response_header_add(
        conn,
        "Access-Control-Allow-Headers",
        "Authorization, Content-Type, Idempotency-Key, X-Request-ID",
        -1
    );
    (void)mg_response_header_add(conn, "Access-Control-Max-Age", "600", -1);

    add_cors_headers(conn);

    if (mg_response_header_send(conn) != 0) {
        return 500;
    }

    return 204;
}

int cc_http_send_method_not_allowed(
    struct mg_connection *conn,
    const char *allow,
    const char *message
)
{
    const cc_http_header header = { .name = "Allow", .value = allow };

    return cc_http_send_error_ex(
        conn,
        405,
        "METHOD_NOT_ALLOWED",
        message != NULL ? message : "The HTTP method is not supported for this endpoint.",
        allow != NULL ? &header : NULL,
        allow != NULL ? 1 : 0
    );
}
