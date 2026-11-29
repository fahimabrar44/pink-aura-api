#include "cart.h"

#include "api_util.h"
#include "app.h"
#include "auth.h"
#include "http.h"
#include "jwt.h"
#include "util/log.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CC_CART_COOKIE_MAX_AGE 2592000
#define CC_CART_COOKIE_SIZE 256u
#define CC_CART_MAX_QUANTITY 99
#define CC_CART_MAX_LINES 500

static int send_db_unavailable(struct mg_connection *conn)
{
    return cc_http_send_error(
        conn,
        503,
        "SERVICE_UNAVAILABLE",
        "The database is temporarily unavailable."
    );
}

static int send_validation_error(struct mg_connection *conn, const char *message)
{
    return cc_http_send_error(
        conn,
        400,
        "VALIDATION_ERROR",
        message != NULL ? message : "The request fields are invalid."
    );
}

static int transaction_begin(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "BEGIN", 0, NULL);

    if (result == NULL) {
        return -1;
    }

    const int ok = cc_db_result_ok(result);
    PQclear(result);
    return ok ? 0 : -1;
}

static void transaction_rollback(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "ROLLBACK", 0, NULL);

    if (result != NULL) {
        PQclear(result);
    }
}

static int transaction_commit(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "COMMIT", 0, NULL);

    if (result == NULL) {
        return -1;
    }

    const int ok = cc_db_result_ok(result);
    PQclear(result);
    return ok ? 0 : -1;
}

int cc_cart_read_token(struct mg_connection *conn, char *out, size_t out_size)
{
    if (conn == NULL || out == NULL || out_size == 0) {
        return 0;
    }

    out[0] = '\0';

    const char *cookie_header = mg_get_header(conn, "Cookie");

    if (cookie_header == NULL) {
        return 0;
    }

    const int length = mg_get_cookie(
        cookie_header,
        CC_CART_COOKIE_NAME,
        out,
        out_size
    );

    if (length <= 0 || (size_t)length >= out_size || out[0] == '\0') {
        out[0] = '\0';
        return 0;
    }

    return 1;
}

int cc_cart_hash_token(const char *token, char *out, size_t out_size)
{
    if (token == NULL || token[0] == '\0' || out == NULL
        || out_size < CC_CART_HASH_SIZE) {
        return -1;
    }

    unsigned char digest[SHA256_DIGEST_LENGTH];

    if (SHA256((const unsigned char *)token, strlen(token), digest) == NULL) {
        return -1;
    }

    static const char hex[] = "0123456789abcdef";

    for (size_t index = 0; index < sizeof digest; ++index) {
        out[index * 2] = hex[(digest[index] >> 4) & 0x0fu];
        out[index * 2 + 1] = hex[digest[index] & 0x0fu];
    }
    out[sizeof digest * 2] = '\0';

    OPENSSL_cleanse(digest, sizeof digest);
    return 0;
}

