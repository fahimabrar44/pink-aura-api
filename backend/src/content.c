#include "content.h"

#include "api_util.h"
#include "app.h"
#include "db.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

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
        message != NULL ? message : "The request query is invalid."
    );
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

static int handle_page(
    struct mg_connection *conn,
    const cc_config *config,
    const char *slug
)
{
    if (!cc_validate_slug(slug)) {
        return cc_http_send_error(conn, 404, "PAGE_NOT_FOUND", "The page was not found.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { slug };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT id::text, slug, title, body_md, seo_title, seo_description, "
        "to_char(published_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM pages WHERE slug = $1 AND is_published "
        "AND (published_at IS NULL OR published_at <= now())",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "content page", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "PAGE_NOT_FOUND", "The page was not found.");
    }

    json_object *page = json_object_new_object();

    if (page == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the page.");
    }

    cc_api_add_pg_string(page, "id", result, 0, 0);
    cc_api_add_pg_string(page, "slug", result, 0, 1);
    cc_api_add_pg_string(page, "title", result, 0, 2);
    cc_api_add_pg_string(page, "body_md", result, 0, 3);
    cc_api_add_pg_string(page, "seo_title", result, 0, 4);
    cc_api_add_pg_string(page, "seo_description", result, 0, 5);
    cc_api_add_pg_string(page, "published_at", result, 0, 6);
    cc_api_add_pg_string(page, "updated_at", result, 0, 7);

    PQclear(result);
    cc_db_close(&db);

    return send_json_with_key(conn, 200, "page", page);
}

