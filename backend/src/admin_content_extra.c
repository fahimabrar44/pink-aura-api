#include "admin_content_extra.h"

#include "admin_util.h"
#include "api_util.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct cc_admin_banner_input {
    char placement[65];
    char title[201];
    char subtitle[301];
    char image_url[501];
    char link_url[501];
    char cta_label[101];
    char theme[16];
    char body[2001];
    char starts_at[41];
    char ends_at[41];
    long long sort_order;
    int is_active;
} cc_admin_banner_input;

typedef struct cc_admin_page_input {
    char slug[161];
    char title[201];
    char body_md[20001];
    char seo_title[201];
    char seo_description[501];
    int is_published;
} cc_admin_page_input;

typedef struct cc_admin_faq_input {
    char category[81];
    char question[301];
    char answer_md[8001];
    long long sort_order;
    int is_active;
} cc_admin_faq_input;

static int read_string(
    json_object *body,
    const char *key,
    char *out,
    size_t out_size,
    size_t minimum,
    size_t maximum,
    int *present
)
{
    char value[20001];
    int found = 0;

    if (cc_admin_json_string(body, key, value, sizeof value, &found) != 0) {
        return -1;
    }

    if (present != NULL) {
        *present = found;
    }

    if (!found) {
        return 0;
    }

    return cc_admin_copy_trimmed(value, out, out_size, minimum, maximum);
}

static int send_banner_not_found(struct mg_connection *conn)
{
    return cc_http_send_error(conn, 404, "BANNER_NOT_FOUND", "The offer was not found.");
}

static int send_page_not_found(struct mg_connection *conn)
{
    return cc_http_send_error(conn, 404, "PAGE_NOT_FOUND", "The page was not found.");
}

static int send_faq_not_found(struct mg_connection *conn)
{
    return cc_http_send_error(conn, 404, "FAQ_NOT_FOUND", "The FAQ was not found.");
}

static int content_db_error(
    struct mg_connection *conn,
    PGresult *result,
    cc_db *db,
    const char *operation
)
{
    const char *state = cc_db_sqlstate(result);

    if (state != NULL && (strcmp(state, "23505") == 0 || strcmp(state, "23514") == 0
                          || strcmp(state, "22007") == 0 || strcmp(state, "22008") == 0
                          || strcmp(state, "22P02") == 0)) {
        PQclear(result);
        return cc_admin_send_validation(conn, "The submitted values are invalid.");
    }

    const int sent = cc_api_send_db_error(conn, operation, result, db);
    PQclear(result);
    return sent;
}