int cc_cart_build_cookie(
    const cc_config *config,
    const char *token,
    char *out,
    size_t out_size
)
{
    if (config == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    const char *secure = config->cookie_secure ? "; Secure" : "";
    int written = 0;

    if (token != NULL && token[0] != '\0') {
        written = snprintf(
            out,
            out_size,
            "%s=%s; Path=/api/v1; HttpOnly; SameSite=Lax; Max-Age=%d%s",
            CC_CART_COOKIE_NAME,
            token,
            CC_CART_COOKIE_MAX_AGE,
            secure
        );
    } else {
        written = snprintf(
            out,
            out_size,
            "%s=; Path=/api/v1; HttpOnly; SameSite=Lax; Max-Age=0%s",
            CC_CART_COOKIE_NAME,
            secure
        );
    }

    return written >= 0 && (size_t)written < out_size ? 0 : -1;
}

int cc_cart_optional_user(
    struct mg_connection *conn,
    const cc_config *config,
    char *out,
    size_t out_size
)
{
    if (conn == NULL || config == NULL || out == NULL || out_size == 0) {
        return 500;
    }

    out[0] = '\0';

    const char *authorization = mg_get_header(conn, "Authorization");

    if (authorization == NULL || authorization[0] == '\0') {
        return 0;
    }

    if (strncmp(authorization, "Bearer ", 7) != 0) {
        return cc_http_send_error(
            conn,
            401,
            "UNAUTHORIZED",
            "Provide a Bearer access token."
        );
    }

    cc_auth_context context;
    const int auth_status = cc_auth_authenticate(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    if (cc_strlcpy(out, context.user_id, out_size) >= out_size) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not resolve the account.");
    }

    return 0;
}

static int generate_guest_token(
    char *token,
    size_t token_size,
    char *hash,
    size_t hash_size
)
{
    if (token == NULL || hash == NULL || token_size < CC_CART_TOKEN_SIZE
        || hash_size < CC_CART_HASH_SIZE) {
        return -1;
    }

    unsigned char random_bytes[32];

    if (RAND_bytes(random_bytes, (int)sizeof random_bytes) != 1) {
        return -1;
    }

    if (cc_jwt_base64url_encode(
            random_bytes,
            sizeof random_bytes,
            token,
            token_size
        )
        != 0
        || cc_cart_hash_token(token, hash, hash_size) != 0) {
        OPENSSL_cleanse(random_bytes, sizeof random_bytes);
        return -1;
    }

    OPENSSL_cleanse(random_bytes, sizeof random_bytes);
    return 0;
}

static void fill_cart_ref(cc_cart_ref *out, const char *id, const char *user_id, int is_guest)
{
    memset(out, 0, sizeof *out);
    (void)cc_strlcpy(out->id, id, sizeof out->id);

    if (user_id != NULL) {
        (void)cc_strlcpy(out->user_id, user_id, sizeof out->user_id);
    }

    out->is_guest = is_guest;
}

static int select_user_cart(
    struct mg_connection *conn,
    cc_db *db,
    const char *user_id,
    cc_cart_ref *out
)
{
    const char *params[1] = { user_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text FROM carts "
        "WHERE user_id = $1::uuid AND status = 'active'",
        1,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "user cart lookup", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return 1;
    }

    fill_cart_ref(out, PQgetvalue(result, 0, 0), user_id, 0);
    PQclear(result);
    return 0;
}

static int create_user_cart(
    struct mg_connection *conn,
    cc_db *db,
    const char *user_id,
    cc_cart_ref *out
)
{
    const char *params[1] = { user_id };
    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO carts (user_id, expires_at) "
        "VALUES ($1::uuid, now() + interval '30 days') RETURNING id::text",
        1,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        char sqlstate_copy[8];
        const char *sqlstate = cc_db_sqlstate(result);
        sqlstate_copy[0] = '\0';

        if (sqlstate != NULL) {
            (void)cc_strlcpy(sqlstate_copy, sqlstate, sizeof sqlstate_copy);
        }

        PQclear(result);

        if (sqlstate_copy[0] != '\0' && strcmp(sqlstate_copy, "23505") == 0) {
            const int selected = select_user_cart(conn, db, user_id, out);
            return selected;
        }

        return send_db_unavailable(conn);
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_db_unavailable(conn);
    }

    fill_cart_ref(out, PQgetvalue(result, 0, 0), user_id, 0);
    PQclear(result);
    return 0;
}

static int select_guest_cart(
    struct mg_connection *conn,
    cc_db *db,
    const char *token_hash,
    cc_cart_ref *out
)
{
    const char *params[1] = { token_hash };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text FROM carts "
        "WHERE guest_token_hash = $1 AND status = 'active'",
        1,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "guest cart lookup", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return 1;
    }

    fill_cart_ref(out, PQgetvalue(result, 0, 0), NULL, 1);
    PQclear(result);
    return 0;
}

int cc_cart_resolve(
    struct mg_connection *conn,
    const cc_config *config,
    cc_db *db,
    int create_guest,
    cc_cart_ref *out,
    char *new_token,
    size_t new_token_size
)
{
    if (conn == NULL || config == NULL || db == NULL || out == NULL) {
        return 500;
    }

    memset(out, 0, sizeof *out);

    if (new_token != NULL && new_token_size > 0) {
        new_token[0] = '\0';
    }

    char user_id[40];
    const int auth_status = cc_cart_optional_user(conn, config, user_id, sizeof user_id);

    if (auth_status != 0) {
        return auth_status;
    }

    if (user_id[0] != '\0') {
        int selected = select_user_cart(conn, db, user_id, out);

        if (selected != 1) {
            return selected;
        }

        if (!create_guest) {
            return 1;
        }

        return create_user_cart(conn, db, user_id, out);
    }

    char token[CC_CART_TOKEN_SIZE];
    const int has_token = cc_cart_read_token(conn, token, sizeof token);

    if (has_token) {
        char token_hash[CC_CART_HASH_SIZE];

        if (cc_cart_hash_token(token, token_hash, sizeof token_hash) == 0) {
            const int selected = select_guest_cart(conn, db, token_hash, out);

            if (selected != 1) {
                return selected;
            }
        }
    }

    if (!create_guest) {
        return 1;
    }

    char new_guest_token[CC_CART_TOKEN_SIZE];
    char new_hash[CC_CART_HASH_SIZE];

    if (generate_guest_token(
            new_guest_token,
            sizeof new_guest_token,
            new_hash,
            sizeof new_hash
        )
        != 0) {
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not create a guest cart."
        );
    }

    const char *params[1] = { new_hash };
    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO carts (guest_token_hash, expires_at) "
        "VALUES ($1, now() + interval '30 days') RETURNING id::text",
        1,
        params
    );

    if (result == NULL) {
        OPENSSL_cleanse(new_guest_token, sizeof new_guest_token);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result) || PQntuples(result) != 1) {
        if (cc_db_result_ok(result)) {
            PQclear(result);
        } else {
            const int sent = cc_api_send_db_error(conn, "guest cart create", result, db);
            PQclear(result);
            return sent;
        }
        OPENSSL_cleanse(new_guest_token, sizeof new_guest_token);
        return send_db_unavailable(conn);
    }

    fill_cart_ref(out, PQgetvalue(result, 0, 0), NULL, 1);
    PQclear(result);

    if (new_token != NULL && new_token_size > 0
        && cc_strlcpy(new_token, new_guest_token, new_token_size) >= new_token_size) {
        OPENSSL_cleanse(new_guest_token, sizeof new_guest_token);
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not create a guest cart."
        );
    }

    OPENSSL_cleanse(new_guest_token, sizeof new_guest_token);
    return 0;
}

