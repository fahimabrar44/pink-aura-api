#ifndef CROSSCART_AUTH_H
#define CROSSCART_AUTH_H

#include "config.h"
#include "civetweb.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stddef.h>

typedef struct cc_auth_context {
    char user_id[40];
    char role[32];
    char session_id[40];
} cc_auth_context;

/* CivetWeb request handler for /api/v1/auth. */
int cc_auth_handle(struct mg_connection *conn, void *cbdata);

/*
 * Parse and verify an Authorization: Bearer token.
 * Returns 0 on success, or the HTTP status of an error already sent.
 */
int cc_auth_authenticate(
    struct mg_connection *conn,
    const cc_config *config,
    cc_auth_context *context
);

/* Build the public user object from a row using the auth user column list. */
json_object *cc_auth_user_json(const PGresult *result, int row);

/* Password hashing (Argon2id) used by auth handlers. */
int cc_auth_hash_password(const char *password, char *out, size_t out_size);
int cc_auth_verify_password(const char *encoded_hash, const char *password);

#endif /* CROSSCART_AUTH_H */
