#include "catalog.h"

#include "api_util.h"
#include "app.h"
#include "db.h"
#include "engagement.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CC_CATALOG_DEFAULT_LIMIT 20
#define CC_CATALOG_MAX_LIMIT 50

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
        message != NULL ? message : "The request query is invalid."
    );
}

static json_object *localized_json(const char *bn, const char *en)
{
    json_object *localized = json_object_new_object();

    if (localized == NULL) {
        return NULL;
    }

    json_object_object_add(
        localized,
        "bn",
        json_object_new_string(bn != NULL ? bn : "")
    );
    json_object_object_add(
        localized,
        "en",
        json_object_new_string(en != NULL ? en : "")
    );

    return localized;
}

static json_object *category_json(const PGresult *result, int row)
{
    if (result == NULL || row < 0 || row >= PQntuples(result) || PQgetisnull(result, row, 0)) {
        return NULL;
    }

    json_object *category = json_object_new_object();

    if (category == NULL) {
        return NULL;
    }

    cc_api_add_pg_string(category, "id", result, row, 0);
    cc_api_add_pg_string(category, "slug", result, row, 1);

    const char *name_bn = PQgetvalue(result, row, 2);
    const char *name_en = PQgetvalue(result, row, 3);

    json_object *name = localized_json(name_bn, name_en);

    if (name != NULL) {
        json_object_object_add(category, "name", name);
    }

    const char *description_bn = PQgetvalue(result, row, 4);
    const char *description_en = PQgetvalue(result, row, 5);

    json_object *description = localized_json(description_bn, description_en);

    if (description != NULL) {
        json_object_object_add(category, "description", description);
    }

    cc_api_add_pg_string(category, "image_url", result, row, 6);
    cc_api_add_pg_int64(category, "sort_order", result, row, 7);
    cc_api_add_pg_int64(category, "product_count", result, row, 8);

    return category;
}