json_object *cc_cart_json(
    cc_db *db,
    const char *cart_id,
    int *out_found,
    PGresult **out_error
)
{
    if (out_found != NULL) {
        *out_found = 0;
    }
    if (out_error != NULL) {
        *out_error = NULL;
    }

    if (db == NULL || cart_id == NULL) {
        return NULL;
    }

    const char *params[1] = { cart_id };
    PGresult *cart_result = cc_db_exec(
        db,
        "SELECT id::text, status FROM carts WHERE id = $1::uuid",
        1,
        params
    );

    if (cart_result == NULL) {
        return NULL;
    }

    if (!cc_db_result_ok(cart_result)) {
        if (out_error != NULL) {
            *out_error = cart_result;
        } else {
            PQclear(cart_result);
        }
        return NULL;
    }

    if (PQntuples(cart_result) != 1) {
        PQclear(cart_result);
        return NULL;
    }

    char id[40];
    (void)cc_strlcpy(id, PQgetvalue(cart_result, 0, 0), sizeof id);
    PQclear(cart_result);

    if (out_found != NULL) {
        *out_found = 1;
    }

    PGresult *item_result = cc_db_exec(
        db,
        "SELECT ci.id::text, ci.variant_id::text, p.id::text, p.slug, "
        "COALESCE(NULLIF(p.name_en, ''), p.name), v.name, "
        "(SELECT pi.url FROM product_images pi WHERE pi.product_id = p.id "
        "ORDER BY pi.is_primary DESC, pi.sort_order, pi.id LIMIT 1), "
        "ci.quantity, COALESCE(v.price, p.price), "
        "(COALESCE(v.price, p.price) * ci.quantity)::bigint, "
        "COALESCE(("
        "SELECT SUM(b.qty_remaining) FROM inventory_batches b "
        "WHERE b.variant_id = v.id "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint "
        "FROM cart_items ci "
        "JOIN product_variants v ON v.id = ci.variant_id "
        "JOIN products p ON p.id = v.product_id "
        "WHERE ci.cart_id = $1::uuid "
        "ORDER BY ci.created_at, ci.id",
        1,
        params
    );

    if (item_result == NULL) {
        return NULL;
    }

    if (!cc_db_result_ok(item_result)) {
        if (out_error != NULL) {
            *out_error = item_result;
        } else {
            PQclear(item_result);
        }
        return NULL;
    }

    json_object *cart = json_object_new_object();
    json_object *items = json_object_new_array();

    if (cart == NULL || items == NULL) {
        json_object_put(cart);
        json_object_put(items);
        PQclear(item_result);
        return NULL;
    }

    long long item_count = 0;
    long long subtotal = 0;

    for (int row = 0; row < PQntuples(item_result); ++row) {
        json_object *item = json_object_new_object();

        if (item == NULL) {
            continue;
        }

        cc_api_add_pg_string(item, "id", item_result, row, 0);
        cc_api_add_pg_string(item, "variant_id", item_result, row, 1);
        cc_api_add_pg_string(item, "product_id", item_result, row, 2);
        cc_api_add_pg_string(item, "product_slug", item_result, row, 3);
        cc_api_add_pg_string(item, "product_name", item_result, row, 4);
        cc_api_add_pg_string(item, "variant_name", item_result, row, 5);
        cc_api_add_pg_string(item, "image_url", item_result, row, 6);

        const long long quantity = PQgetisnull(item_result, row, 7)
            ? 0
            : strtoll(PQgetvalue(item_result, row, 7), NULL, 10);
        const long long line_total = PQgetisnull(item_result, row, 9)
            ? 0
            : strtoll(PQgetvalue(item_result, row, 9), NULL, 10);
        const long long stock = PQgetisnull(item_result, row, 10)
            ? 0
            : strtoll(PQgetvalue(item_result, row, 10), NULL, 10);

        cc_api_add_pg_int64(item, "quantity", item_result, row, 7);
        cc_api_add_pg_int64(item, "unit_price", item_result, row, 8);
        json_object_object_add(item, "line_total", json_object_new_int64(line_total));
        json_object_object_add(item, "stock", json_object_new_int64(stock));

        item_count += quantity;
        subtotal += line_total;
        json_object_array_add(items, item);
    }

    PQclear(item_result);

    json_object_object_add(cart, "id", json_object_new_string(id));
    json_object_object_add(cart, "items", items);
    json_object_object_add(cart, "item_count", json_object_new_int64(item_count));
    json_object_object_add(cart, "subtotal", json_object_new_int64(subtotal));
    json_object_object_add(cart, "currency", json_object_new_string("INR"));

    return cart;
}

