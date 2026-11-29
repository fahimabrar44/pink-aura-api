#include "engagement.h"

#include "api_util.h"
#include "app.h"
#include "auth.h"
#include "db.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static json_object *localized_json(const char *bn, const char *en)
{
    json_object *localized = json_object_new_object();

    if (localized == NULL) {
        return NULL;
    }

    json_object_object_add(localized, "bn", json_object_new_string(bn != NULL ? bn : ""));
    json_object_object_add(localized, "en", json_object_new_string(en != NULL ? en : ""));
    return localized;
}

static int send_json_with_key(
    struct mg_connection *conn,
    int status,
    const char *key,
    json_object *value
)
{
    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(value);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not build the response.");
    }

    json_object_object_add(root, key, value);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, status, body);
    json_object_put(root);
    return sent;
}

static int handle_wishlist_list(struct mg_connection *conn, const cc_config *config)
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

    const char *params[1] = { context.user_id };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT p.id::text, p.slug, "
        "COALESCE(NULLIF(p.name_bn, ''), p.name), "
        "COALESCE(NULLIF(p.name_en, ''), p.name), "
        "p.price, p.compare_at_price, p.avg_rating::text, p.review_count, "
        "COALESCE(("
        "SELECT SUM(b.qty_remaining) FROM product_variants v "
        "JOIN inventory_batches b ON b.variant_id = v.id "
        "WHERE v.product_id = p.id AND v.is_active "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint, "
        "(SELECT pi.url FROM product_images pi WHERE pi.product_id = p.id "
        "ORDER BY pi.is_primary DESC, pi.sort_order, pi.id LIMIT 1), "
        "to_char(w.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM wishlist_items w JOIN products p ON p.id = w.product_id "
        "WHERE w.user_id = $1::uuid AND p.deleted_at IS NULL "
        "ORDER BY w.created_at DESC, p.id",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "wishlist list", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    json_object *products = json_object_new_array();

    if (products == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list the wishlist.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *product = json_object_new_object();

        if (product == NULL) {
            continue;
        }

        cc_api_add_pg_string(product, "id", result, row, 0);
        cc_api_add_pg_string(product, "slug", result, row, 1);

        json_object *name = localized_json(
            PQgetvalue(result, row, 2),
            PQgetvalue(result, row, 3)
        );

        if (name != NULL) {
            json_object_object_add(product, "name", name);
        }

        cc_api_add_pg_int64(product, "price", result, row, 4);
        cc_api_add_pg_int64(product, "compare_at_price", result, row, 5);
        json_object_object_add(product, "rating", cc_api_pg_double(result, row, 6));
        cc_api_add_pg_int64(product, "review_count", result, row, 7);

        const long long stock = PQgetisnull(result, row, 8)
            ? 0
            : strtoll(PQgetvalue(result, row, 8), NULL, 10);
        json_object_object_add(product, "stock_available", json_object_new_int64(stock));
        json_object_object_add(product, "in_stock", json_object_new_boolean(stock > 0));

        cc_api_add_pg_string(product, "image_url", result, row, 9);
        cc_api_add_pg_string(product, "added_at", result, row, 10);
        json_object_object_add(product, "currency", json_object_new_string("INR"));

        json_object_array_add(products, product);
    }

    PQclear(result);
    cc_db_close(&db);

    return send_json_with_key(conn, 200, "products", products);
}

