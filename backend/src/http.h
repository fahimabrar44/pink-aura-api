#ifndef CROSSCART_HTTP_H
#define CROSSCART_HTTP_H

#include "civetweb.h"

#include <stddef.h>

/* A single response header. Names and values must outlive the send call. */
typedef struct cc_http_header {
    const char *name;
    const char *value;
} cc_http_header;

/* Comma-separated allowlist of browser origins; call once before mg_start(). */
void cc_http_set_cors(const char *origins);

/* Send a JSON response with request-id and CORS headers. Returns the HTTP status. */
int cc_http_send_json(struct mg_connection *conn, int status, const char *body);

/* Like cc_http_send_json(), but adds the supplied response headers. */
int cc_http_send_json_ex(
    struct mg_connection *conn,
    int status,
    const char *body,
    const cc_http_header *headers,
    size_t header_count
);

/* Send the standard Pink Aura Wellness error envelope. Returns the HTTP status. */
int cc_http_send_error(
    struct mg_connection *conn,
    int status,
    const char *code,
    const char *message
);

/* Like cc_http_send_error(), but adds the supplied response headers. */
int cc_http_send_error_ex(
    struct mg_connection *conn,
    int status,
    const char *code,
    const char *message,
    const cc_http_header *headers,
    size_t header_count
);

/* Send an empty response (204, or another bodyless status) with headers. */
int cc_http_send_empty_ex(
    struct mg_connection *conn,
    int status,
    const cc_http_header *headers,
    size_t header_count
);

/* Answer a CORS preflight request (204). */
int cc_http_send_preflight(struct mg_connection *conn);

/* Send 405 with an Allow header. Returns 405. */
int cc_http_send_method_not_allowed(
    struct mg_connection *conn,
    const char *allow,
    const char *message
);

int cc_http_is_method(struct mg_connection *conn, const char *method);

/* Read X-Request-ID or generate a new one. out_size should be at least 65. */
void cc_http_request_id(struct mg_connection *conn, char *out, size_t out_size);

#endif /* CROSSCART_HTTP_H */