static int handle_faqs(struct mg_connection *conn, const cc_config *config)
{
    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    PGresult *result = cc_db_exec(
        &db,
        "SELECT id::text, category, question, answer_md, sort_order "
        "FROM faqs WHERE is_active ORDER BY category, sort_order, id",
        0,
        NULL
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "faq list", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    json_object *faqs = json_object_new_array();

    if (faqs == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list FAQs.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *faq = json_object_new_object();

        if (faq == NULL) {
            continue;
        }

        cc_api_add_pg_string(faq, "id", result, row, 0);
        cc_api_add_pg_string(faq, "category", result, row, 1);
        cc_api_add_pg_string(faq, "question", result, row, 2);
        cc_api_add_pg_string(faq, "answer_md", result, row, 3);
        cc_api_add_pg_int64(faq, "sort_order", result, row, 4);
        json_object_array_add(faqs, faq);
    }

    PQclear(result);
    cc_db_close(&db);

    return send_json_with_key(conn, 200, "faqs", faqs);
}

static int handle_banners(struct mg_connection *conn, const cc_config *config)
{
    char placement[65];
    placement[0] = '\0';

    const int placement_status = cc_api_query_param(
        conn,
        "placement",
        placement,
        sizeof placement
    );

    if (placement_status < 0) {
        return send_validation_error(conn, "placement is too long.");
    }

    if (placement_status == 0 || placement[0] == '\0') {
        (void)cc_strlcpy(placement, "home", sizeof placement);
    }

    if (!cc_validate_text(placement, 1, 64)) {
        return send_validation_error(conn, "placement must be 1 to 64 characters.");
    }

    const int all_placements = strcmp(placement, "all") == 0;
    const char *placement_param = all_placements ? NULL : placement;

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { placement_param };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT id::text, placement, title, subtitle, image_url, link_url, cta_label, "
        "theme, body, sort_order, "
        "to_char(starts_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(ends_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM banners WHERE ($1::text IS NULL OR placement = $1) AND is_active "
        "AND (starts_at IS NULL OR starts_at <= now()) "
        "AND (ends_at IS NULL OR ends_at > now()) "
        "ORDER BY placement, sort_order, id",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "banner list", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    json_object *banners = json_object_new_array();

    if (banners == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list banners.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *banner = json_object_new_object();

        if (banner == NULL) {
            continue;
        }

        cc_api_add_pg_string(banner, "id", result, row, 0);
        cc_api_add_pg_string(banner, "placement", result, row, 1);
        cc_api_add_pg_string(banner, "title", result, row, 2);
        cc_api_add_pg_string(banner, "subtitle", result, row, 3);
        cc_api_add_pg_string(banner, "image_url", result, row, 4);
        cc_api_add_pg_string(banner, "link_url", result, row, 5);
        cc_api_add_pg_string(banner, "cta_label", result, row, 6);
        cc_api_add_pg_string(banner, "theme", result, row, 7);
        cc_api_add_pg_string(banner, "body", result, row, 8);
        cc_api_add_pg_int64(banner, "sort_order", result, row, 9);
        cc_api_add_pg_string(banner, "starts_at", result, row, 10);
        cc_api_add_pg_string(banner, "ends_at", result, row, 11);
        json_object_array_add(banners, banner);
    }

    PQclear(result);
    cc_db_close(&db);

    return send_json_with_key(conn, 200, "banners", banners);
}

static int handle_site(struct mg_connection *conn, const cc_config *config)
{
    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    json_object *root = json_object_new_object();
    json_object *home = NULL;

    if (root == NULL) {
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load site content.");
    }

    PGresult *setting = cc_db_exec(
        &db,
        "SELECT value::text FROM settings WHERE key = 'storefront.home'",
        0,
        NULL
    );

    if (setting != NULL && cc_db_result_ok(setting) && PQntuples(setting) == 1
        && !PQgetisnull(setting, 0, 0)) {
        home = json_tokener_parse(PQgetvalue(setting, 0, 0));
    }

    if (setting != NULL) {
        PQclear(setting);
    }

    if (home == NULL || !json_object_is_type(home, json_type_object)) {
        if (home != NULL) {
            json_object_put(home);
        }
        home = json_object_new_object();
    }

    if (home == NULL) {
        json_object_put(root);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load site content.");
    }

    json_object_object_add(root, "home", home);

    PGresult *banner_result = cc_db_exec(
        &db,
        "SELECT id::text, placement, title, subtitle, image_url, link_url, cta_label, "
        "theme, body, sort_order, "
        "to_char(starts_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(ends_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM banners WHERE is_active "
        "AND (starts_at IS NULL OR starts_at <= now()) "
        "AND (ends_at IS NULL OR ends_at > now()) "
        "ORDER BY placement, sort_order, id",
        0,
        NULL
    );

    json_object *banners = json_object_new_array();

    if (banner_result != NULL && cc_db_result_ok(banner_result) && banners != NULL) {
        for (int row = 0; row < PQntuples(banner_result); ++row) {
            json_object *banner = json_object_new_object();

            if (banner == NULL) {
                continue;
            }

            cc_api_add_pg_string(banner, "id", banner_result, row, 0);
            cc_api_add_pg_string(banner, "placement", banner_result, row, 1);
            cc_api_add_pg_string(banner, "title", banner_result, row, 2);
            cc_api_add_pg_string(banner, "subtitle", banner_result, row, 3);
            cc_api_add_pg_string(banner, "image_url", banner_result, row, 4);
            cc_api_add_pg_string(banner, "link_url", banner_result, row, 5);
            cc_api_add_pg_string(banner, "cta_label", banner_result, row, 6);
            cc_api_add_pg_string(banner, "theme", banner_result, row, 7);
            cc_api_add_pg_string(banner, "body", banner_result, row, 8);
            cc_api_add_pg_int64(banner, "sort_order", banner_result, row, 9);
            cc_api_add_pg_string(banner, "starts_at", banner_result, row, 10);
            cc_api_add_pg_string(banner, "ends_at", banner_result, row, 11);
            json_object_object_add(banner, "is_active", json_object_new_boolean(1));
            json_object_array_add(banners, banner);
        }
    }

    if (banner_result != NULL) {
        PQclear(banner_result);
    }

    if (banners == NULL) {
        json_object_put(root);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load offers.");
    }

    json_object_object_add(root, "banners", banners);
    cc_db_close(&db);

    const char *rendered = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, rendered);
    json_object_put(root);
    return sent;
}

int cc_content_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
        return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/content", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (strcmp(suffix, "/faqs") == 0) {
        return handle_faqs(conn, &app->config);
    }

    if (strcmp(suffix, "/site") == 0) {
        return handle_site(conn, &app->config);
    }

    if (strcmp(suffix, "/banners") == 0) {
        return handle_banners(conn, &app->config);
    }

    if (strncmp(suffix, "/pages/", 7) == 0) {
        const char *raw_slug = suffix + 7;

        if (raw_slug[0] == '\0' || strchr(raw_slug, '/') != NULL) {
            return cc_http_send_error(conn, 404, "PAGE_NOT_FOUND", "The page was not found.");
        }

        char slug[128];

        if (cc_api_decode_path(raw_slug, slug, sizeof slug) != 0) {
            return cc_http_send_error(conn, 404, "PAGE_NOT_FOUND", "The page was not found.");
        }

        return handle_page(conn, &app->config, slug);
    }

    return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
}