static json_object *banner_json(const PGresult *result, int row)
{
    json_object *banner = json_object_new_object();

    if (banner == NULL) {
        return NULL;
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
    cc_api_add_pg_bool(banner, "is_active", result, row, 12);
    cc_api_add_pg_string(banner, "created_at", result, row, 13);
    cc_api_add_pg_string(banner, "updated_at", result, row, 14);

    return banner;
}

static json_object *page_json(const PGresult *result, int row)
{
    json_object *page = json_object_new_object();

    if (page == NULL) {
        return NULL;
    }

    cc_api_add_pg_string(page, "id", result, row, 0);
    cc_api_add_pg_string(page, "slug", result, row, 1);
    cc_api_add_pg_string(page, "title", result, row, 2);
    cc_api_add_pg_string(page, "body_md", result, row, 3);
    cc_api_add_pg_string(page, "seo_title", result, row, 4);
    cc_api_add_pg_string(page, "seo_description", result, row, 5);
    cc_api_add_pg_bool(page, "is_published", result, row, 6);
    cc_api_add_pg_string(page, "published_at", result, row, 7);
    cc_api_add_pg_string(page, "created_at", result, row, 8);
    cc_api_add_pg_string(page, "updated_at", result, row, 9);

    return page;
}

static json_object *faq_json(const PGresult *result, int row)
{
    json_object *faq = json_object_new_object();

    if (faq == NULL) {
        return NULL;
    }

    cc_api_add_pg_string(faq, "id", result, row, 0);
    cc_api_add_pg_string(faq, "category", result, row, 1);
    cc_api_add_pg_string(faq, "question", result, row, 2);
    cc_api_add_pg_string(faq, "answer_md", result, row, 3);
    cc_api_add_pg_int64(faq, "sort_order", result, row, 4);
    cc_api_add_pg_bool(faq, "is_active", result, row, 5);
    cc_api_add_pg_string(faq, "created_at", result, row, 6);
    cc_api_add_pg_string(faq, "updated_at", result, row, 7);

    return faq;
}

static void load_banner(
    const PGresult *result,
    int row,
    cc_admin_banner_input *input
)
{
    memset(input, 0, sizeof *input);
    (void)cc_strlcpy(input->theme, "forest", sizeof input->theme);
    input->is_active = 1;

    if (result == NULL || row < 0 || row >= PQntuples(result)) {
        return;
    }

    #define COPY_BANNER(column, field) \
        do { \
            if (!PQgetisnull(result, row, column)) { \
                (void)cc_strlcpy(input->field, PQgetvalue(result, row, column), sizeof input->field); \
            } \
        } while (0)

    COPY_BANNER(0, placement);
    COPY_BANNER(1, title);
    COPY_BANNER(2, subtitle);
    COPY_BANNER(3, image_url);
    COPY_BANNER(4, link_url);
    COPY_BANNER(5, cta_label);
    COPY_BANNER(6, theme);
    COPY_BANNER(7, body);
    COPY_BANNER(8, starts_at);
    COPY_BANNER(9, ends_at);
    #undef COPY_BANNER

    input->sort_order = PQgetisnull(result, row, 10)
        ? 0
        : strtoll(PQgetvalue(result, row, 10), NULL, 10);
    input->is_active = cc_api_pg_bool(result, row, 11);
}

static int banner_body(
    struct mg_connection *conn,
    json_object *body,
    cc_admin_banner_input *input,
    int creating
)
{
    int present = 0;

    if (read_string(body, "placement", input->placement, sizeof input->placement, 1, 64, &present) != 0) {
        return cc_admin_send_validation(conn, "placement must be 1 to 64 characters.");
    }
    if (read_string(body, "title", input->title, sizeof input->title, 1, 200, &present) != 0) {
        return cc_admin_send_validation(conn, "title must be 1 to 200 characters.");
    }
    if (read_string(body, "subtitle", input->subtitle, sizeof input->subtitle, 0, 300, &present) != 0) {
        return cc_admin_send_validation(conn, "subtitle is too long.");
    }
    if (read_string(body, "image_url", input->image_url, sizeof input->image_url, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "image_url is too long.");
    }
    if (read_string(body, "link_url", input->link_url, sizeof input->link_url, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "link_url is too long.");
    }
    if (read_string(body, "cta_label", input->cta_label, sizeof input->cta_label, 0, 100, &present) != 0) {
        return cc_admin_send_validation(conn, "cta_label is too long.");
    }
    if (read_string(body, "theme", input->theme, sizeof input->theme, 1, 15, &present) != 0) {
        return cc_admin_send_validation(conn, "theme is invalid.");
    }
    if (read_string(body, "body", input->body, sizeof input->body, 0, 2000, &present) != 0) {
        return cc_admin_send_validation(conn, "body is too long.");
    }
    if (read_string(body, "starts_at", input->starts_at, sizeof input->starts_at, 0, 40, &present) != 0) {
        return cc_admin_send_validation(conn, "starts_at is invalid.");
    }
    if (read_string(body, "ends_at", input->ends_at, sizeof input->ends_at, 0, 40, &present) != 0) {
        return cc_admin_send_validation(conn, "ends_at is invalid.");
    }

    long long sort_order = input->sort_order;
    int sort_present = 0;
    if (cc_admin_json_int64(body, "sort_order", 0, 1000000, &sort_order, &sort_present) != 0) {
        return cc_admin_send_validation(conn, "sort_order is invalid.");
    }
    if (sort_present) {
        input->sort_order = sort_order;
    }

    int is_active = input->is_active;
    int active_present = 0;
    if (cc_admin_json_bool(body, "is_active", &is_active, &active_present) != 0) {
        return cc_admin_send_validation(conn, "is_active must be true or false.");
    }
    if (active_present) {
        input->is_active = is_active;
    }

    if (creating && (input->placement[0] == '\0' || input->title[0] == '\0')) {
        return cc_admin_send_validation(conn, "placement and title are required.");
    }

    if (strcmp(input->theme, "forest") != 0
        && strcmp(input->theme, "clay") != 0
        && strcmp(input->theme, "gold") != 0
        && strcmp(input->theme, "sky") != 0
        && strcmp(input->theme, "cream") != 0) {
        return cc_admin_send_validation(conn, "theme must be forest, clay, gold, sky or cream.");
    }

    return 0;
}

static int send_banner(
    struct mg_connection *conn,
    cc_db *db,
    const char *banner_id,
    int status
)
{
    const char *params[1] = { banner_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text, placement, title, subtitle, image_url, link_url, cta_label, "
        "theme, body, sort_order, "
        "to_char(starts_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(ends_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "is_active, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM banners WHERE id = $1::uuid",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin banner detail", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_banner_not_found(conn);
    }

    json_object *banner = banner_json(result, 0);
    PQclear(result);

    if (banner == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the offer.");
    }

    return cc_admin_send_json_key(conn, status, "banner", banner);
}

static int handle_banner_create(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context
)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    cc_admin_banner_input input;
    memset(&input, 0, sizeof input);
    (void)cc_strlcpy(input.theme, "forest", sizeof input.theme);
    input.is_active = 1;

    int parse_status = banner_body(conn, body, &input, 1);

    if (parse_status != 0) {
        json_object_put(body);
        return parse_status;
    }

    char sort_text[32];
    (void)snprintf(sort_text, sizeof sort_text, "%lld", input.sort_order);

    const char *params[12] = {
        input.placement,
        input.title,
        input.subtitle[0] ? input.subtitle : NULL,
        input.image_url[0] ? input.image_url : NULL,
        input.link_url[0] ? input.link_url : NULL,
        input.cta_label[0] ? input.cta_label : NULL,
        input.theme,
        input.body[0] ? input.body : NULL,
        sort_text,
        input.starts_at[0] ? input.starts_at : NULL,
        input.ends_at[0] ? input.ends_at : NULL,
        input.is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO banners "
        "(placement, title, subtitle, image_url, link_url, cta_label, theme, body, "
        "sort_order, starts_at, ends_at, is_active) "
        "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9::int, $10::timestamptz, "
        "$11::timestamptz, $12::boolean) RETURNING id::text",
        12,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return content_db_error(conn, result, db, "admin banner create");
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the offer.");
    }

    char banner_id[40];
    (void)cc_strlcpy(banner_id, PQgetvalue(result, 0, 0), sizeof banner_id);
    PQclear(result);

    cc_admin_audit(db, context->user_id, "banner.create", "banner", banner_id, NULL, NULL);
    return send_banner(conn, db, banner_id, 201);
}