static int send_cart_response(
    struct mg_connection *conn,
    const cc_config *config,
    int status,
    json_object *cart,
    const char *new_token
)
{
    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(cart);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not build the response.");
    }

    json_object_object_add(root, "cart", cart);

    char cookie[CC_CART_COOKIE_SIZE];
    cookie[0] = '\0';

    if (new_token != NULL && new_token[0] != '\0') {
        if (cc_cart_build_cookie(config, new_token, cookie, sizeof cookie) != 0) {
            json_object_put(root);
            return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the cart.");
        }
    }

    const cc_http_header header = { .name = "Set-Cookie", .value = cookie };
    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json_ex(
        conn,
        status,
        body,
        cookie[0] != '\0' ? &header : NULL,
        cookie[0] != '\0' ? 1u : 0u
    );

    json_object_put(root);
    return sent;
}

static int load_and_send_cart(
    struct mg_connection *conn,
    const cc_config *config,
    cc_db *db,
    const cc_cart_ref *cart_ref,
    const char *new_token,
    int status
)
{
    int found = 0;
    PGresult *error_result = NULL;
    json_object *cart = cc_cart_json(db, cart_ref->id, &found, &error_result);

    if (error_result != NULL) {
        const int sent = cc_api_send_db_error(conn, "cart load", error_result, db);
        PQclear(error_result);
        return sent;
    }

    if (cart == NULL || !found) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the cart.");
    }

    return send_cart_response(conn, config, status, cart, new_token);
}

static long long variant_stock(cc_db *db, const char *variant_id, int *out_error)
{
    const char *params[1] = { variant_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT COALESCE(SUM(b.qty_remaining), 0)::bigint "
        "FROM inventory_batches b WHERE b.variant_id = $1::uuid "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)",
        1,
        params
    );

    if (result == NULL) {
        *out_error = 1;
        return 0;
    }

    if (!cc_db_result_ok(result) || PQntuples(result) != 1) {
        PQclear(result);
        *out_error = 1;
        return 0;
    }

    const long long stock = PQgetisnull(result, 0, 0)
        ? 0
        : strtoll(PQgetvalue(result, 0, 0), NULL, 10);
    PQclear(result);
    *out_error = 0;
    return stock;
}

static int handle_get_cart(struct mg_connection *conn, const cc_config *config)
{
    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    cc_cart_ref cart_ref;
    char new_token[CC_CART_TOKEN_SIZE];
    const int resolve_status = cc_cart_resolve(
        conn,
        config,
        &db,
        1,
        &cart_ref,
        new_token,
        sizeof new_token
    );

    if (resolve_status != 0) {
        cc_db_close(&db);
        return resolve_status == 1 ? send_db_unavailable(conn) : resolve_status;
    }

    const int sent = load_and_send_cart(conn, config, &db, &cart_ref, new_token, 200);
    cc_db_close(&db);
    return sent;
}

