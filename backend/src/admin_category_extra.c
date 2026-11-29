#include "admin_category_extra.h"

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

typedef struct cc_admin_category_input {
    char slug[161];
    char name[201];
    char name_bn[201];
    char name_en[201];
    char description[501];
    char description_bn[501];
    char description_en[501];
    char image_url[501];
    long long sort_order;
    int is_active;
} cc_admin_category_input;

static int send_category_not_found(struct mg_connection *conn)
{
    return cc_http_send_error(conn, 404, "CATEGORY_NOT_FOUND", "The category was not found.");
}

static json_object *category_json(const PGresult *result, int row)
{
    json_object *category = json_object_new_object();

    if (category == NULL) {
        return NULL;
    }

    cc_api_add_pg_string(category, "id", result, row, 0);
    cc_api_add_pg_string(category, "slug", result, row, 1);
    cc_api_add_pg_string(category, "name_bn", result, row, 2);
    cc_api_add_pg_string(category, "name_en", result, row, 3);
    cc_api_add_pg_string(category, "description_bn", result, row, 4);
    cc_api_add_pg_string(category, "description_en", result, row, 5);
    cc_api_add_pg_string(category, "image_url", result, row, 6);
    cc_api_add_pg_int64(category, "sort_order", result, row, 7);
    cc_api_add_pg_bool(category, "is_active", result, row, 8);
    cc_api_add_pg_int64(category, "product_count", result, row, 9);
    cc_api_add_pg_string(category, "created_at", result, row, 10);
    cc_api_add_pg_string(category, "updated_at", result, row, 11);

    return category;
}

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
    char value[1024];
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

static int apply_category_body(
    struct mg_connection *conn,
    json_object *body,
    cc_admin_category_input *input,
    int creating
)
{
    int present = 0;

    if (read_string(body, "slug", input->slug, sizeof input->slug, 1, 160, &present) != 0) {
        return cc_admin_send_validation(conn, "slug must be a lowercase hyphenated slug.");
    }
    if (read_string(body, "name_bn", input->name_bn, sizeof input->name_bn, 0, 120, &present) != 0) {
        return cc_admin_send_validation(conn, "name_bn is too long.");
    }
    if (read_string(body, "name_en", input->name_en, sizeof input->name_en, 0, 120, &present) != 0) {
        return cc_admin_send_validation(conn, "name_en is too long.");
    }
    if (read_string(body, "description_bn", input->description_bn, sizeof input->description_bn, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "description_bn is too long.");
    }
    if (read_string(body, "description_en", input->description_en, sizeof input->description_en, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "description_en is too long.");
    }
    if (read_string(body, "image_url", input->image_url, sizeof input->image_url, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "image_url is too long.");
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

    if (creating && input->slug[0] == '\0') {
        return cc_admin_send_validation(conn, "slug is required.");
    }

    if (!input->name_en[0] && !input->name_bn[0]) {
        return cc_admin_send_validation(conn, "A category name is required.");
    }
    if (!input->name_en[0]) {
        (void)cc_strlcpy(input->name_en, input->name_bn, sizeof input->name_en);
    }
    if (!input->name_bn[0]) {
        (void)cc_strlcpy(input->name_bn, input->name_en, sizeof input->name_bn);
    }

    (void)cc_strlcpy(input->name, input->name_en, sizeof input->name);

    if (!input->description_bn[0] && input->description_en[0]) {
        (void)cc_strlcpy(input->description_bn, input->description_en, sizeof input->description_bn);
    }
    if (!input->description_en[0] && input->description_bn[0]) {
        (void)cc_strlcpy(input->description_en, input->description_bn, sizeof input->description_en);
    }

    (void)cc_strlcpy(
        input->description,
        input->description_en[0] ? input->description_en : input->description_bn,
        sizeof input->description
    );

    if (!cc_validate_slug(input->slug)) {
        return cc_admin_send_validation(conn, "slug must be a lowercase hyphenated slug.");
    }

    return 0;
}

static int send_category(
    struct mg_connection *conn,
    cc_db *db,
    const char *category_id,
    int status
)
{
    const char *params[1] = { category_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT c.id::text, c.slug, COALESCE(c.name_bn, ''), COALESCE(c.name_en, ''), "
        "COALESCE(c.description_bn, ''), COALESCE(c.description_en, ''), "
        "COALESCE(c.image_url, ''), c.sort_order, c.is_active, "
        "(SELECT count(*) FROM products p WHERE p.category_id = c.id)::bigint, "
        "to_char(c.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(c.updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM categories c WHERE c.id = $1::uuid",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin category detail", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_category_not_found(conn);
    }

    json_object *category = category_json(result, 0);
    PQclear(result);

    if (category == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the category.");
    }

    return cc_admin_send_json_key(conn, status, "category", category);
}

static int handle_categories_list(struct mg_connection *conn, cc_db *db)
{
    PGresult *result = cc_db_exec(
        db,
        "SELECT c.id::text, c.slug, COALESCE(c.name_bn, ''), COALESCE(c.name_en, ''), "
        "COALESCE(c.description_bn, ''), COALESCE(c.description_en, ''), "
        "COALESCE(c.image_url, ''), c.sort_order, c.is_active, "
        "(SELECT count(*) FROM products p WHERE p.category_id = c.id)::bigint, "
        "to_char(c.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(c.updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM categories c ORDER BY c.sort_order, c.name, c.id",
        0,
        NULL
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin category list", result, db);
        PQclear(result);
        return sent;
    }

    json_object *categories = json_object_new_array();

    if (categories == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list categories.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *category = category_json(result, row);

        if (category != NULL) {
            json_object_array_add(categories, category);
        }
    }

    PQclear(result);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(categories);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list categories.");
    }

    json_object_object_add(root, "categories", categories);
    json_object_object_add(root, "total", json_object_new_int((int)json_object_array_length(categories)));

    const char *rendered = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, rendered);
    json_object_put(root);
    return sent;
}