static int handle_banner_update(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *banner_id
)
{
    if (!cc_validate_uuid(banner_id)) {
        return send_banner_not_found(conn);
    }

    const char *lookup_params[1] = { banner_id };
    PGresult *lookup = cc_db_exec(
        db,
        "SELECT placement, title, subtitle, image_url, link_url, cta_label, theme, body, "
        "to_char(starts_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(ends_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "sort_order, is_active FROM banners WHERE id = $1::uuid",
        1,
        lookup_params
    );

    if (lookup == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(lookup)) {
        const int sent = cc_api_send_db_error(conn, "admin banner load", lookup, db);
        PQclear(lookup);
        return sent;
    }

    if (PQntuples(lookup) != 1) {
        PQclear(lookup);
        return send_banner_not_found(conn);
    }

    cc_admin_banner_input input;
    load_banner(lookup, 0, &input);
    PQclear(lookup);

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    int parse_status = banner_body(conn, body, &input, 0);

    if (parse_status != 0) {
        json_object_put(body);
        return parse_status;
    }

    char sort_text[32];
    (void)snprintf(sort_text, sizeof sort_text, "%lld", input.sort_order);

    const char *params[13] = {
        banner_id,
        input.placement,
        input.title,
        input.subtitle[0] ? input.subtitle : NULL,
        input.image_url[0] ? input.image_url : NULL,
        input.link_url[0] ? input.link_url : NULL,
        input.cta_label[0] ? input.cta_label : NULL,
        input.theme,
        input.body[0] ? input.body : NULL,
        sort_text,
        input.starts_at[0] ? input.starts_at : NULL,
        input.ends_at[0] ? input.ends_at : NULL,
        input.is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE banners SET placement = $2, title = $3, subtitle = $4, "
        "image_url = $5, link_url = $6, cta_label = $7, theme = $8, body = $9, "
        "sort_order = $10::int, starts_at = $11::timestamptz, "
        "ends_at = $12::timestamptz, is_active = $13::boolean, updated_at = now() "
        "WHERE id = $1::uuid RETURNING id::text",
        13,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return content_db_error(conn, result, db, "admin banner update");
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "banner.update", "banner", banner_id, NULL, NULL);
    return send_banner(conn, db, banner_id, 200);
}