static int handle_add_item(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *variant_value = NULL;
    long long quantity = 0;

    const int variant_kind = cc_api_json_field_string(body, "variant_id", &variant_value);
    const int quantity_kind = cc_api_json_field_int64(
        body,
        "quantity",
        1,
        CC_CART_MAX_QUANTITY,
        &quantity
    );

    if (variant_kind != 1 || variant_value == NULL || quantity_kind != 1) {
        json_object_put(body);
        return send_validation_error(conn, "variant_id and quantity (1..99) are required.");
    }

    char variant_id[40];

    if (cc_strlcpy(variant_id, variant_value, sizeof variant_id) >= sizeof variant_id) {
        json_object_put(body);
        return send_validation_error(conn, "variant_id must be a UUID.");
    }

    json_object_put(body);

    if (!cc_validate_uuid(variant_id)) {
        return send_validation_error(conn, "variant_id must be a UUID.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    cc_cart_ref cart_ref;
    char new_token[CC_CART_TOKEN_SIZE];
    const int resolve_status = cc_cart_resolve(
        conn,
        config,
        &db,
        1,
        &cart_ref,
        new_token,
        sizeof new_token
    );

    if (resolve_status != 0) {
        cc_db_close(&db);
        return resolve_status == 1 ? send_db_unavailable(conn) : resolve_status;
    }

    if (transaction_begin(&db) != 0) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const char *variant_params[1] = { variant_id };
    PGresult *variant_result = cc_db_exec(
        &db,
        "SELECT v.price, v.is_active, p.status, (p.deleted_at IS NULL) "
        "FROM product_variants v JOIN products p ON p.id = v.product_id "
        "WHERE v.id = $1::uuid FOR UPDATE OF v",
        1,
        variant_params
    );

    if (variant_result == NULL || !cc_db_result_ok(variant_result)) {
        if (variant_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "variant lookup", variant_result, &db);
            PQclear(variant_result);
            transaction_rollback(&db);
            cc_db_close(&db);
            return sent;
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (PQntuples(variant_result) != 1) {
        PQclear(variant_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "VARIANT_NOT_FOUND", "The variant was not found.");
    }

    const int active = cc_api_pg_bool(variant_result, 0, 1);
    const int not_deleted = cc_api_pg_bool(variant_result, 0, 3);
    const char *price_text = PQgetvalue(variant_result, 0, 0);
    const char *status_text = PQgetvalue(variant_result, 0, 2);

    char price_copy[32];
    char product_status[32];
    (void)cc_strlcpy(price_copy, price_text, sizeof price_copy);
    (void)cc_strlcpy(product_status, status_text, sizeof product_status);
    PQclear(variant_result);

    if (!active || !not_deleted || strcmp(product_status, "active") != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            409,
            "VARIANT_UNAVAILABLE",
            "This variant is not available."
        );
    }

    int stock_error = 0;
    const long long stock = variant_stock(&db, variant_id, &stock_error);

    if (stock_error) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const char *item_params[2] = { cart_ref.id, variant_id };
    PGresult *item_result = cc_db_exec(
        &db,
        "SELECT id::text, quantity FROM cart_items "
        "WHERE cart_id = $1::uuid AND variant_id = $2::uuid FOR UPDATE",
        2,
        item_params
    );

    if (item_result == NULL || !cc_db_result_ok(item_result)) {
        if (item_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "cart item lookup", item_result, &db);
            PQclear(item_result);
            transaction_rollback(&db);
            cc_db_close(&db);
            return sent;
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    long long new_quantity = quantity;

    if (PQntuples(item_result) == 1) {
        const long long existing = PQgetisnull(item_result, 0, 1)
            ? 0
            : strtoll(PQgetvalue(item_result, 0, 1), NULL, 10);
        new_quantity = existing + quantity;
    }

    if (new_quantity > CC_CART_MAX_QUANTITY) {
        new_quantity = CC_CART_MAX_QUANTITY;
    }

    if (stock <= 0 || new_quantity > stock) {
        PQclear(item_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            409,
            "OUT_OF_STOCK",
            "The requested quantity is not available in stock."
        );
    }

    if (PQntuples(item_result) == 1) {
        char quantity_text[32];
        (void)snprintf(quantity_text, sizeof quantity_text, "%lld", new_quantity);

        const char *update_params[3] = {
            PQgetvalue(item_result, 0, 0),
            quantity_text,
            price_copy
        };

        PGresult *update_result = cc_db_exec(
            &db,
            "UPDATE cart_items SET quantity = $2::int, added_price = $3::bigint "
            "WHERE id = $1::uuid",
            3,
            update_params
        );

        if (update_result == NULL || !cc_db_result_ok(update_result)) {
            if (update_result != NULL) {
                PQclear(update_result);
            }
            PQclear(item_result);
            transaction_rollback(&db);
            cc_db_close(&db);
            return send_db_unavailable(conn);
        }

        PQclear(update_result);
    } else {
        char quantity_text[32];
        (void)snprintf(quantity_text, sizeof quantity_text, "%lld", new_quantity);
        const char *insert_params[4] = {
            cart_ref.id,
            variant_id,
            quantity_text,
            price_copy
        };
        PGresult *insert_result = cc_db_exec(
            &db,
            "INSERT INTO cart_items (cart_id, variant_id, quantity, added_price) "
            "VALUES ($1::uuid, $2::uuid, $3::int, $4::bigint)",
            4,
            insert_params
        );

        if (insert_result == NULL || !cc_db_result_ok(insert_result)) {
            char sqlstate_copy[8];
            const char *sqlstate = insert_result != NULL
                ? cc_db_sqlstate(insert_result)
                : NULL;
            sqlstate_copy[0] = '\0';

            if (sqlstate != NULL) {
                (void)cc_strlcpy(sqlstate_copy, sqlstate, sizeof sqlstate_copy);
            }

            if (insert_result != NULL) {
                PQclear(insert_result);
            }
            PQclear(item_result);
            transaction_rollback(&db);
            cc_db_close(&db);

            if (sqlstate_copy[0] != '\0' && strcmp(sqlstate_copy, "23505") == 0) {
                return cc_http_send_error(
                    conn,
                    409,
                    "CONFLICT",
                    "The cart changed concurrently. Please retry."
                );
            }

            return send_db_unavailable(conn);
        }

        PQclear(insert_result);
    }

    PQclear(item_result);

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const int sent = load_and_send_cart(conn, config, &db, &cart_ref, new_token, 200);
    cc_db_close(&db);
    return sent;
}

static int handle_update_item(
    struct mg_connection *conn,
    const cc_config *config,
    const char *item_id
)
{
    if (!cc_validate_uuid(item_id)) {
        return cc_http_send_error(conn, 404, "CART_ITEM_NOT_FOUND", "The cart item was not found.");
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    long long quantity = 0;

    if (cc_api_json_field_int64(body, "quantity", 1, CC_CART_MAX_QUANTITY, &quantity) != 1) {
        json_object_put(body);
        return send_validation_error(conn, "quantity (1..99) is required.");
    }

    json_object_put(body);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    cc_cart_ref cart_ref;
    const int resolve_status = cc_cart_resolve(
        conn,
        config,
        &db,
        0,
        &cart_ref,
        NULL,
        0
    );

    if (resolve_status != 0) {
        cc_db_close(&db);
        if (resolve_status == 1) {
            return cc_http_send_error(conn, 404, "CART_NOT_FOUND", "The cart was not found.");
        }
        return resolve_status;
    }

    if (transaction_begin(&db) != 0) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const char *item_params[2] = { item_id, cart_ref.id };
    PGresult *item_result = cc_db_exec(
        &db,
        "SELECT ci.variant_id::text FROM cart_items ci "
        "WHERE ci.id = $1::uuid AND ci.cart_id = $2::uuid FOR UPDATE OF ci",
        2,
        item_params
    );

    if (item_result == NULL || !cc_db_result_ok(item_result)) {
        if (item_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "cart item lookup", item_result, &db);
            PQclear(item_result);
            transaction_rollback(&db);
            cc_db_close(&db);
            return sent;
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (PQntuples(item_result) != 1) {
        PQclear(item_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "CART_ITEM_NOT_FOUND", "The cart item was not found.");
    }

    char variant_id[40];
    (void)cc_strlcpy(variant_id, PQgetvalue(item_result, 0, 0), sizeof variant_id);
    PQclear(item_result);

    int stock_error = 0;
    const long long stock = variant_stock(&db, variant_id, &stock_error);

    if (stock_error) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (quantity > stock) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            409,
            "OUT_OF_STOCK",
            "The requested quantity is not available in stock."
        );
    }

    char quantity_text[32];
    (void)snprintf(quantity_text, sizeof quantity_text, "%lld", quantity);
    const char *update_params[2] = { item_id, quantity_text };
    PGresult *update_result = cc_db_exec(
        &db,
        "UPDATE cart_items SET quantity = $2::int WHERE id = $1::uuid",
        2,
        update_params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result)) {
        if (update_result != NULL) {
            PQclear(update_result);
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(update_result);

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const int sent = load_and_send_cart(conn, config, &db, &cart_ref, NULL, 200);
    cc_db_close(&db);
    return sent;
}

static int handle_delete_item(
    struct mg_connection *conn,
    const cc_config *config,
    const char *item_id
)
{
    if (!cc_validate_uuid(item_id)) {
        return cc_http_send_error(conn, 404, "CART_ITEM_NOT_FOUND", "The cart item was not found.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    cc_cart_ref cart_ref;
    const int resolve_status = cc_cart_resolve(conn, config, &db, 0, &cart_ref, NULL, 0);

    if (resolve_status != 0) {
        cc_db_close(&db);
        if (resolve_status == 1) {
            return cc_http_send_error(conn, 404, "CART_NOT_FOUND", "The cart was not found.");
        }
        return resolve_status;
    }

    const char *params[2] = { item_id, cart_ref.id };
    PGresult *result = cc_db_exec(
        &db,
        "DELETE FROM cart_items WHERE id = $1::uuid AND cart_id = $2::uuid",
        2,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "cart item delete", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    const int changed = strcmp(PQcmdTuples(result), "1") == 0;
    PQclear(result);
    cc_db_close(&db);

    if (!changed) {
        return cc_http_send_error(conn, 404, "CART_ITEM_NOT_FOUND", "The cart item was not found.");
    }

    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int merge_guest_items(
    struct mg_connection *conn,
    cc_db *db,
    const char *user_cart_id,
    const char *guest_cart_id
)
{
    const char *params[1] = { guest_cart_id };
    PGresult *item_result = cc_db_exec(
        db,
        "SELECT ci.variant_id::text, ci.quantity, ci.added_price, "
        "COALESCE(("
        "SELECT SUM(b.qty_remaining) FROM inventory_batches b "
        "WHERE b.variant_id = ci.variant_id "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint "
        "FROM cart_items ci WHERE ci.cart_id = $1::uuid "
        "ORDER BY ci.created_at, ci.id",
        1,
        params
    );

    if (item_result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(item_result)) {
        const int sent = cc_api_send_db_error(conn, "guest cart items", item_result, db);
        PQclear(item_result);
        return sent;
    }

    for (int row = 0; row < PQntuples(item_result); ++row) {
        const char *variant_id = PQgetvalue(item_result, row, 0);
        const long long guest_quantity = PQgetisnull(item_result, row, 1)
            ? 0
            : strtoll(PQgetvalue(item_result, row, 1), NULL, 10);
        const char *added_price = PQgetisnull(item_result, row, 2)
            ? "0"
            : PQgetvalue(item_result, row, 2);
        const long long stock = PQgetisnull(item_result, row, 3)
            ? 0
            : strtoll(PQgetvalue(item_result, row, 3), NULL, 10);

        if (guest_quantity <= 0 || stock <= 0) {
            continue;
        }

        const char *existing_params[2] = { user_cart_id, variant_id };
        PGresult *existing_result = cc_db_exec(
            db,
            "SELECT quantity FROM cart_items "
            "WHERE cart_id = $1::uuid AND variant_id = $2::uuid FOR UPDATE",
            2,
            existing_params
        );

        if (existing_result == NULL || !cc_db_result_ok(existing_result)) {
            if (existing_result != NULL) {
                PQclear(existing_result);
            }
            PQclear(item_result);
            return send_db_unavailable(conn);
        }

        long long existing_quantity = 0;

        if (PQntuples(existing_result) == 1 && !PQgetisnull(existing_result, 0, 0)) {
            existing_quantity = strtoll(PQgetvalue(existing_result, 0, 0), NULL, 10);
        }

        PQclear(existing_result);

        long long merged = existing_quantity + guest_quantity;

        if (merged > CC_CART_MAX_QUANTITY) {
            merged = CC_CART_MAX_QUANTITY;
        }
        if (merged > stock) {
            merged = stock;
        }

        if (merged <= existing_quantity) {
            continue;
        }

        char merged_text[32];
        (void)snprintf(merged_text, sizeof merged_text, "%lld", merged);

        PGresult *upsert_result = NULL;

        if (existing_quantity > 0) {
            const char *update_params[4] = {
                user_cart_id,
                variant_id,
                merged_text,
                added_price
            };
            upsert_result = cc_db_exec(
                db,
                "UPDATE cart_items SET quantity = $3::int, added_price = $4::bigint "
                "WHERE cart_id = $1::uuid AND variant_id = $2::uuid",
                4,
                update_params
            );
        } else {
            const char *insert_params[4] = {
                user_cart_id,
                variant_id,
                merged_text,
                added_price
            };
            upsert_result = cc_db_exec(
                db,
                "INSERT INTO cart_items (cart_id, variant_id, quantity, added_price) "
                "VALUES ($1::uuid, $2::uuid, $3::int, $4::bigint) "
                "ON CONFLICT (cart_id, variant_id) DO UPDATE "
                "SET quantity = LEAST(EXCLUDED.quantity, $3::int), "
                "added_price = EXCLUDED.added_price, updated_at = now()",
                4,
                insert_params
            );
        }

        if (upsert_result == NULL || !cc_db_result_ok(upsert_result)) {
            if (upsert_result != NULL) {
                PQclear(upsert_result);
            }
            PQclear(item_result);
            return send_db_unavailable(conn);
        }

        PQclear(upsert_result);
    }

    PQclear(item_result);
    return 0;
}

static int handle_merge(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;
    const int auth_status = cc_auth_authenticate(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    cc_cart_ref cart_ref;
    const int resolve_status = cc_cart_resolve(conn, config, &db, 1, &cart_ref, NULL, 0);

    if (resolve_status != 0) {
        cc_db_close(&db);
        return resolve_status == 1 ? send_db_unavailable(conn) : resolve_status;
    }

    char guest_token[CC_CART_TOKEN_SIZE];
    const int has_guest = cc_cart_read_token(conn, guest_token, sizeof guest_token);
    char guest_hash[CC_CART_HASH_SIZE];
    int has_guest_hash = 0;

    if (has_guest && cc_cart_hash_token(guest_token, guest_hash, sizeof guest_hash) == 0) {
        has_guest_hash = 1;
    }

    if (transaction_begin(&db) != 0) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (has_guest_hash) {
        const char *guest_params[1] = { guest_hash };
        PGresult *guest_result = cc_db_exec(
            &db,
            "SELECT id::text FROM carts "
            "WHERE guest_token_hash = $1 AND status = 'active' FOR UPDATE",
            1,
            guest_params
        );

        if (guest_result == NULL || !cc_db_result_ok(guest_result)) {
            if (guest_result != NULL) {
                const int sent = cc_api_send_db_error(conn, "guest cart merge", guest_result, &db);
                PQclear(guest_result);
                transaction_rollback(&db);
                cc_db_close(&db);
                return sent;
            }
            transaction_rollback(&db);
            cc_db_close(&db);
            return send_db_unavailable(conn);
        }

        if (PQntuples(guest_result) == 1) {
            char guest_cart_id[40];
            (void)cc_strlcpy(guest_cart_id, PQgetvalue(guest_result, 0, 0), sizeof guest_cart_id);
            PQclear(guest_result);

            if (strcmp(guest_cart_id, cart_ref.id) != 0) {
                const int merge_status = merge_guest_items(
                    conn,
                    &db,
                    cart_ref.id,
                    guest_cart_id
                );

                if (merge_status != 0) {
                    transaction_rollback(&db);
                    cc_db_close(&db);
                    return merge_status;
                }

                const char *clear_params[1] = { guest_cart_id };
                PGresult *clear_result = cc_db_exec(
                    &db,
                    "DELETE FROM cart_items WHERE cart_id = $1::uuid",
                    1,
                    clear_params
                );

                if (clear_result == NULL || !cc_db_result_ok(clear_result)) {
                    if (clear_result != NULL) {
                        PQclear(clear_result);
                    }
                    transaction_rollback(&db);
                    cc_db_close(&db);
                    return send_db_unavailable(conn);
                }

                PQclear(clear_result);

                PGresult *convert_result = cc_db_exec(
                    &db,
                    "UPDATE carts SET status = 'converted', updated_at = now() "
                    "WHERE id = $1::uuid",
                    1,
                    clear_params
                );

                if (convert_result == NULL || !cc_db_result_ok(convert_result)) {
                    if (convert_result != NULL) {
                        PQclear(convert_result);
                    }
                    transaction_rollback(&db);
                    cc_db_close(&db);
                    return send_db_unavailable(conn);
                }

                PQclear(convert_result);
            }
        } else {
            PQclear(guest_result);
        }
    }

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    char cookie[CC_CART_COOKIE_SIZE];
    cookie[0] = '\0';

    if (has_guest && cc_cart_build_cookie(config, NULL, cookie, sizeof cookie) != 0) {
        cookie[0] = '\0';
    }

    int found = 0;
    PGresult *error_result = NULL;
    json_object *cart = cc_cart_json(&db, cart_ref.id, &found, &error_result);
    int sent = 0;

    if (error_result != NULL) {
        sent = cc_api_send_db_error(conn, "cart load", error_result, &db);
        PQclear(error_result);
    } else if (cart == NULL || !found) {
        sent = cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the cart.");
    } else {
        json_object *root = json_object_new_object();

        if (root == NULL) {
            json_object_put(cart);
            sent = cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the cart.");
        } else {
            json_object_object_add(root, "cart", cart);
            const cc_http_header header = { .name = "Set-Cookie", .value = cookie };
            const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
            sent = cc_http_send_json_ex(
                conn,
                200,
                body,
                cookie[0] != '\0' ? &header : NULL,
                cookie[0] != '\0' ? 1u : 0u
            );
            json_object_put(root);
        }
    }

    cc_db_close(&db);
    return sent;
}

static int handle_clear_cart(struct mg_connection *conn, const cc_config *config)
{
    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    cc_cart_ref cart_ref;
    const int resolve_status = cc_cart_resolve(conn, config, &db, 0, &cart_ref, NULL, 0);

    if (resolve_status == 1) {
        cc_db_close(&db);
        return cc_http_send_empty_ex(conn, 204, NULL, 0);
    }
    if (resolve_status != 0) {
        cc_db_close(&db);
        return resolve_status;
    }

    const char *params[1] = { cart_ref.id };
    PGresult *result = cc_db_exec(
        &db,
        "DELETE FROM cart_items WHERE cart_id = $1::uuid",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "cart clear", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    PQclear(result);
    cc_db_close(&db);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

int cc_cart_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/cart", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (suffix[0] == '\0' || strcmp(suffix, "/") == 0) {
        if (cc_http_is_method(conn, "GET") || cc_http_is_method(conn, "HEAD")) {
            return handle_get_cart(conn, &app->config);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_clear_cart(conn, &app->config);
        }
        return cc_http_send_method_not_allowed(
            conn,
            "GET, HEAD, DELETE",
            "Use GET or DELETE for this endpoint."
        );
    }

    if (strcmp(suffix, "/items") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        return handle_add_item(conn, &app->config);
    }

    if (strncmp(suffix, "/items/", 7) == 0) {
        const char *raw_id = suffix + 7;

        if (raw_id[0] == '\0' || strchr(raw_id, '/') != NULL) {
            return cc_http_send_error(
                conn,
                404,
                "CART_ITEM_NOT_FOUND",
                "The cart item was not found."
            );
        }

        char decoded[64];

        if (cc_api_decode_path(raw_id, decoded, sizeof decoded) != 0) {
            return cc_http_send_error(
                conn,
                404,
                "CART_ITEM_NOT_FOUND",
                "The cart item was not found."
            );
        }

        if (cc_http_is_method(conn, "PATCH")) {
            return handle_update_item(conn, &app->config, decoded);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_delete_item(conn, &app->config, decoded);
        }

        return cc_http_send_method_not_allowed(
            conn,
            "PATCH, DELETE",
            "Use PATCH or DELETE for this endpoint."
        );
    }

    if (strcmp(suffix, "/merge") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        return handle_merge(conn, &app->config);
    }

    return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
}