static json_object *product_summary_json(const PGresult *result, int row)
{
    if (result == NULL || row < 0 || row >= PQntuples(result) || PQgetisnull(result, row, 0)) {
        return NULL;
    }

    json_object *product = json_object_new_object();

    if (product == NULL) {
        return NULL;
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

    json_object *short_description = localized_json(
        PQgetvalue(result, row, 4),
        PQgetvalue(result, row, 5)
    );

    if (short_description != NULL) {
        json_object_object_add(product, "short_description", short_description);
    }

    json_object *category = json_object_new_object();

    if (category != NULL) {
        cc_api_add_pg_string(category, "id", result, row, 6);
        cc_api_add_pg_string(category, "slug", result, row, 7);

        json_object *category_name = localized_json(
            PQgetvalue(result, row, 8),
            PQgetvalue(result, row, 9)
        );

        if (category_name != NULL) {
            json_object_object_add(category, "name", category_name);
        }

        json_object_object_add(product, "category", category);
    }

    cc_api_add_pg_int64(product, "price", result, row, 10);
    cc_api_add_pg_int64(product, "compare_at_price", result, row, 11);
    json_object_object_add(product, "rating", cc_api_pg_double(result, row, 12));
    cc_api_add_pg_int64(product, "review_count", result, row, 13);
    cc_api_add_pg_bool(product, "is_featured", result, row, 14);
    cc_api_add_pg_string(product, "badge", result, row, 15);
    cc_api_add_pg_string(product, "tone", result, row, 16);
    cc_api_add_pg_string(product, "kind", result, row, 17);
    cc_api_add_pg_string(product, "pack_label", result, row, 18);

    const int64_t stock_available = PQgetisnull(result, row, 19)
        ? 0
        : strtoll(PQgetvalue(result, row, 19), NULL, 10);

    json_object_object_add(
        product,
        "stock_available",
        json_object_new_int64(stock_available)
    );
    json_object_object_add(
        product,
        "in_stock",
        json_object_new_boolean(stock_available > 0)
    );
    cc_api_add_pg_string(product, "image_url", result, row, 20);
    json_object_object_add(product, "currency", json_object_new_string("INR"));

    return product;
}

static int query_product_list(
    struct mg_connection *conn,
    cc_db *db,
    const char *q,
    const char *category_slug,
    int featured,
    int limit,
    long long offset,
    json_object **out_products,
    long long *out_total
)
{
    *out_products = NULL;
    *out_total = 0;

    char pattern[256];

    if (q != NULL && q[0] != '\0') {
        const int written = snprintf(pattern, sizeof pattern, "%%%s%%", q);

        if (written < 0 || (size_t)written >= sizeof pattern) {
            return send_validation_error(conn, "q is too long.");
        }
    } else {
        pattern[0] = '\0';
    }

    const char *featured_text = featured < 0 ? NULL : (featured ? "true" : "false");
    const char *filter_params[3] = {
        pattern[0] != '\0' ? pattern : NULL,
        category_slug,
        featured_text
    };

    PGresult *count_result = cc_db_exec(
        db,
        "SELECT count(*)::bigint FROM products p "
        "JOIN categories c ON c.id = p.category_id "
        "WHERE p.status = 'active' AND p.deleted_at IS NULL AND c.is_active "
        "AND ($1::text IS NULL OR p.name ILIKE $1 "
        "OR COALESCE(p.name_bn, '') ILIKE $1 "
        "OR COALESCE(p.name_en, '') ILIKE $1 "
        "OR COALESCE(p.short_description, '') ILIKE $1) "
        "AND ($2::text IS NULL OR c.slug = $2) "
        "AND ($3::boolean IS NULL OR p.is_featured = $3::boolean)",
        3,
        filter_params
    );

    if (count_result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(count_result)) {
        const int sent = cc_api_send_db_error(conn, "product count", count_result, db);
        PQclear(count_result);
        return sent;
    }

    long long total = 0;

    if (PQntuples(count_result) == 1 && !PQgetisnull(count_result, 0, 0)) {
        total = strtoll(PQgetvalue(count_result, 0, 0), NULL, 10);
    }

    PQclear(count_result);

    char limit_text[32];
    char offset_text[32];
    (void)snprintf(limit_text, sizeof limit_text, "%d", limit);
    (void)snprintf(offset_text, sizeof offset_text, "%lld", offset);

    const char *list_params[5] = {
        pattern[0] != '\0' ? pattern : NULL,
        category_slug,
        featured_text,
        limit_text,
        offset_text
    };

    PGresult *list_result = cc_db_exec(
        db,
        "SELECT p.id::text, p.slug, "
        "COALESCE(NULLIF(p.name_bn, ''), p.name), "
        "COALESCE(NULLIF(p.name_en, ''), p.name), "
        "COALESCE(NULLIF(p.short_description_bn, ''), p.short_description, ''), "
        "COALESCE(NULLIF(p.short_description_en, ''), p.short_description, ''), "
        "c.id::text, c.slug, "
        "COALESCE(NULLIF(c.name_bn, ''), c.name), "
        "COALESCE(NULLIF(c.name_en, ''), c.name), "
        "p.price, p.compare_at_price, p.avg_rating::text, p.review_count, "
        "p.is_featured, p.badge, p.tone, p.kind, p.pack_label, "
        "COALESCE(("
        "SELECT SUM(b.qty_remaining) FROM product_variants v "
        "JOIN inventory_batches b ON b.variant_id = v.id "
        "WHERE v.product_id = p.id AND v.is_active "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint AS stock_available, "
        "(SELECT pi.url FROM product_images pi WHERE pi.product_id = p.id "
        "ORDER BY pi.is_primary DESC, pi.sort_order, pi.id LIMIT 1) "
        "FROM products p JOIN categories c ON c.id = p.category_id "
        "WHERE p.status = 'active' AND p.deleted_at IS NULL AND c.is_active "
        "AND ($1::text IS NULL OR p.name ILIKE $1 "
        "OR COALESCE(p.name_bn, '') ILIKE $1 "
        "OR COALESCE(p.name_en, '') ILIKE $1 "
        "OR COALESCE(p.short_description, '') ILIKE $1) "
        "AND ($2::text IS NULL OR c.slug = $2) "
        "AND ($3::boolean IS NULL OR p.is_featured = $3::boolean) "
        "ORDER BY p.is_featured DESC, p.name, p.id "
        "LIMIT $4::int OFFSET $5::int",
        5,
        list_params
    );

    if (list_result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(list_result)) {
        const int sent = cc_api_send_db_error(conn, "product list", list_result, db);
        PQclear(list_result);
        return sent;
    }

    json_object *products = json_object_new_array();

    if (products == NULL) {
        PQclear(list_result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list products.");
    }

    for (int row = 0; row < PQntuples(list_result); ++row) {
        json_object *product = product_summary_json(list_result, row);

        if (product != NULL) {
            json_object_array_add(products, product);
        }
    }

    PQclear(list_result);

    *out_products = products;
    *out_total = total;
    return 0;
}

static int handle_categories(struct mg_connection *conn, const cc_config *config)
{
    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    PGresult *result = cc_db_exec(
        &db,
        "SELECT c.id::text, c.slug, "
        "COALESCE(NULLIF(c.name_bn, ''), c.name), "
        "COALESCE(NULLIF(c.name_en, ''), c.name), "
        "COALESCE(NULLIF(c.description_bn, ''), c.description, ''), "
        "COALESCE(NULLIF(c.description_en, ''), c.description, ''), "
        "c.image_url, c.sort_order, "
        "(SELECT count(*) FROM products p WHERE p.category_id = c.id "
        "AND p.status = 'active' AND p.deleted_at IS NULL)::bigint "
        "FROM categories c WHERE c.is_active "
        "ORDER BY c.sort_order, c.name, c.id",
        0,
        NULL
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "category list", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    json_object *categories = json_object_new_array();

    if (categories == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list categories.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *category = category_json(result, row);

        if (category != NULL) {
            json_object_array_add(categories, category);
        }
    }

    PQclear(result);
    cc_db_close(&db);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(categories);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list categories.");
    }

    json_object_object_add(root, "categories", categories);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_category_detail(
    struct mg_connection *conn,
    const cc_config *config,
    const char *slug
)
{
    if (!cc_validate_slug(slug)) {
        return cc_http_send_error(
            conn,
            404,
            "CATEGORY_NOT_FOUND",
            "The category was not found."
        );
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { slug };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT c.id::text, c.slug, "
        "COALESCE(NULLIF(c.name_bn, ''), c.name), "
        "COALESCE(NULLIF(c.name_en, ''), c.name), "
        "COALESCE(NULLIF(c.description_bn, ''), c.description, ''), "
        "COALESCE(NULLIF(c.description_en, ''), c.description, ''), "
        "c.image_url, c.sort_order, "
        "(SELECT count(*) FROM products p WHERE p.category_id = c.id "
        "AND p.status = 'active' AND p.deleted_at IS NULL)::bigint "
        "FROM categories c WHERE c.slug = $1 AND c.is_active",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "category detail", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            404,
            "CATEGORY_NOT_FOUND",
            "The category was not found."
        );
    }

    json_object *category = category_json(result, 0);

    if (category == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the category.");
    }

    PQclear(result);

    json_object *products = NULL;
    long long total = 0;
    const int list_status = query_product_list(
        conn,
        &db,
        NULL,
        slug,
        -1,
        CC_CATALOG_MAX_LIMIT,
        0,
        &products,
        &total
    );

    cc_db_close(&db);

    if (list_status != 0) {
        json_object_put(category);
        return list_status;
    }

    (void)total;

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(category);
        json_object_put(products);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the category.");
    }

    json_object_object_add(root, "category", category);
    json_object_object_add(root, "products", products);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_products(struct mg_connection *conn, const cc_config *config)
{
    char q[201];
    q[0] = '\0';

    const int q_status = cc_api_query_param(conn, "q", q, sizeof q);

    if (q_status < 0) {
        return send_validation_error(conn, "q is too long.");
    }

    char category_slug[121];
    category_slug[0] = '\0';

    const int category_status = cc_api_query_param(
        conn,
        "category",
        category_slug,
        sizeof category_slug
    );

    if (category_status < 0) {
        return send_validation_error(conn, "category is too long.");
    }

    if (category_status == 1 && category_slug[0] != '\0' && !cc_validate_slug(category_slug)) {
        return send_validation_error(conn, "category must be a valid category slug.");
    }

    int featured = -1;
    char featured_value[32];
    const int featured_status = cc_api_query_param(
        conn,
        "featured",
        featured_value,
        sizeof featured_value
    );

    if (featured_status < 0) {
        return send_validation_error(conn, "featured has an invalid value.");
    }

    if (featured_status == 1) {
        if (cc_api_parse_bool(featured_value, &featured) != 0) {
            return send_validation_error(conn, "featured must be true or false.");
        }
    }

    int page = 1;
    int limit = CC_CATALOG_DEFAULT_LIMIT;

    char numeric_value[32];
    const int page_status = cc_api_query_param(conn, "page", numeric_value, sizeof numeric_value);

    if (page_status < 0) {
        return send_validation_error(conn, "page must be a positive integer.");
    }

    if (page_status == 1) {
        long parsed = 0;

        if (cc_api_parse_long(numeric_value, 1, 1000000, &parsed) != 0) {
            return send_validation_error(conn, "page must be a positive integer.");
        }
        page = (int)parsed;
    }

    const int limit_status = cc_api_query_param(conn, "limit", numeric_value, sizeof numeric_value);

    if (limit_status < 0) {
        return send_validation_error(conn, "limit must be a number.");
    }

    if (limit_status == 1) {
        long parsed = 0;

        if (cc_api_parse_long(numeric_value, -1000000, 1000000, &parsed) != 0) {
            return send_validation_error(conn, "limit must be a number.");
        }

        if (parsed < 1) {
            limit = 1;
        } else if (parsed > CC_CATALOG_MAX_LIMIT) {
            limit = CC_CATALOG_MAX_LIMIT;
        } else {
            limit = (int)parsed;
        }
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    json_object *products = NULL;
    long long total = 0;
    const int list_status = query_product_list(
        conn,
        &db,
        q[0] != '\0' ? q : NULL,
        category_status == 1 && category_slug[0] != '\0' ? category_slug : NULL,
        featured,
        limit,
        (long long)(page - 1) * (long long)limit,
        &products,
        &total
    );

    cc_db_close(&db);

    if (list_status != 0) {
        return list_status;
    }

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(products);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list products.");
    }

    json_object_object_add(root, "products", products);
    json_object_object_add(root, "page", json_object_new_int(page));
    json_object_object_add(root, "limit", json_object_new_int(limit));
    json_object_object_add(root, "total", json_object_new_int64(total));

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_product_detail(
    struct mg_connection *conn,
    const cc_config *config,
    const char *slug
)
{
    if (!cc_validate_slug(slug)) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { slug };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT p.id::text, p.slug, "
        "COALESCE(NULLIF(p.name_bn, ''), p.name), "
        "COALESCE(NULLIF(p.name_en, ''), p.name), "
        "COALESCE(NULLIF(p.short_description_bn, ''), p.short_description, ''), "
        "COALESCE(NULLIF(p.short_description_en, ''), p.short_description, ''), "
        "COALESCE(NULLIF(p.description_bn, ''), p.description_md, ''), "
        "COALESCE(NULLIF(p.description_en, ''), p.description_md, ''), "
        "COALESCE(NULLIF(p.size_bn, ''), ''), "
        "COALESCE(NULLIF(p.size_en, ''), ''), "
        "p.pack_label, p.price, p.compare_at_price, p.avg_rating::text, p.review_count, "
        "p.is_featured, p.badge, p.tone, p.kind, p.highlights::text, "
        "COALESCE(("
        "SELECT SUM(b.qty_remaining) FROM product_variants v "
        "JOIN inventory_batches b ON b.variant_id = v.id "
        "WHERE v.product_id = p.id AND v.is_active "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint AS stock_available, "
        "c.id::text, c.slug, "
        "COALESCE(NULLIF(c.name_bn, ''), c.name), "
        "COALESCE(NULLIF(c.name_en, ''), c.name), "
        "COALESCE(("
        "SELECT pi.url FROM product_images pi WHERE pi.product_id = p.id "
        "ORDER BY pi.is_primary DESC, pi.sort_order, pi.id LIMIT 1"
        "), '') "
        "FROM products p JOIN categories c ON c.id = p.category_id "
        "WHERE p.slug = $1 AND p.status = 'active' AND p.deleted_at IS NULL "
        "AND c.is_active",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "product detail", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    char product_id[40];
    (void)cc_strlcpy(product_id, PQgetvalue(result, 0, 0), sizeof product_id);

    json_object *product = json_object_new_object();

    if (product == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the product.");
    }

    cc_api_add_pg_string(product, "id", result, 0, 0);
    cc_api_add_pg_string(product, "slug", result, 0, 1);

    json_object *name = localized_json(
        PQgetvalue(result, 0, 2),
        PQgetvalue(result, 0, 3)
    );

    if (name != NULL) {
        json_object_object_add(product, "name", name);
    }

    json_object *short_description = localized_json(
        PQgetvalue(result, 0, 4),
        PQgetvalue(result, 0, 5)
    );

    if (short_description != NULL) {
        json_object_object_add(product, "short_description", short_description);
    }

    json_object *description = localized_json(
        PQgetvalue(result, 0, 6),
        PQgetvalue(result, 0, 7)
    );

    if (description != NULL) {
        json_object_object_add(product, "description", description);
    }

    json_object *size = localized_json(
        PQgetvalue(result, 0, 8),
        PQgetvalue(result, 0, 9)
    );

    if (size != NULL) {
        json_object_object_add(product, "size", size);
    }

    cc_api_add_pg_string(product, "pack_label", result, 0, 10);
    cc_api_add_pg_int64(product, "price", result, 0, 11);
    cc_api_add_pg_int64(product, "compare_at_price", result, 0, 12);
    json_object_object_add(product, "rating", cc_api_pg_double(result, 0, 13));
    cc_api_add_pg_int64(product, "review_count", result, 0, 14);
    cc_api_add_pg_bool(product, "is_featured", result, 0, 15);
    cc_api_add_pg_string(product, "badge", result, 0, 16);
    cc_api_add_pg_string(product, "tone", result, 0, 17);
    cc_api_add_pg_string(product, "kind", result, 0, 18);
    json_object_object_add(product, "highlights", cc_api_parse_jsonb(result, 0, 19));

    const int64_t stock_available = PQgetisnull(result, 0, 20)
        ? 0
        : strtoll(PQgetvalue(result, 0, 20), NULL, 10);

    json_object_object_add(
        product,
        "stock_available",
        json_object_new_int64(stock_available)
    );
    json_object_object_add(
        product,
        "in_stock",
        json_object_new_boolean(stock_available > 0)
    );

    json_object *category = json_object_new_object();

    if (category != NULL) {
        cc_api_add_pg_string(category, "id", result, 0, 21);
        cc_api_add_pg_string(category, "slug", result, 0, 22);

        json_object *category_name = localized_json(
            PQgetvalue(result, 0, 23),
            PQgetvalue(result, 0, 24)
        );

        if (category_name != NULL) {
            json_object_object_add(category, "name", category_name);
        }

        json_object_object_add(product, "category", category);
    }

    json_object_object_add(product, "currency", json_object_new_string("INR"));
    cc_api_add_pg_string(product, "image_url", result, 0, 25);

    PQclear(result);

    const char *variant_params[1] = { product_id };
    PGresult *variant_result = cc_db_exec(
        &db,
        "SELECT v.id::text, v.name, v.sku, v.price, v.compare_at_price, v.weight_g, "
        "v.attributes::text, v.is_active, "
        "COALESCE(("
        "SELECT SUM(b.qty_remaining) FROM inventory_batches b "
        "WHERE b.variant_id = v.id "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint AS stock_available "
        "FROM product_variants v WHERE v.product_id = $1::uuid AND v.is_active "
        "ORDER BY v.price, v.id",
        1,
        variant_params
    );

    if (variant_result == NULL) {
        json_object_put(product);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(variant_result)) {
        const int sent = cc_api_send_db_error(conn, "product variants", variant_result, &db);
        PQclear(variant_result);
        json_object_put(product);
        cc_db_close(&db);
        return sent;
    }

    json_object *variants = json_object_new_array();

    if (variants == NULL) {
        PQclear(variant_result);
        json_object_put(product);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the product.");
    }

    for (int row = 0; row < PQntuples(variant_result); ++row) {
        json_object *variant = json_object_new_object();

        if (variant == NULL) {
            continue;
        }

        cc_api_add_pg_string(variant, "id", variant_result, row, 0);
        cc_api_add_pg_string(variant, "name", variant_result, row, 1);
        cc_api_add_pg_string(variant, "sku", variant_result, row, 2);
        cc_api_add_pg_int64(variant, "price", variant_result, row, 3);
        cc_api_add_pg_int64(variant, "compare_at_price", variant_result, row, 4);
        cc_api_add_pg_int64(variant, "weight_g", variant_result, row, 5);
        json_object_object_add(variant, "attributes", cc_api_parse_jsonb(variant_result, row, 6));
        cc_api_add_pg_bool(variant, "is_active", variant_result, row, 7);

        const int64_t variant_stock = PQgetisnull(variant_result, row, 8)
            ? 0
            : strtoll(PQgetvalue(variant_result, row, 8), NULL, 10);

        json_object_object_add(
            variant,
            "stock_available",
            json_object_new_int64(variant_stock)
        );
        json_object_object_add(
            variant,
            "in_stock",
            json_object_new_boolean(variant_stock > 0)
        );

        json_object_array_add(variants, variant);
    }

    PQclear(variant_result);

    const char *image_params[1] = { product_id };
    PGresult *image_result = cc_db_exec(
        &db,
        "SELECT id::text, url, alt_text, sort_order, is_primary "
        "FROM product_images WHERE product_id = $1::uuid "
        "ORDER BY is_primary DESC, sort_order, id",
        1,
        image_params
    );

    if (image_result == NULL) {
        json_object_put(variants);
        json_object_put(product);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(image_result)) {
        const int sent = cc_api_send_db_error(conn, "product images", image_result, &db);
        PQclear(image_result);
        json_object_put(variants);
        json_object_put(product);
        cc_db_close(&db);
        return sent;
    }

    json_object *images = json_object_new_array();

    if (images == NULL) {
        PQclear(image_result);
        json_object_put(variants);
        json_object_put(product);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the product.");
    }

    for (int row = 0; row < PQntuples(image_result); ++row) {
        json_object *image = json_object_new_object();

        if (image == NULL) {
            continue;
        }

        cc_api_add_pg_string(image, "id", image_result, row, 0);
        cc_api_add_pg_string(image, "url", image_result, row, 1);
        cc_api_add_pg_string(image, "alt_text", image_result, row, 2);
        cc_api_add_pg_int64(image, "sort_order", image_result, row, 3);
        cc_api_add_pg_bool(image, "is_primary", image_result, row, 4);

        json_object_array_add(images, image);
    }

    PQclear(image_result);
    cc_db_close(&db);

    json_object_object_add(product, "variants", variants);
    json_object_object_add(product, "images", images);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(product);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the product.");
    }

    json_object_object_add(root, "product", product);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_category_path(
    struct mg_connection *conn,
    const cc_config *config,
    const char *suffix
)
{
    if (suffix[0] == '\0' || strcmp(suffix, "/") == 0) {
        return handle_categories(conn, config);
    }

    if (suffix[0] != '/') {
        return cc_http_send_error(
            conn,
            404,
            "CATEGORY_NOT_FOUND",
            "The category was not found."
        );
    }

    const char *raw_slug = suffix + 1;

    if (raw_slug[0] == '\0' || strchr(raw_slug, '/') != NULL) {
        return cc_http_send_error(
            conn,
            404,
            "CATEGORY_NOT_FOUND",
            "The category was not found."
        );
    }

    char slug[128];

    if (cc_api_decode_path(raw_slug, slug, sizeof slug) != 0) {
        return cc_http_send_error(
            conn,
            404,
            "CATEGORY_NOT_FOUND",
            "The category was not found."
        );
    }

    return handle_category_detail(conn, config, slug);
}

static int handle_product_path(
    struct mg_connection *conn,
    const cc_config *config,
    const char *suffix
)
{
    if (suffix[0] == '\0' || strcmp(suffix, "/") == 0) {
        return handle_products(conn, config);
    }

    if (suffix[0] != '/') {
        return cc_http_send_error(
            conn,
            404,
            "PRODUCT_NOT_FOUND",
            "The product was not found."
        );
    }

    const char *raw_slug = suffix + 1;

    if (raw_slug[0] == '\0' || strchr(raw_slug, '/') != NULL) {
        return cc_http_send_error(
            conn,
            404,
            "PRODUCT_NOT_FOUND",
            "The product was not found."
        );
    }

    char slug[128];

    if (cc_api_decode_path(raw_slug, slug, sizeof slug) != 0) {
        return cc_http_send_error(
            conn,
            404,
            "PRODUCT_NOT_FOUND",
            "The product was not found."
        );
    }

    return handle_product_detail(conn, config, slug);
}

int cc_catalog_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[160];

    /*
     * /products/{slug}/reviews is owned by the engagement module. Delegate it
     * before the catalog's GET-only method check so review POSTs are accepted.
     */
    if (cc_api_path_suffix(conn, "/api/v1/products", suffix, sizeof suffix) == 0) {
        const int review_status = cc_engagement_product_suffix(conn, cbdata, suffix);

        if (review_status != -1) {
            return review_status;
        }
    }

    if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
        return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
    }

    if (cc_api_path_suffix(conn, "/api/v1/categories", suffix, sizeof suffix) == 0) {
        return handle_category_path(conn, &app->config, suffix);
    }

    if (cc_api_path_suffix(conn, "/api/v1/products", suffix, sizeof suffix) == 0) {
        return handle_product_path(conn, &app->config, suffix);
    }

    return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
}