static int handle_banner_delete(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *banner_id
)
{
    if (!cc_validate_uuid(banner_id)) {
        return send_banner_not_found(conn);
    }

    const char *params[1] = { banner_id };
    PGresult *result = cc_db_exec(
        db,
        "DELETE FROM banners WHERE id = $1::uuid RETURNING id::text",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin banner delete", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_banner_not_found(conn);
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "banner.delete", "banner", banner_id, NULL, NULL);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int page_body(
    struct mg_connection *conn,
    json_object *body,
    cc_admin_page_input *input,
    int creating
)
{
    int present = 0;

    if (read_string(body, "slug", input->slug, sizeof input->slug, 1, 160, &present) != 0) {
        return cc_admin_send_validation(conn, "slug must be a lowercase hyphenated slug.");
    }
    if (read_string(body, "title", input->title, sizeof input->title, 1, 200, &present) != 0) {
        return cc_admin_send_validation(conn, "title must be 1 to 200 characters.");
    }
    if (read_string(body, "body_md", input->body_md, sizeof input->body_md, 1, 20000, &present) != 0) {
        return cc_admin_send_validation(conn, "body_md must be 1 to 20000 characters.");
    }
    if (read_string(body, "seo_title", input->seo_title, sizeof input->seo_title, 0, 200, &present) != 0) {
        return cc_admin_send_validation(conn, "seo_title is too long.");
    }
    if (read_string(body, "seo_description", input->seo_description, sizeof input->seo_description, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "seo_description is too long.");
    }

    int published = input->is_published;
    int published_present = 0;
    if (cc_admin_json_bool(body, "is_published", &published, &published_present) != 0) {
        return cc_admin_send_validation(conn, "is_published must be true or false.");
    }
    if (published_present) {
        input->is_published = published;
    }

    if (creating && (input->slug[0] == '\0' || input->title[0] == '\0'
                     || input->body_md[0] == '\0')) {
        return cc_admin_send_validation(conn, "slug, title and body_md are required.");
    }

    if (input->slug[0] != '\0' && !cc_validate_slug(input->slug)) {
        return cc_admin_send_validation(conn, "slug must be a lowercase hyphenated slug.");
    }

    return 0;
}

static int send_page(
    struct mg_connection *conn,
    cc_db *db,
    const char *page_id,
    int status
)
{
    const char *params[1] = { page_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text, slug, title, body_md, seo_title, seo_description, "
        "is_published, "
        "to_char(published_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM pages WHERE id = $1::uuid",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin page detail", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_page_not_found(conn);
    }

    json_object *page = page_json(result, 0);
    PQclear(result);

    if (page == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the page.");
    }

    return cc_admin_send_json_key(conn, status, "page", page);
}

static int handle_page_create(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context
)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    cc_admin_page_input input;
    memset(&input, 0, sizeof input);

    int parse_status = page_body(conn, body, &input, 1);

    if (parse_status != 0) {
        json_object_put(body);
        return parse_status;
    }

    const char *params[7] = {
        input.slug,
        input.title,
        input.body_md,
        input.seo_title[0] ? input.seo_title : NULL,
        input.seo_description[0] ? input.seo_description : NULL,
        input.is_published ? "true" : "false",
        input.is_published ? "now()" : NULL
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO pages "
        "(slug, title, body_md, seo_title, seo_description, is_published, published_at) "
        "VALUES ($1, $2, $3, $4, $5, $6::boolean, "
        "CASE WHEN $7::text IS NULL THEN NULL ELSE now() END) RETURNING id::text",
        7,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return content_db_error(conn, result, db, "admin page create");
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the page.");
    }

    char page_id[40];
    (void)cc_strlcpy(page_id, PQgetvalue(result, 0, 0), sizeof page_id);
    PQclear(result);

    cc_admin_audit(db, context->user_id, "page.create", "page", page_id, NULL, NULL);
    return send_page(conn, db, page_id, 201);
}