static int handle_category_create(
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

    cc_admin_category_input input;
    memset(&input, 0, sizeof input);
    input.is_active = 1;

    int parse_status = apply_category_body(conn, body, &input, 1);

    if (parse_status != 0) {
        json_object_put(body);
        return parse_status;
    }

    char sort_text[32];
    (void)snprintf(sort_text, sizeof sort_text, "%lld", input.sort_order);

    const char *params[10] = {
        input.name,
        input.name_bn,
        input.name_en,
        input.slug,
        input.description[0] ? input.description : NULL,
        input.description_bn[0] ? input.description_bn : NULL,
        input.description_en[0] ? input.description_en : NULL,
        input.image_url[0] ? input.image_url : NULL,
        sort_text,
        input.is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO categories "
        "(name, name_bn, name_en, slug, description, description_bn, description_en, "
        "image_url, sort_order, is_active) "
        "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9::int, $10::boolean) "
        "RETURNING id::text",
        10,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const char *state = cc_db_sqlstate(result);

        if (state != NULL && strcmp(state, "23505") == 0) {
            PQclear(result);
            return cc_http_send_error(
                conn,
                409,
                "CATEGORY_EXISTS",
                "A category with this slug already exists."
            );
        }

        if (state != NULL && (strcmp(state, "23514") == 0 || strcmp(state, "22P02") == 0)) {
            PQclear(result);
            return cc_admin_send_validation(conn, "The category values are invalid.");
        }

        const int sent = cc_api_send_db_error(conn, "admin category create", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the category.");
    }

    char category_id[40];
    (void)cc_strlcpy(category_id, PQgetvalue(result, 0, 0), sizeof category_id);
    PQclear(result);

    cc_admin_audit(db, context->user_id, "category.create", "category", category_id, NULL, NULL);
    return send_category(conn, db, category_id, 201);
}

static int handle_category_update(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *category_id
)
{
    if (!cc_validate_uuid(category_id)) {
        return send_category_not_found(conn);
    }

    const char *lookup_params[1] = { category_id };
    PGresult *lookup = cc_db_exec(
        db,
        "SELECT slug, COALESCE(name_bn, ''), COALESCE(name_en, ''), "
        "COALESCE(description, ''), COALESCE(description_bn, ''), "
        "COALESCE(description_en, ''), COALESCE(image_url, ''), sort_order, is_active "
        "FROM categories WHERE id = $1::uuid",
        1,
        lookup_params
    );

    if (lookup == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(lookup)) {
        const int sent = cc_api_send_db_error(conn, "admin category load", lookup, db);
        PQclear(lookup);
        return sent;
    }

    if (PQntuples(lookup) != 1) {
        PQclear(lookup);
        return send_category_not_found(conn);
    }

    cc_admin_category_input input;
    memset(&input, 0, sizeof input);
    (void)cc_strlcpy(input.slug, PQgetvalue(lookup, 0, 0), sizeof input.slug);
    (void)cc_strlcpy(input.name_bn, PQgetvalue(lookup, 0, 1), sizeof input.name_bn);
    (void)cc_strlcpy(input.name_en, PQgetvalue(lookup, 0, 2), sizeof input.name_en);
    (void)cc_strlcpy(input.description, PQgetvalue(lookup, 0, 3), sizeof input.description);
    (void)cc_strlcpy(input.description_bn, PQgetvalue(lookup, 0, 4), sizeof input.description_bn);
    (void)cc_strlcpy(input.description_en, PQgetvalue(lookup, 0, 5), sizeof input.description_en);
    (void)cc_strlcpy(input.image_url, PQgetvalue(lookup, 0, 6), sizeof input.image_url);
    input.sort_order = PQgetisnull(lookup, 0, 7)
        ? 0
        : strtoll(PQgetvalue(lookup, 0, 7), NULL, 10);
    input.is_active = cc_api_pg_bool(lookup, 0, 8);
    PQclear(lookup);

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    int parse_status = apply_category_body(conn, body, &input, 0);

    if (parse_status != 0) {
        json_object_put(body);
        return parse_status;
    }

    char sort_text[32];
    (void)snprintf(sort_text, sizeof sort_text, "%lld", input.sort_order);

    const char *params[11] = {
        category_id,
        input.name,
        input.name_bn,
        input.name_en,
        input.slug,
        input.description[0] ? input.description : NULL,
        input.description_bn[0] ? input.description_bn : NULL,
        input.description_en[0] ? input.description_en : NULL,
        input.image_url[0] ? input.image_url : NULL,
        sort_text,
        input.is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE categories SET name = $2, name_bn = $3, name_en = $4, slug = $5, "
        "description = $6, description_bn = $7, description_en = $8, "
        "image_url = $9, sort_order = $10::int, is_active = $11::boolean, "
        "updated_at = now() WHERE id = $1::uuid RETURNING id::text",
        11,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const char *state = cc_db_sqlstate(result);

        if (state != NULL && strcmp(state, "23505") == 0) {
            PQclear(result);
            return cc_http_send_error(
                conn,
                409,
                "CATEGORY_EXISTS",
                "A category with this slug already exists."
            );
        }

        if (state != NULL && (strcmp(state, "23514") == 0 || strcmp(state, "22P02") == 0)) {
            PQclear(result);
            return cc_admin_send_validation(conn, "The category values are invalid.");
        }

        const int sent = cc_api_send_db_error(conn, "admin category update", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_category_not_found(conn);
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "category.update", "category", category_id, NULL, NULL);
    return send_category(conn, db, category_id, 200);
}

static int handle_category_delete(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *category_id
)
{
    if (!cc_validate_uuid(category_id)) {
        return send_category_not_found(conn);
    }

    const char *count_params[1] = { category_id };
    PGresult *count = cc_db_exec(
        db,
        "SELECT count(*)::bigint FROM products WHERE category_id = $1::uuid",
        1,
        count_params
    );

    if (count == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(count)) {
        const int sent = cc_api_send_db_error(conn, "admin category product count", count, db);
        PQclear(count);
        return sent;
    }

    const long long product_count = PQgetisnull(count, 0, 0)
        ? 0
        : strtoll(PQgetvalue(count, 0, 0), NULL, 10);
    PQclear(count);

    if (product_count > 0) {
        return cc_http_send_error(
            conn,
            409,
            "CATEGORY_NOT_EMPTY",
            "Move or reassign the products in this category before deleting it."
        );
    }

    PGresult *result = cc_db_exec(
        db,
        "DELETE FROM categories WHERE id = $1::uuid RETURNING id::text",
        1,
        count_params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin category delete", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_category_not_found(conn);
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "category.delete", "category", category_id, NULL, NULL);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

int cc_admin_category_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *suffix
)
{
    if (strcmp(suffix, "/categories") == 0) {
        if (cc_http_is_method(conn, "GET")) {
            return handle_categories_list(conn, db);
        }
        if (cc_http_is_method(conn, "POST")) {
            return handle_category_create(conn, db, context);
        }

        return cc_http_send_method_not_allowed(conn, "GET, POST", "Use GET or POST for this endpoint.");
    }

    if (strncmp(suffix, "/categories/", 12) == 0) {
        const char *raw = suffix + 12;
        char category_id[64];

        if (raw[0] == '\0' || strchr(raw, '/') != NULL
            || cc_api_decode_path(raw, category_id, sizeof category_id) != 0) {
            return send_category_not_found(conn);
        }

        if (cc_http_is_method(conn, "PATCH")) {
            return handle_category_update(conn, db, context, category_id);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_category_delete(conn, db, context, category_id);
        }

        return cc_http_send_method_not_allowed(conn, "PATCH, DELETE", "Use PATCH or DELETE.");
    }

    return -2;
}
