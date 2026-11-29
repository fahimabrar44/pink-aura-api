#ifndef CROSSCART_CART_H
#define CROSSCART_CART_H

#include "config.h"
#include "civetweb.h"
#include "db.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stddef.h>

#define CC_CART_COOKIE_NAME "cc_cart"
#define CC_CART_TOKEN_SIZE 64u
#define CC_CART_HASH_SIZE 65u

typedef struct cc_cart_ref {
    char id[40];
    char user_id[40];
    int is_guest;
} cc_cart_ref;

/* CivetWeb request handler for /api/v1/cart. */
int cc_cart_handle(struct mg_connection *conn, void *cbdata);

/*
 * Resolve the request's active cart.
 * Returns 0 when a cart was found/created, 1 when no cart exists and
 * create_guest is false, or the HTTP status of an error already sent.
 */
int cc_cart_resolve(
    struct mg_connection *conn,
    const cc_config *config,
    cc_db *db,
    int create_guest,
    cc_cart_ref *out,
    char *new_token,
    size_t new_token_size
);

/*
 * Build the public cart object. Returns NULL on allocation/query failure.
 * *out_found is 1 when the cart exists. A failed PGresult is returned through
 * *out_error (owned by the caller, must be PQclear'd).
 */
json_object *cc_cart_json(
    cc_db *db,
    const char *cart_id,
    int *out_found,
    PGresult **out_error
);

/* Lowercase SHA-256 hex of a guest cart token. Returns 0 on success. */
int cc_cart_hash_token(const char *token, char *out, size_t out_size);

/* 0 and an empty user_id when no Authorization header is present. */
int cc_cart_optional_user(
    struct mg_connection *conn,
    const cc_config *config,
    char *out,
    size_t out_size
);

/* Read the guest cart token cookie. Returns 1 when found. */
int cc_cart_read_token(struct mg_connection *conn, char *out, size_t out_size);

/* Build the Set-Cookie value. token == NULL/"" clears the cookie. */
int cc_cart_build_cookie(
    const cc_config *config,
    const char *token,
    char *out,
    size_t out_size
);

#endif /* CROSSCART_CART_H */