static int handle_page_update(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *page_id
)
{
    if (!cc_validate_uuid(page_id)) {
        return send_page_not_found(conn);
    }

    const char *lookup_params[1] = { page_id };
    PGresult *lookup = cc_db_exec(
        db,
        "SELECT slug, title, body_md, seo_title, seo_description, is_published "
        "FROM pages WHERE id = $1::uuid",
        1,
        lookup_params
    );

    if (lookup == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(lookup)) {
        const int sent = cc_api_send_db_error(conn, "admin page load", lookup, db);
        PQclear(lookup);
        return sent;
    }

    if (PQntuples(lookup) != 1) {
        PQclear(lookup);
        return send_page_not_found(conn);
    }

    cc_admin_page_input input;
    memset(&input, 0, sizeof input);
    #define COPY_PAGE(column, field) \
        do { \
            if (!PQgetisnull(lookup, 0, column)) { \
                (void)cc_strlcpy(input.field, PQgetvalue(lookup, 0, column), sizeof input.field); \
            } \
        } while (0)
    COPY_PAGE(0, slug);
    COPY_PAGE(1, title);
    COPY_PAGE(2, body_md);
    COPY_PAGE(3, seo_title);
    COPY_PAGE(4, seo_description);
    #undef COPY_PAGE
    input.is_published = cc_api_pg_bool(lookup, 0, 5);
    PQclear(lookup);

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    int parse_status = page_body(conn, body, &input, 0);

    if (parse_status != 0) {
        json_object_put(body);
        return parse_status;
    }

    const char *params[7] = {
        page_id,
        input.slug,
        input.title,
        input.body_md,
        input.seo_title[0] ? input.seo_title : NULL,
        input.seo_description[0] ? input.seo_description : NULL,
        input.is_published ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE pages SET slug = $2, title = $3, body_md = $4, seo_title = $5, "
        "seo_description = $6, is_published = $7::boolean, "
        "published_at = CASE WHEN $7::boolean THEN COALESCE(published_at, now()) "
        "ELSE NULL END, updated_at = now() "
        "WHERE id = $1::uuid RETURNING id::text",
        7,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return content_db_error(conn, result, db, "admin page update");
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "page.update", "page", page_id, NULL, NULL);
    return send_page(conn, db, page_id, 200);
}

static int handle_page_delete(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *page_id
)
{
    if (!cc_validate_uuid(page_id)) {
        return send_page_not_found(conn);
    }

    const char *params[1] = { page_id };
    PGresult *result = cc_db_exec(
        db,
        "DELETE FROM pages WHERE id = $1::uuid RETURNING id::text",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin page delete", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_page_not_found(conn);
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "page.delete", "page", page_id, NULL, NULL);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int faq_body(
    struct mg_connection *conn,
    json_object *body,
    cc_admin_faq_input *input,
    int creating
)
{
    int present = 0;

    if (read_string(body, "category", input->category, sizeof input->category, 0, 80, &present) != 0) {
        return cc_admin_send_validation(conn, "category is too long.");
    }
    if (read_string(body, "question", input->question, sizeof input->question, 1, 300, &present) != 0) {
        return cc_admin_send_validation(conn, "question must be 1 to 300 characters.");
    }
    if (read_string(body, "answer_md", input->answer_md, sizeof input->answer_md, 1, 8000, &present) != 0) {
        return cc_admin_send_validation(conn, "answer_md must be 1 to 8000 characters.");
    }

    long long sort_order = input->sort_order;
    int sort_present = 0;
    if (cc_admin_json_int64(body, "sort_order", 0, 1000000, &sort_order, &sort_present) != 0) {
        return cc_admin_send_validation(conn, "sort_order is invalid.");
    }
    if (sort_present) {
        input->sort_order = sort_order;
    }

    int active = input->is_active;
    int active_present = 0;
    if (cc_admin_json_bool(body, "is_active", &active, &active_present) != 0) {
        return cc_admin_send_validation(conn, "is_active must be true or false.");
    }
    if (active_present) {
        input->is_active = active;
    }

    if (creating && (input->question[0] == '\0' || input->answer_md[0] == '\0')) {
        return cc_admin_send_validation(conn, "question and answer_md are required.");
    }

    if (!input->category[0]) {
        (void)cc_strlcpy(input->category, "General", sizeof input->category);
    }

    return 0;
}

static int send_faq(
    struct mg_connection *conn,
    cc_db *db,
    const char *faq_id,
    int status
)
{
    const char *params[1] = { faq_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text, category, question, answer_md, sort_order, is_active, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM faqs WHERE id = $1::uuid",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin faq detail", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_faq_not_found(conn);
    }

    json_object *faq = faq_json(result, 0);
    PQclear(result);

    if (faq == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the FAQ.");
    }

    return cc_admin_send_json_key(conn, status, "faq", faq);
}

static int handle_faq_create(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context
)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    cc_admin_faq_input input;
    memset(&input, 0, sizeof input);
    input.is_active = 1;
    (void)cc_strlcpy(input.category, "General", sizeof input.category);

    int parse_status = faq_body(conn, body, &input, 1);

    if (parse_status != 0) {
        json_object_put(body);
        return parse_status;
    }

    char sort_text[32];
    (void)snprintf(sort_text, sizeof sort_text, "%lld", input.sort_order);

    const char *params[5] = {
        input.category,
        input.question,
        input.answer_md,
        sort_text,
        input.is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO faqs (category, question, answer_md, sort_order, is_active) "
        "VALUES ($1, $2, $3, $4::int, $5::boolean) RETURNING id::text",
        5,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return content_db_error(conn, result, db, "admin faq create");
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the FAQ.");
    }

    char faq_id[40];
    (void)cc_strlcpy(faq_id, PQgetvalue(result, 0, 0), sizeof faq_id);
    PQclear(result);

    cc_admin_audit(db, context->user_id, "faq.create", "faq", faq_id, NULL, NULL);
    return send_faq(conn, db, faq_id, 201);
}