static int handle_wishlist_add(
    struct mg_connection *conn,
    const cc_config *config,
    const char *product_id
)
{
    if (!cc_validate_uuid(product_id)) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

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

    const char *product_params[1] = { product_id };
    PGresult *product_result = cc_db_exec(
        &db,
        "SELECT id::text FROM products WHERE id = $1::uuid "
        "AND status = 'active' AND deleted_at IS NULL",
        1,
        product_params
    );

    if (product_result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(product_result)) {
        const int sent = cc_api_send_db_error(conn, "wishlist product", product_result, &db);
        PQclear(product_result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(product_result) != 1) {
        PQclear(product_result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    PQclear(product_result);

    const char *params[2] = { context.user_id, product_id };
    PGresult *result = cc_db_exec(
        &db,
        "INSERT INTO wishlist_items (user_id, product_id) "
        "VALUES ($1::uuid, $2::uuid) ON CONFLICT (user_id, product_id) DO NOTHING",
        2,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "wishlist add", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    PQclear(result);
    cc_db_close(&db);

    json_object *root = json_object_new_object();
    json_object *item = json_object_new_object();

    if (root == NULL || item == NULL) {
        json_object_put(root);
        json_object_put(item);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the wishlist.");
    }

    json_object_object_add(item, "product_id", json_object_new_string(product_id));
    json_object_object_add(root, "wishlist", item);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 201, body);
    json_object_put(root);
    return sent;
}

static int handle_wishlist_delete(
    struct mg_connection *conn,
    const cc_config *config,
    const char *product_id
)
{
    if (!cc_validate_uuid(product_id)) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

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

    const char *params[2] = { context.user_id, product_id };
    PGresult *result = cc_db_exec(
        &db,
        "DELETE FROM wishlist_items WHERE user_id = $1::uuid AND product_id = $2::uuid",
        2,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "wishlist delete", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    PQclear(result);
    cc_db_close(&db);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int load_product_id(
    struct mg_connection *conn,
    cc_db *db,
    const char *slug,
    char *out_id,
    size_t out_size
)
{
    const char *params[1] = { slug };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text FROM products WHERE slug = $1 AND status = 'active' "
        "AND deleted_at IS NULL",
        1,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "review product", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    if (cc_strlcpy(out_id, PQgetvalue(result, 0, 0), out_size) >= out_size) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the product.");
    }

    PQclear(result);
    return 0;
}

static int handle_reviews_list(
    struct mg_connection *conn,
    const cc_config *config,
    const char *slug
)
{
    if (!cc_validate_slug(slug)) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    int page = 1;
    int limit = 10;

    if (cc_api_pagination(conn, 10, 100, &page, &limit) != 0) {
        return send_validation_error(conn, "page and limit must be positive integers.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    char product_id[40];
    const int product_status = load_product_id(conn, &db, slug, product_id, sizeof product_id);

    if (product_status != 0) {
        cc_db_close(&db);
        return product_status;
    }

    const char *product_params[1] = { product_id };
    PGresult *summary_result = cc_db_exec(
        &db,
        "SELECT count(*)::bigint, COALESCE(AVG(rating), 0)::text "
        "FROM reviews WHERE product_id = $1::uuid AND status = 'approved'",
        1,
        product_params
    );

    if (summary_result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(summary_result) || PQntuples(summary_result) != 1) {
        if (summary_result != NULL) {
            PQclear(summary_result);
        }
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const long long review_count = PQgetisnull(summary_result, 0, 0)
        ? 0
        : strtoll(PQgetvalue(summary_result, 0, 0), NULL, 10);
    const double average = PQgetisnull(summary_result, 0, 1)
        ? 0.0
        : strtod(PQgetvalue(summary_result, 0, 1), NULL);
    PQclear(summary_result);

    char limit_text[16];
    char offset_text[32];
    (void)snprintf(limit_text, sizeof limit_text, "%d", limit);
    (void)snprintf(
        offset_text,
        sizeof offset_text,
        "%lld",
        (long long)(page - 1) * (long long)limit
    );

    const char *params[3] = { product_id, limit_text, offset_text };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT r.id::text, r.rating, r.title, r.body, r.admin_reply, "
        "COALESCE(NULLIF(split_part(u.full_name, ' ', 1), ''), 'Customer'), "
        "to_char(r.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM reviews r LEFT JOIN users u ON u.id = r.user_id "
        "WHERE r.product_id = $1::uuid AND r.status = 'approved' "
        "ORDER BY r.created_at DESC, r.id LIMIT $2::int OFFSET $3::int",
        3,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "review list", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    json_object *reviews = json_object_new_array();

    if (reviews == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list reviews.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *review = json_object_new_object();

        if (review == NULL) {
            continue;
        }

        cc_api_add_pg_string(review, "id", result, row, 0);
        cc_api_add_pg_int64(review, "rating", result, row, 1);
        cc_api_add_pg_string(review, "title", result, row, 2);
        cc_api_add_pg_string(review, "body", result, row, 3);
        cc_api_add_pg_string(review, "admin_reply", result, row, 4);
        cc_api_add_pg_string(review, "author_name", result, row, 5);
        cc_api_add_pg_string(review, "created_at", result, row, 6);
        json_object_array_add(reviews, review);
    }

    PQclear(result);
    cc_db_close(&db);

    json_object *root = json_object_new_object();
    json_object *summary = json_object_new_object();

    if (root == NULL || summary == NULL) {
        json_object_put(root);
        json_object_put(summary);
        json_object_put(reviews);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list reviews.");
    }

    json_object_object_add(summary, "average", json_object_new_double(average));
    json_object_object_add(summary, "count", json_object_new_int64(review_count));
    json_object_object_add(root, "reviews", reviews);
    json_object_object_add(root, "page", json_object_new_int(page));
    json_object_object_add(root, "limit", json_object_new_int(limit));
    json_object_object_add(root, "total", json_object_new_int64(review_count));
    json_object_object_add(root, "rating_summary", summary);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_review_create(
    struct mg_connection *conn,
    const cc_config *config,
    const char *slug
)
{
    if (!cc_validate_slug(slug)) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    cc_auth_context context;
    const int auth_status = cc_auth_authenticate(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    long long rating = 0;
    const int rating_kind = cc_api_json_field_int64(body, "rating", 1, 5, &rating);
    const char *title_value = NULL;
    const char *body_value = NULL;

    const int title_kind = cc_api_json_field_string(body, "title", &title_value);
    const int text_kind = cc_api_json_field_string(body, "body", &body_value);

    if (rating_kind != 1 || text_kind != 1 || body_value == NULL || title_kind < 0) {
        json_object_put(body);
        return send_validation_error(conn, "rating (1..5) and body are required.");
    }

    char title[401];
    char text[8001];
    title[0] = '\0';

    if (title_kind == 1 && title_value != NULL && !cc_text_is_blank(title_value)) {
        if (cc_strlcpy(title, title_value, sizeof title) >= sizeof title) {
            json_object_put(body);
            return send_validation_error(conn, "title must be at most 100 characters.");
        }
        cc_trim_whitespace(title);

        if (!cc_validate_text(title, 1, 100)) {
            json_object_put(body);
            return send_validation_error(conn, "title must be at most 100 characters.");
        }
    }

    if (cc_strlcpy(text, body_value, sizeof text) >= sizeof text) {
        json_object_put(body);
        return send_validation_error(conn, "body must be 10 to 2000 characters.");
    }

    cc_trim_whitespace(text);

    if (!cc_validate_text(text, 10, 2000)) {
        json_object_put(body);
        return send_validation_error(conn, "body must be 10 to 2000 characters.");
    }

    json_object_put(body);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    char product_id[40];
    const int product_status = load_product_id(conn, &db, slug, product_id, sizeof product_id);

    if (product_status != 0) {
        cc_db_close(&db);
        return product_status;
    }

    const char *eligible_params[2] = { context.user_id, product_id };
    PGresult *eligible_result = cc_db_exec(
        &db,
        "SELECT oi.id::text FROM order_items oi "
        "JOIN orders o ON o.id = oi.order_id "
        "JOIN product_variants v ON v.id = oi.variant_id "
        "LEFT JOIN reviews r ON r.order_item_id = oi.id "
        "WHERE o.user_id = $1::uuid AND o.status = 'delivered' "
        "AND v.product_id = $2::uuid AND r.id IS NULL "
        "ORDER BY o.delivered_at DESC NULLS LAST, o.created_at DESC "
        "LIMIT 1",
        2,
        eligible_params
    );

    if (eligible_result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(eligible_result)) {
        const int sent = cc_api_send_db_error(conn, "review eligibility", eligible_result, &db);
        PQclear(eligible_result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(eligible_result) != 1) {
        PQclear(eligible_result);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            403,
            "REVIEW_NOT_ELIGIBLE",
            "Reviews are available after a delivered order for this product."
        );
    }

    char order_item_id[40];
    (void)cc_strlcpy(order_item_id, PQgetvalue(eligible_result, 0, 0), sizeof order_item_id);
    PQclear(eligible_result);

    char rating_text[8];
    (void)snprintf(rating_text, sizeof rating_text, "%lld", rating);

    const char *params[6] = {
        product_id,
        context.user_id,
        order_item_id,
        rating_text,
        title[0] != '\0' ? title : NULL,
        text
    };

    PGresult *insert_result = cc_db_exec(
        &db,
        "INSERT INTO reviews "
        "(product_id, user_id, order_item_id, rating, title, body, status) "
        "VALUES ($1::uuid, $2::uuid, $3::uuid, $4::smallint, $5, $6, 'pending') "
        "RETURNING id::text, rating, title, body, status, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')",
        6,
        params
    );

    if (insert_result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(insert_result) || PQntuples(insert_result) != 1) {
        char sqlstate_copy[8];
        const char *sqlstate = insert_result != NULL ? cc_db_sqlstate(insert_result) : NULL;
        sqlstate_copy[0] = '\0';

        if (sqlstate != NULL) {
            (void)cc_strlcpy(sqlstate_copy, sqlstate, sizeof sqlstate_copy);
        }

        if (insert_result != NULL) {
            PQclear(insert_result);
        }
        cc_db_close(&db);

        if (sqlstate_copy[0] != '\0' && strcmp(sqlstate_copy, "23505") == 0) {
            return cc_http_send_error(
                conn,
                409,
                "REVIEW_EXISTS",
                "A review already exists for this order item."
            );
        }

        return send_db_unavailable(conn);
    }

    json_object *review = json_object_new_object();

    if (review == NULL) {
        PQclear(insert_result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the review.");
    }

    cc_api_add_pg_string(review, "id", insert_result, 0, 0);
    cc_api_add_pg_int64(review, "rating", insert_result, 0, 1);
    cc_api_add_pg_string(review, "title", insert_result, 0, 2);
    cc_api_add_pg_string(review, "body", insert_result, 0, 3);
    cc_api_add_pg_string(review, "status", insert_result, 0, 4);
    cc_api_add_pg_string(review, "created_at", insert_result, 0, 5);

    PQclear(insert_result);
    cc_db_close(&db);

    return send_json_with_key(conn, 201, "review", review);
}

int cc_engagement_product_suffix(
    struct mg_connection *conn,
    void *cbdata,
    const char *suffix
)
{
    const cc_app *app = cbdata;

    if (app == NULL || suffix == NULL) {
        return -1;
    }

    const size_t length = strlen(suffix);
    static const char reviews_suffix[] = "/reviews";
    const size_t reviews_length = sizeof reviews_suffix - 1;

    if (length <= reviews_length
        || strcmp(suffix + length - reviews_length, reviews_suffix) != 0) {
        return -1;
    }

    const size_t slug_length = length - reviews_length - 1;

    if (suffix[0] != '/' || slug_length == 0) {
        return -1;
    }

    for (size_t index = 1; index <= slug_length; ++index) {
        if (suffix[index] == '/') {
            return -1;
        }
    }

    char encoded[128];

    if (slug_length >= sizeof encoded) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    memcpy(encoded, suffix + 1, slug_length);
    encoded[slug_length] = '\0';

    char slug[128];

    if (cc_api_decode_path(encoded, slug, sizeof slug) != 0) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    if (cc_http_is_method(conn, "GET") || cc_http_is_method(conn, "HEAD")) {
        return handle_reviews_list(conn, &app->config, slug);
    }
    if (cc_http_is_method(conn, "POST")) {
        return handle_review_create(conn, &app->config, slug);
    }

    return cc_http_send_method_not_allowed(
        conn,
        "GET, HEAD, POST",
        "Use GET or POST for this endpoint."
    );
}

int cc_engagement_wishlist_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/wishlist", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (suffix[0] == '\0' || strcmp(suffix, "/") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        }
        return handle_wishlist_list(conn, &app->config);
    }

    if (strncmp(suffix, "/", 1) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    const char *raw_id = suffix + 1;

    if (raw_id[0] == '\0' || strchr(raw_id, '/') != NULL) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    char decoded[64];

    if (cc_api_decode_path(raw_id, decoded, sizeof decoded) != 0) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    if (cc_http_is_method(conn, "POST")) {
        return handle_wishlist_add(conn, &app->config, decoded);
    }
    if (cc_http_is_method(conn, "DELETE")) {
        return handle_wishlist_delete(conn, &app->config, decoded);
    }

    return cc_http_send_method_not_allowed(
        conn,
        "POST, DELETE",
        "Use POST or DELETE for this endpoint."
    );
}