static int handle_faq_update(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *faq_id
)
{
    if (!cc_validate_uuid(faq_id)) {
        return send_faq_not_found(conn);
    }

    const char *lookup_params[1] = { faq_id };
    PGresult *lookup = cc_db_exec(
        db,
        "SELECT category, question, answer_md, sort_order, is_active "
        "FROM faqs WHERE id = $1::uuid",
        1,
        lookup_params
    );

    if (lookup == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(lookup)) {
        const int sent = cc_api_send_db_error(conn, "admin faq load", lookup, db);
        PQclear(lookup);
        return sent;
    }

    if (PQntuples(lookup) != 1) {
        PQclear(lookup);
        return send_faq_not_found(conn);
    }

    cc_admin_faq_input input;
    memset(&input, 0, sizeof input);
    if (!PQgetisnull(lookup, 0, 0)) {
        (void)cc_strlcpy(input.category, PQgetvalue(lookup, 0, 0), sizeof input.category);
    }
    if (!PQgetisnull(lookup, 0, 1)) {
        (void)cc_strlcpy(input.question, PQgetvalue(lookup, 0, 1), sizeof input.question);
    }
    if (!PQgetisnull(lookup, 0, 2)) {
        (void)cc_strlcpy(input.answer_md, PQgetvalue(lookup, 0, 2), sizeof input.answer_md);
    }
    input.sort_order = PQgetisnull(lookup, 0, 3)
        ? 0
        : strtoll(PQgetvalue(lookup, 0, 3), NULL, 10);
    input.is_active = cc_api_pg_bool(lookup, 0, 4);
    PQclear(lookup);

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    int parse_status = faq_body(conn, body, &input, 0);

    if (parse_status != 0) {
        json_object_put(body);
        return parse_status;
    }

    char sort_text[32];
    (void)snprintf(sort_text, sizeof sort_text, "%lld", input.sort_order);

    const char *params[6] = {
        faq_id,
        input.category,
        input.question,
        input.answer_md,
        sort_text,
        input.is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE faqs SET category = $2, question = $3, answer_md = $4, "
        "sort_order = $5::int, is_active = $6::boolean, updated_at = now() "
        "WHERE id = $1::uuid RETURNING id::text",
        6,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return content_db_error(conn, result, db, "admin faq update");
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "faq.update", "faq", faq_id, NULL, NULL);
    return send_faq(conn, db, faq_id, 200);
}

static int handle_faq_delete(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *faq_id
)
{
    if (!cc_validate_uuid(faq_id)) {
        return send_faq_not_found(conn);
    }

    const char *params[1] = { faq_id };
    PGresult *result = cc_db_exec(
        db,
        "DELETE FROM faqs WHERE id = $1::uuid RETURNING id::text",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin faq delete", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_faq_not_found(conn);
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "faq.delete", "faq", faq_id, NULL, NULL);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int handle_content_all(struct mg_connection *conn, cc_db *db)
{
    json_object *root = json_object_new_object();
    json_object *settings = json_object_new_object();
    json_object *pages = json_object_new_array();
    json_object *banners = json_object_new_array();
    json_object *faqs = json_object_new_array();

    if (root == NULL || settings == NULL || pages == NULL || banners == NULL || faqs == NULL) {
        if (root != NULL) json_object_put(root);
        if (settings != NULL) json_object_put(settings);
        if (pages != NULL) json_object_put(pages);
        if (banners != NULL) json_object_put(banners);
        if (faqs != NULL) json_object_put(faqs);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load content.");
    }

    PGresult *setting_result = cc_db_exec(
        db,
        "SELECT key, value::text FROM settings WHERE key LIKE 'storefront.%' ORDER BY key",
        0,
        NULL
    );

    if (setting_result == NULL || !cc_db_result_ok(setting_result)) {
        if (setting_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "admin settings", setting_result, db);
            PQclear(setting_result);
            json_object_put(root);
            json_object_put(settings);
            json_object_put(pages);
            json_object_put(banners);
            json_object_put(faqs);
            return sent;
        }
        json_object_put(root);
        json_object_put(settings);
        json_object_put(pages);
        json_object_put(banners);
        json_object_put(faqs);
        return cc_admin_send_db_unavailable(conn);
    }

    for (int row = 0; row < PQntuples(setting_result); ++row) {
        json_object *value = json_tokener_parse(PQgetvalue(setting_result, row, 1));

        if (value == NULL) {
            value = json_object_new_object();
        }

        json_object_object_add(
            settings,
            PQgetvalue(setting_result, row, 0),
            value
        );
    }
    PQclear(setting_result);

    PGresult *page_result = cc_db_exec(
        db,
        "SELECT id::text, slug, title, body_md, seo_title, seo_description, is_published, "
        "to_char(published_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM pages ORDER BY updated_at DESC, slug",
        0,
        NULL
    );

    if (page_result == NULL || !cc_db_result_ok(page_result)) {
        if (page_result != NULL) {
            PQclear(page_result);
        }
        json_object_put(root);
        json_object_put(settings);
        json_object_put(pages);
        json_object_put(banners);
        json_object_put(faqs);
        return cc_admin_send_db_unavailable(conn);
    }

    for (int row = 0; row < PQntuples(page_result); ++row) {
        json_object *page = page_json(page_result, row);

        if (page != NULL) {
            json_object_array_add(pages, page);
        }
    }
    PQclear(page_result);

    PGresult *banner_result = cc_db_exec(
        db,
        "SELECT id::text, placement, title, subtitle, image_url, link_url, cta_label, "
        "theme, body, sort_order, "
        "to_char(starts_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(ends_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "is_active, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM banners ORDER BY placement, sort_order, created_at DESC",
        0,
        NULL
    );

    if (banner_result == NULL || !cc_db_result_ok(banner_result)) {
        if (banner_result != NULL) {
            PQclear(banner_result);
        }
        json_object_put(root);
        json_object_put(settings);
        json_object_put(pages);
        json_object_put(banners);
        json_object_put(faqs);
        return cc_admin_send_db_unavailable(conn);
    }

    for (int row = 0; row < PQntuples(banner_result); ++row) {
        json_object *banner = banner_json(banner_result, row);

        if (banner != NULL) {
            json_object_array_add(banners, banner);
        }
    }
    PQclear(banner_result);

    PGresult *faq_result = cc_db_exec(
        db,
        "SELECT id::text, category, question, answer_md, sort_order, is_active, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM faqs ORDER BY sort_order, question",
        0,
        NULL
    );

    if (faq_result == NULL || !cc_db_result_ok(faq_result)) {
        if (faq_result != NULL) {
            PQclear(faq_result);
        }
        json_object_put(root);
        json_object_put(settings);
        json_object_put(pages);
        json_object_put(banners);
        json_object_put(faqs);
        return cc_admin_send_db_unavailable(conn);
    }

    for (int row = 0; row < PQntuples(faq_result); ++row) {
        json_object *faq = faq_json(faq_result, row);

        if (faq != NULL) {
            json_object_array_add(faqs, faq);
        }
    }
    PQclear(faq_result);

    json_object_object_add(root, "settings", settings);
    json_object_object_add(root, "pages", pages);
    json_object_object_add(root, "banners", banners);
    json_object_object_add(root, "faqs", faqs);

    const char *rendered = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, rendered);
    json_object_put(root);
    return sent;
}

static int handle_settings_put(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *key
)
{
    if (strcmp(key, "storefront.home") != 0) {
        return cc_admin_send_validation(conn, "Unknown storefront setting.");
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    json_object *value = NULL;

    if (!json_object_object_get_ex(body, "value", &value)
        || value == NULL
        || !json_object_is_type(value, json_type_object)) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "value must be a JSON object.");
    }

    const char *value_text = json_object_to_json_string_ext(value, JSON_C_TO_STRING_PLAIN);

    if (value_text == NULL || strlen(value_text) > 60000) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "value is too large.");
    }

    const char *params[3] = { key, value_text, context->user_id };
    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO settings (key, value, type, updated_by) "
        "VALUES ($1, $2::jsonb, 'json', $3::uuid) "
        "ON CONFLICT (key) DO UPDATE SET value = EXCLUDED.value, "
        "type = 'json', updated_by = EXCLUDED.updated_by, updated_at = now() "
        "RETURNING key, value::text",
        3,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return content_db_error(conn, result, db, "admin setting update");
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not save the setting.");
    }

    json_object *root = json_object_new_object();
    json_object_object_add(root, "key", json_object_new_string(PQgetvalue(result, 0, 0)));
    json_object_object_add(
        root,
        "value",
        json_tokener_parse(PQgetvalue(result, 0, 1))
    );
    PQclear(result);

    cc_admin_audit(db, context->user_id, "setting.update", "setting", key, NULL, NULL);
    const char *rendered = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, rendered);
    json_object_put(root);
    return sent;
}

int cc_admin_content_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *suffix
)
{
    if (strcmp(suffix, "/content") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        }
        return handle_content_all(conn, db);
    }

    if (strncmp(suffix, "/content/settings/", 18) == 0) {
        if (!cc_http_is_method(conn, "PUT")) {
            return cc_http_send_method_not_allowed(conn, "PUT", "Use PUT for this endpoint.");
        }

        char key[128];

        if (cc_api_decode_path(suffix + 18, key, sizeof key) != 0) {
            return cc_admin_send_validation(conn, "Unknown storefront setting.");
        }

        return handle_settings_put(conn, db, context, key);
    }

    if (strcmp(suffix, "/banners") == 0 && cc_http_is_method(conn, "POST")) {
        return handle_banner_create(conn, db, context);
    }

    if (strncmp(suffix, "/banners/", 9) == 0) {
        char banner_id[64];

        if (cc_api_decode_path(suffix + 9, banner_id, sizeof banner_id) != 0
            || strchr(suffix + 9, '/') != NULL) {
            return send_banner_not_found(conn);
        }

        if (cc_http_is_method(conn, "PATCH")) {
            return handle_banner_update(conn, db, context, banner_id);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_banner_delete(conn, db, context, banner_id);
        }
        return -2;
    }

    if (strcmp(suffix, "/pages") == 0 && cc_http_is_method(conn, "POST")) {
        return handle_page_create(conn, db, context);
    }

    if (strncmp(suffix, "/pages/", 7) == 0) {
        char page_id[64];

        if (cc_api_decode_path(suffix + 7, page_id, sizeof page_id) != 0
            || strchr(suffix + 7, '/') != NULL) {
            return send_page_not_found(conn);
        }

        if (cc_http_is_method(conn, "PATCH")) {
            return handle_page_update(conn, db, context, page_id);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_page_delete(conn, db, context, page_id);
        }
        return -2;
    }

    if (strcmp(suffix, "/faqs") == 0 && cc_http_is_method(conn, "POST")) {
        return handle_faq_create(conn, db, context);
    }

    if (strncmp(suffix, "/faqs/", 6) == 0) {
        char faq_id[64];

        if (cc_api_decode_path(suffix + 6, faq_id, sizeof faq_id) != 0
            || strchr(suffix + 6, '/') != NULL) {
            return send_faq_not_found(conn);
        }

        if (cc_http_is_method(conn, "PATCH")) {
            return handle_faq_update(conn, db, context, faq_id);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_faq_delete(conn, db, context, faq_id);
        }
        return -2;
    }

    return -2;
}
