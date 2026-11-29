#include "admin_catalog_extra.h"

#include "admin_util.h"
#include "api_util.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CC_ADMIN_NAME_SIZE 201
#define CC_ADMIN_SLUG_SIZE 161
#define CC_ADMIN_SHORT_SIZE 501
#define CC_ADMIN_DESC_SIZE 4001
#define CC_ADMIN_SIZE_SIZE 121
#define CC_ADMIN_SMALL_SIZE 33
#define CC_ADMIN_HIGHLIGHTS_SIZE 16384
#define CC_ADMIN_SEO_DESC_SIZE 501

typedef struct cc_admin_product_input {
    char category_id[40];
    char name[CC_ADMIN_NAME_SIZE];
    char name_bn[CC_ADMIN_NAME_SIZE];
    char name_en[CC_ADMIN_NAME_SIZE];
    char slug[CC_ADMIN_SLUG_SIZE];
    char sku_base[81];
    char short_description[CC_ADMIN_SHORT_SIZE];
    char short_description_bn[CC_ADMIN_SHORT_SIZE];
    char short_description_en[CC_ADMIN_SHORT_SIZE];
    char description_md[CC_ADMIN_DESC_SIZE];
    char description_bn[CC_ADMIN_DESC_SIZE];
    char description_en[CC_ADMIN_DESC_SIZE];
    char size_bn[CC_ADMIN_SIZE_SIZE];
    char size_en[CC_ADMIN_SIZE_SIZE];
    char pack_label[CC_ADMIN_SIZE_SIZE];
    char status[32];
    int is_featured;
    long long price;
    long long compare_at_price;
    int has_compare_at_price;
    long long cost_price;
    int has_cost_price;
    char badge[CC_ADMIN_SMALL_SIZE];
    char tone[CC_ADMIN_SMALL_SIZE];
    char kind[CC_ADMIN_SMALL_SIZE];
    char highlights[CC_ADMIN_HIGHLIGHTS_SIZE];
    char seo_title[CC_ADMIN_NAME_SIZE];
    char seo_description[CC_ADMIN_SEO_DESC_SIZE];
} cc_admin_product_input;

static int send_product_not_found(struct mg_connection *conn)
{
    return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
}

static int send_variant_not_found(struct mg_connection *conn)
{
    return cc_http_send_error(conn, 404, "VARIANT_NOT_FOUND", "The variant was not found.");
}

static int send_batch_not_found(struct mg_connection *conn)
{
    return cc_http_send_error(conn, 404, "BATCH_NOT_FOUND", "The inventory batch was not found.");
}

static void copy_column(
    const PGresult *result,
    int row,
    int column,
    char *out,
    size_t out_size
)
{
    if (result == NULL || PQgetisnull(result, row, column)) {
        if (out_size > 0) {
            out[0] = '\0';
        }
        return;
    }

    (void)cc_strlcpy(out, PQgetvalue(result, row, column), out_size);
}

static int json_nullable_int64(
    json_object *body,
    const char *key,
    long long minimum,
    long long maximum,
    long long *out,
    int *state
)
{
    json_object *value = NULL;

    if (state != NULL) {
        *state = 0;
    }

    if (body == NULL || key == NULL
        || !json_object_object_get_ex(body, key, &value)) {
        return 0;
    }

    if (value == NULL || json_object_is_type(value, json_type_null)) {
        if (state != NULL) {
            *state = 2;
        }
        return 0;
    }

    if (!json_object_is_type(value, json_type_int)) {
        return -1;
    }

    const long long parsed = (long long)json_object_get_int64(value);

    if (parsed < minimum || parsed > maximum) {
        return -1;
    }

    if (out != NULL) {
        *out = parsed;
    }
    if (state != NULL) {
        *state = 1;
    }

    return 0;
}

static int looks_like_date(const char *value)
{
    if (value == NULL || strlen(value) != 10 || value[4] != '-' || value[7] != '-') {
        return 0;
    }

    for (size_t index = 0; index < 10; ++index) {
        if (index == 4 || index == 7) {
            continue;
        }
        if (!isdigit((unsigned char)value[index])) {
            return 0;
        }
    }

    return 1;
}

static int read_optional_string(
    json_object *body,
    const char *key,
    char *out,
    size_t out_size,
    size_t minimum,
    size_t maximum,
    int *present
)
{
    char value[CC_ADMIN_HIGHLIGHTS_SIZE];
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

static int load_product_input(
    cc_db *db,
    const char *product_id,
    cc_admin_product_input *input,
    PGresult **out_error
)
{
    memset(input, 0, sizeof *input);
    (void)cc_strlcpy(input->status, "draft", sizeof input->status);
    (void)cc_strlcpy(input->highlights, "{}", sizeof input->highlights);

    const char *params[1] = { product_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT p.category_id::text, p.name, p.name_bn, p.name_en, p.slug, p.sku_base, "
        "COALESCE(p.short_description, ''), COALESCE(p.short_description_bn, ''), "
        "COALESCE(p.short_description_en, ''), COALESCE(p.description_md, ''), "
        "COALESCE(p.description_bn, ''), COALESCE(p.description_en, ''), "
        "COALESCE(p.size_bn, ''), COALESCE(p.size_en, ''), COALESCE(p.pack_label, ''), "
        "p.status, p.is_featured, p.price, p.compare_at_price, p.cost_price, "
        "COALESCE(p.badge, ''), COALESCE(p.tone, ''), COALESCE(p.kind, ''), "
        "p.highlights::text, COALESCE(p.seo_title, ''), COALESCE(p.seo_description, '') "
        "FROM products p WHERE p.id = $1::uuid AND p.deleted_at IS NULL",
        1,
        params
    );

    if (result == NULL) {
        return -1;
    }

    if (!cc_db_result_ok(result)) {
        if (out_error != NULL) {
            *out_error = result;
        } else {
            PQclear(result);
        }
        return -1;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return 1;
    }

    copy_column(result, 0, 0, input->category_id, sizeof input->category_id);
    copy_column(result, 0, 1, input->name, sizeof input->name);
    copy_column(result, 0, 2, input->name_bn, sizeof input->name_bn);
    copy_column(result, 0, 3, input->name_en, sizeof input->name_en);
    copy_column(result, 0, 4, input->slug, sizeof input->slug);
    copy_column(result, 0, 5, input->sku_base, sizeof input->sku_base);
    copy_column(result, 0, 6, input->short_description, sizeof input->short_description);
    copy_column(result, 0, 7, input->short_description_bn, sizeof input->short_description_bn);
    copy_column(result, 0, 8, input->short_description_en, sizeof input->short_description_en);
    copy_column(result, 0, 9, input->description_md, sizeof input->description_md);
    copy_column(result, 0, 10, input->description_bn, sizeof input->description_bn);
    copy_column(result, 0, 11, input->description_en, sizeof input->description_en);
    copy_column(result, 0, 12, input->size_bn, sizeof input->size_bn);
    copy_column(result, 0, 13, input->size_en, sizeof input->size_en);
    copy_column(result, 0, 14, input->pack_label, sizeof input->pack_label);
    copy_column(result, 0, 15, input->status, sizeof input->status);
    input->is_featured = cc_api_pg_bool(result, 0, 16);
    input->price = PQgetisnull(result, 0, 17) ? 0 : strtoll(PQgetvalue(result, 0, 17), NULL, 10);
    input->has_compare_at_price = !PQgetisnull(result, 0, 18);
    input->compare_at_price = input->has_compare_at_price
        ? strtoll(PQgetvalue(result, 0, 18), NULL, 10)
        : 0;
    input->has_cost_price = !PQgetisnull(result, 0, 19);
    input->cost_price = input->has_cost_price
        ? strtoll(PQgetvalue(result, 0, 19), NULL, 10)
        : 0;
    copy_column(result, 0, 20, input->badge, sizeof input->badge);
    copy_column(result, 0, 21, input->tone, sizeof input->tone);
    copy_column(result, 0, 22, input->kind, sizeof input->kind);
    copy_column(result, 0, 23, input->highlights, sizeof input->highlights);
    copy_column(result, 0, 24, input->seo_title, sizeof input->seo_title);
    copy_column(result, 0, 25, input->seo_description, sizeof input->seo_description);

    PQclear(result);
    return 0;
}

static int apply_highlights(
    struct mg_connection *conn,
    json_object *body,
    cc_admin_product_input *input
)
{
    json_object *highlights = NULL;
    const int kind = cc_api_json_field_object(body, "highlights", &highlights);

    if (kind == -1) {
        return cc_admin_send_validation(conn, "highlights must be an object.");
    }

    if (kind != 1) {
        return 0;
    }

    const char *rendered = json_object_to_json_string_ext(
        highlights,
        JSON_C_TO_STRING_PLAIN
    );

    if (rendered == NULL || strlen(rendered) >= sizeof input->highlights) {
        return cc_admin_send_validation(conn, "highlights is too large.");
    }

    (void)cc_strlcpy(input->highlights, rendered, sizeof input->highlights);
    return 0;
}

static int apply_product_body(
    struct mg_connection *conn,
    json_object *body,
    cc_admin_product_input *input,
    int creating
)
{
    int present = 0;

    if (read_optional_string(body, "name_bn", input->name_bn, sizeof input->name_bn, 0, 200, &present) != 0) {
        return cc_admin_send_validation(conn, "name_bn must be 0 to 200 characters.");
    }
    if (read_optional_string(body, "name_en", input->name_en, sizeof input->name_en, 0, 200, &present) != 0) {
        return cc_admin_send_validation(conn, "name_en must be 0 to 200 characters.");
    }
    if (read_optional_string(body, "slug", input->slug, sizeof input->slug, 1, 160, &present) != 0) {
        return cc_admin_send_validation(conn, "slug must be a lowercase hyphenated slug.");
    }
    if (read_optional_string(body, "sku_base", input->sku_base, sizeof input->sku_base, 0, 80, &present) != 0) {
        return cc_admin_send_validation(conn, "sku_base is too long.");
    }
    if (read_optional_string(body, "short_description_bn", input->short_description_bn, sizeof input->short_description_bn, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "short_description_bn is too long.");
    }
    if (read_optional_string(body, "short_description_en", input->short_description_en, sizeof input->short_description_en, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "short_description_en is too long.");
    }
    if (read_optional_string(body, "description_bn", input->description_bn, sizeof input->description_bn, 0, 4000, &present) != 0) {
        return cc_admin_send_validation(conn, "description_bn is too long.");
    }
    if (read_optional_string(body, "description_en", input->description_en, sizeof input->description_en, 0, 4000, &present) != 0) {
        return cc_admin_send_validation(conn, "description_en is too long.");
    }
    if (read_optional_string(body, "size_bn", input->size_bn, sizeof input->size_bn, 0, 120, &present) != 0) {
        return cc_admin_send_validation(conn, "size_bn is too long.");
    }
    if (read_optional_string(body, "size_en", input->size_en, sizeof input->size_en, 0, 120, &present) != 0) {
        return cc_admin_send_validation(conn, "size_en is too long.");
    }
    if (read_optional_string(body, "pack_label", input->pack_label, sizeof input->pack_label, 0, 120, &present) != 0) {
        return cc_admin_send_validation(conn, "pack_label is too long.");
    }
    if (read_optional_string(body, "badge", input->badge, sizeof input->badge, 0, 32, &present) != 0) {
        return cc_admin_send_validation(conn, "badge is too long.");
    }
    if (read_optional_string(body, "tone", input->tone, sizeof input->tone, 0, 32, &present) != 0) {
        return cc_admin_send_validation(conn, "tone is too long.");
    }
    if (read_optional_string(body, "kind", input->kind, sizeof input->kind, 0, 32, &present) != 0) {
        return cc_admin_send_validation(conn, "kind is too long.");
    }
    if (read_optional_string(body, "seo_title", input->seo_title, sizeof input->seo_title, 0, 200, &present) != 0) {
        return cc_admin_send_validation(conn, "seo_title is too long.");
    }
    if (read_optional_string(body, "seo_description", input->seo_description, sizeof input->seo_description, 0, 500, &present) != 0) {
        return cc_admin_send_validation(conn, "seo_description is too long.");
    }

    int status_present = 0;
    if (read_optional_string(body, "status", input->status, sizeof input->status, 1, 15, &status_present) != 0) {
        return cc_admin_send_validation(conn, "status must be draft, active or archived.");
    }
    if (status_present
        && strcmp(input->status, "draft") != 0
        && strcmp(input->status, "active") != 0
        && strcmp(input->status, "archived") != 0) {
        return cc_admin_send_validation(conn, "status must be draft, active or archived.");
    }

    int featured_present = 0;
    if (cc_admin_json_bool(body, "is_featured", &input->is_featured, &featured_present) != 0) {
        return cc_admin_send_validation(conn, "is_featured must be true or false.");
    }

    long long price = 0;
    int price_present = 0;
    if (cc_admin_json_int64(body, "price", 0, 1000000000000LL, &price, &price_present) != 0) {
        return cc_admin_send_validation(conn, "price must be a positive integer in paisa.");
    }
    if (price_present) {
        input->price = price;
    } else if (creating) {
        return cc_admin_send_validation(conn, "price is required.");
    }

    long long compare = 0;
    int compare_state = 0;
    if (json_nullable_int64(body, "compare_at_price", 0, 1000000000000LL, &compare, &compare_state) != 0) {
        return cc_admin_send_validation(conn, "compare_at_price is invalid.");
    }
    if (compare_state == 1) {
        input->compare_at_price = compare;
        input->has_compare_at_price = 1;
    } else if (compare_state == 2) {
        input->has_compare_at_price = 0;
        input->compare_at_price = 0;
    }

    long long cost = 0;
    int cost_state = 0;
    if (json_nullable_int64(body, "cost_price", 0, 1000000000000LL, &cost, &cost_state) != 0) {
        return cc_admin_send_validation(conn, "cost_price is invalid.");
    }
    if (cost_state == 1) {
        input->cost_price = cost;
        input->has_cost_price = 1;
    } else if (cost_state == 2) {
        input->has_cost_price = 0;
        input->cost_price = 0;
    }

    if (apply_highlights(conn, body, input) != 0) {
        return 400;
    }

    if (!input->seo_title[0] && input->name_en[0]) {
        (void)cc_strlcpy(input->seo_title, input->name_en, sizeof input->seo_title);
    }

    return 0;
}

static int resolve_category(
    struct mg_connection *conn,
    cc_db *db,
    json_object *body,
    cc_admin_product_input *input
)
{
    char category_slug[161];
    int slug_present = 0;

    if (cc_admin_json_string(body, "category_slug", category_slug, sizeof category_slug, &slug_present) != 0) {
        return cc_admin_send_validation(conn, "category_slug is invalid.");
    }

    char category_id[40];
    int id_present = 0;

    if (cc_admin_json_string(body, "category_id", category_id, sizeof category_id, &id_present) != 0) {
        return cc_admin_send_validation(conn, "category_id is invalid.");
    }

    if (!slug_present && !id_present) {
        if (!cc_validate_uuid(input->category_id)) {
            return cc_admin_send_validation(conn, "category_id or category_slug is required.");
        }
        return 0;
    }

    PGresult *result = NULL;

    if (slug_present) {
        cc_trim_whitespace(category_slug);

        if (!cc_validate_slug(category_slug)) {
            return cc_admin_send_validation(conn, "category_slug is invalid.");
        }

        const char *params[1] = { category_slug };
        result = cc_db_exec(
            db,
            "SELECT id::text FROM categories WHERE slug = $1 AND is_active",
            1,
            params
        );
    } else {
        cc_trim_whitespace(category_id);

        if (!cc_validate_uuid(category_id)) {
            return cc_admin_send_validation(conn, "category_id is invalid.");
        }

        const char *params[1] = { category_id };
        result = cc_db_exec(
            db,
            "SELECT id::text FROM categories WHERE id = $1::uuid AND is_active",
            1,
            params
        );
    }

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin category", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_admin_send_validation(conn, "The category was not found.");
    }

    (void)cc_strlcpy(input->category_id, PQgetvalue(result, 0, 0), sizeof input->category_id);
    PQclear(result);
    return 0;
}

static int validate_product_input(
    struct mg_connection *conn,
    cc_admin_product_input *input
)
{
    if (!input->name_en[0] && !input->name_bn[0]) {
        return cc_admin_send_validation(conn, "A product name is required.");
    }

    if (!input->name_en[0]) {
        (void)cc_strlcpy(input->name_en, input->name_bn, sizeof input->name_en);
    }
    if (!input->name_bn[0]) {
        (void)cc_strlcpy(input->name_bn, input->name_en, sizeof input->name_bn);
    }

    (void)cc_strlcpy(input->name, input->name_en, sizeof input->name);

    if (!input->slug[0] || !cc_validate_slug(input->slug)) {
        return cc_admin_send_validation(conn, "slug must be a lowercase hyphenated slug.");
    }

    if (input->price < 0 || (input->has_compare_at_price && input->compare_at_price < input->price)) {
        return cc_admin_send_validation(conn, "compare_at_price must be at least price.");
    }

    if (strcmp(input->status, "draft") != 0
        && strcmp(input->status, "active") != 0
        && strcmp(input->status, "archived") != 0) {
        return cc_admin_send_validation(conn, "status must be draft, active or archived.");
    }

    if (!input->short_description[0]) {
        (void)cc_strlcpy(
            input->short_description,
            input->short_description_en[0]
                ? input->short_description_en
                : input->short_description_bn,
            sizeof input->short_description
        );
    }
    if (!input->description_md[0]) {
        (void)cc_strlcpy(
            input->description_md,
            input->description_en[0] ? input->description_en : input->description_bn,
            sizeof input->description_md
        );
    }
    if (!input->seo_title[0]) {
        (void)cc_strlcpy(input->seo_title, input->name_en, sizeof input->seo_title);
    }
    if (!input->highlights[0]) {
        (void)cc_strlcpy(input->highlights, "{}", sizeof input->highlights);
    }

    return 0;
}

static json_object *build_product_detail(cc_db *db, const char *product_id, int *found, PGresult **out_error)
{
    *found = 0;

    const char *params[1] = { product_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT p.id::text, p.category_id::text, c.slug, "
        "COALESCE(NULLIF(c.name_en, ''), c.name), "
        "COALESCE(NULLIF(p.name_bn, ''), p.name), "
        "COALESCE(NULLIF(p.name_en, ''), p.name), p.slug, COALESCE(p.sku_base, ''), "
        "COALESCE(p.short_description_bn, ''), COALESCE(p.short_description_en, ''), "
        "COALESCE(p.description_bn, ''), COALESCE(p.description_en, ''), "
        "COALESCE(p.size_bn, ''), COALESCE(p.size_en, ''), COALESCE(p.pack_label, ''), "
        "p.status, p.is_featured, p.price, p.compare_at_price, p.cost_price, "
        "COALESCE(p.badge, ''), COALESCE(p.tone, ''), COALESCE(p.kind, ''), "
        "p.highlights::text, COALESCE(p.seo_title, ''), COALESCE(p.seo_description, ''), "
        "to_char(p.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(p.updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "COALESCE(("
        " SELECT SUM(b.qty_remaining) FROM product_variants v "
        " JOIN inventory_batches b ON b.variant_id = v.id "
        " WHERE v.product_id = p.id AND v.is_active "
        " AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint, "
        "COALESCE(("
        " SELECT pi.url FROM product_images pi WHERE pi.product_id = p.id "
        " ORDER BY pi.is_primary DESC, pi.sort_order, pi.id LIMIT 1"
        "), '') "
        "FROM products p JOIN categories c ON c.id = p.category_id "
        "WHERE p.id = $1::uuid AND p.deleted_at IS NULL",
        1,
        params
    );

    if (result == NULL) {
        return NULL;
    }

    if (!cc_db_result_ok(result)) {
        if (out_error != NULL) {
            *out_error = result;
        } else {
            PQclear(result);
        }
        return NULL;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return NULL;
    }

    *found = 1;

    json_object *product = json_object_new_object();

    if (product == NULL) {
        PQclear(result);
        return NULL;
    }

    cc_api_add_pg_string(product, "id", result, 0, 0);
    cc_api_add_pg_string(product, "category_id", result, 0, 1);
    cc_api_add_pg_string(product, "category_slug", result, 0, 2);
    cc_api_add_pg_string(product, "category_name", result, 0, 3);

    json_object *name = json_object_new_object();
    if (name != NULL) {
        json_object_object_add(name, "bn", cc_api_pg_string(result, 0, 4));
        json_object_object_add(name, "en", cc_api_pg_string(result, 0, 5));
        json_object_object_add(product, "name", name);
    }

    cc_api_add_pg_string(product, "slug", result, 0, 6);
    cc_api_add_pg_string(product, "sku_base", result, 0, 7);

    json_object *short_description = json_object_new_object();
    if (short_description != NULL) {
        json_object_object_add(short_description, "bn", cc_api_pg_string(result, 0, 8));
        json_object_object_add(short_description, "en", cc_api_pg_string(result, 0, 9));
        json_object_object_add(product, "short_description", short_description);
    }

    json_object *description = json_object_new_object();
    if (description != NULL) {
        json_object_object_add(description, "bn", cc_api_pg_string(result, 0, 10));
        json_object_object_add(description, "en", cc_api_pg_string(result, 0, 11));
        json_object_object_add(product, "description", description);
    }

    json_object *size = json_object_new_object();
    if (size != NULL) {
        json_object_object_add(size, "bn", cc_api_pg_string(result, 0, 12));
        json_object_object_add(size, "en", cc_api_pg_string(result, 0, 13));
        json_object_object_add(product, "size", size);
    }

    cc_api_add_pg_string(product, "pack_label", result, 0, 14);
    cc_api_add_pg_string(product, "status", result, 0, 15);
    cc_api_add_pg_bool(product, "is_featured", result, 0, 16);
    cc_api_add_pg_int64(product, "price", result, 0, 17);
    cc_api_add_pg_int64(product, "compare_at_price", result, 0, 18);
    cc_api_add_pg_int64(product, "cost_price", result, 0, 19);
    cc_api_add_pg_string(product, "badge", result, 0, 20);
    cc_api_add_pg_string(product, "tone", result, 0, 21);
    cc_api_add_pg_string(product, "kind", result, 0, 22);
    json_object_object_add(product, "highlights", cc_api_parse_jsonb(result, 0, 23));
    cc_api_add_pg_string(product, "seo_title", result, 0, 24);
    cc_api_add_pg_string(product, "seo_description", result, 0, 25);
    cc_api_add_pg_string(product, "created_at", result, 0, 26);
    cc_api_add_pg_string(product, "updated_at", result, 0, 27);
    cc_api_add_pg_int64(product, "stock_available", result, 0, 28);
    cc_api_add_pg_string(product, "image_url", result, 0, 29);

    PQclear(result);

    PGresult *variant_result = cc_db_exec(
        db,
        "SELECT v.id::text, v.name, v.sku, v.price, v.compare_at_price, v.weight_g, "
        "v.is_active, v.attributes::text, "
        "COALESCE(("
        " SELECT SUM(b.qty_remaining) FROM inventory_batches b "
        " WHERE b.variant_id = v.id "
        " AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint "
        "FROM product_variants v WHERE v.product_id = $1::uuid "
        "ORDER BY v.is_active DESC, v.price, v.id",
        1,
        params
    );

    if (variant_result == NULL || !cc_db_result_ok(variant_result)) {
        if (variant_result != NULL) {
            if (out_error != NULL) {
                *out_error = variant_result;
            } else {
                PQclear(variant_result);
            }
        }
        json_object_put(product);
        return NULL;
    }

    json_object *variants = json_object_new_array();

    if (variants == NULL) {
        PQclear(variant_result);
        json_object_put(product);
        return NULL;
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
        cc_api_add_pg_bool(variant, "is_active", variant_result, row, 6);
        json_object_object_add(variant, "attributes", cc_api_parse_jsonb(variant_result, row, 7));
        cc_api_add_pg_int64(variant, "stock_available", variant_result, row, 8);
        json_object_array_add(variants, variant);
    }

    PQclear(variant_result);
    json_object_object_add(product, "variants", variants);

    PGresult *batch_result = cc_db_exec(
        db,
        "SELECT b.id::text, b.variant_id::text, b.batch_no, "
        "to_char(b.mfg_date, 'YYYY-MM-DD'), to_char(b.expiry_date, 'YYYY-MM-DD'), "
        "b.qty_received, b.qty_remaining, b.cost_price "
        "FROM inventory_batches b JOIN product_variants v ON v.id = b.variant_id "
        "WHERE v.product_id = $1::uuid "
        "ORDER BY b.expiry_date NULLS LAST, b.batch_no, b.id",
        1,
        params
    );

    if (batch_result == NULL || !cc_db_result_ok(batch_result)) {
        if (batch_result != NULL) {
            if (out_error != NULL) {
                *out_error = batch_result;
            } else {
                PQclear(batch_result);
            }
        }
        json_object_put(product);
        return NULL;
    }

    json_object *batches = json_object_new_array();

    if (batches == NULL) {
        PQclear(batch_result);
        json_object_put(product);
        return NULL;
    }

    for (int row = 0; row < PQntuples(batch_result); ++row) {
        json_object *batch = json_object_new_object();

        if (batch == NULL) {
            continue;
        }

        cc_api_add_pg_string(batch, "id", batch_result, row, 0);
        cc_api_add_pg_string(batch, "variant_id", batch_result, row, 1);
        cc_api_add_pg_string(batch, "batch_no", batch_result, row, 2);
        cc_api_add_pg_string(batch, "mfg_date", batch_result, row, 3);
        cc_api_add_pg_string(batch, "expiry_date", batch_result, row, 4);
        cc_api_add_pg_int64(batch, "qty_received", batch_result, row, 5);
        cc_api_add_pg_int64(batch, "qty_remaining", batch_result, row, 6);
        cc_api_add_pg_int64(batch, "cost_price", batch_result, row, 7);
        json_object_array_add(batches, batch);
    }

    PQclear(batch_result);
    json_object_object_add(product, "batches", batches);

    PGresult *image_result = cc_db_exec(
        db,
        "SELECT id::text, url, cloudinary_public_id, alt_text, sort_order, is_primary "
        "FROM product_images WHERE product_id = $1::uuid "
        "ORDER BY is_primary DESC, sort_order, id",
        1,
        params
    );

    json_object *images = json_object_new_array();

    if (images != NULL && image_result != NULL && cc_db_result_ok(image_result)) {
        for (int row = 0; row < PQntuples(image_result); ++row) {
            json_object *image = json_object_new_object();

            if (image == NULL) {
                continue;
            }

            cc_api_add_pg_string(image, "id", image_result, row, 0);
            cc_api_add_pg_string(image, "url", image_result, row, 1);
            cc_api_add_pg_string(image, "public_id", image_result, row, 2);
            cc_api_add_pg_string(image, "alt_text", image_result, row, 3);
            cc_api_add_pg_int64(image, "sort_order", image_result, row, 4);
            cc_api_add_pg_bool(image, "is_primary", image_result, row, 5);
            json_object_array_add(images, image);
        }
    }

    if (image_result != NULL) {
        PQclear(image_result);
    }

    if (images != NULL) {
        json_object_object_add(product, "images", images);
    }

    return product;
}

static int send_product_detail(
    struct mg_connection *conn,
    cc_db *db,
    const char *product_id,
    int status
)
{
    int found = 0;
    PGresult *error_result = NULL;
    json_object *product = build_product_detail(db, product_id, &found, &error_result);

    if (error_result != NULL) {
        const int sent = cc_api_send_db_error(conn, "admin product detail", error_result, db);
        PQclear(error_result);
        return sent;
    }

    if (product == NULL || !found) {
        return send_product_not_found(conn);
    }

    return cc_admin_send_json_key(conn, status, "product", product);
}

static int product_sql_params(
    const cc_admin_product_input *input,
    char *price_text,
    size_t price_text_size,
    char *compare_text,
    size_t compare_text_size,
    char *cost_text,
    size_t cost_text_size,
    const char *params[26]
)
{
    (void)snprintf(price_text, price_text_size, "%lld", input->price);
    (void)snprintf(compare_text, compare_text_size, "%lld", input->compare_at_price);
    (void)snprintf(cost_text, cost_text_size, "%lld", input->cost_price);

    params[0] = input->category_id;
    params[1] = input->name;
    params[2] = input->name_bn;
    params[3] = input->name_en;
    params[4] = input->slug;
    params[5] = input->sku_base[0] ? input->sku_base : NULL;
    params[6] = input->short_description;
    params[7] = input->short_description_bn;
    params[8] = input->short_description_en;
    params[9] = input->description_md;
    params[10] = input->description_bn;
    params[11] = input->description_en;
    params[12] = input->size_bn[0] ? input->size_bn : NULL;
    params[13] = input->size_en[0] ? input->size_en : NULL;
    params[14] = input->pack_label[0] ? input->pack_label : NULL;
    params[15] = input->status;
    params[16] = input->is_featured ? "true" : "false";
    params[17] = price_text;
    params[18] = input->has_compare_at_price ? compare_text : NULL;
    params[19] = input->has_cost_price ? cost_text : NULL;
    params[20] = input->badge[0] ? input->badge : NULL;
    params[21] = input->tone[0] ? input->tone : NULL;
    params[22] = input->kind[0] ? input->kind : NULL;
    params[23] = input->highlights;
    params[24] = input->seo_title[0] ? input->seo_title : NULL;
    params[25] = input->seo_description[0] ? input->seo_description : NULL;

    return 0;
}

static int product_db_error(
    struct mg_connection *conn,
    PGresult *result,
    cc_db *db,
    int creating
)
{
    const char *state = cc_db_sqlstate(result);

    if (state != NULL && strcmp(state, "23505") == 0) {
        const char *constraint = cc_db_constraint(result);

        if (constraint != NULL && strstr(constraint, "slug") != NULL) {
            PQclear(result);
            return cc_http_send_error(
                conn,
                409,
                "PRODUCT_EXISTS",
                "A product with this slug already exists."
            );
        }

        PQclear(result);
        return cc_http_send_error(
            conn,
            409,
            "PRODUCT_CONFLICT",
            creating
                ? "The product or variant conflicts with existing data."
                : "The product update conflicts with existing data."
        );
    }

    if (state != NULL && (strcmp(state, "23514") == 0 || strcmp(state, "22P02") == 0
                          || strcmp(state, "22007") == 0 || strcmp(state, "22008") == 0)) {
        PQclear(result);
        return cc_admin_send_validation(conn, "The product values are invalid.");
    }

    const int sent = cc_api_send_db_error(conn, "admin product save", result, db);
    PQclear(result);
    return sent;
}

static int insert_initial_variant(
    struct mg_connection *conn,
    cc_db *db,
    const char *product_id,
    json_object *body,
    const cc_admin_product_input *input,
    const cc_auth_context *context
)
{
    char variant_name[121];
    char variant_sku[81];
    int name_present = 0;
    int sku_present = 0;

    if (cc_admin_json_string(body, "variant_name", variant_name, sizeof variant_name, &name_present) != 0
        || (name_present
            && cc_admin_copy_trimmed(variant_name, variant_name, sizeof variant_name, 1, 120) != 0)) {
        return cc_admin_send_validation(conn, "variant_name must be 1 to 120 characters.");
    }

    if (cc_admin_json_string(body, "variant_sku", variant_sku, sizeof variant_sku, &sku_present) != 0
        || (sku_present
            && cc_admin_copy_trimmed(variant_sku, variant_sku, sizeof variant_sku, 1, 64) != 0)) {
        return cc_admin_send_validation(conn, "variant_sku must be 1 to 64 characters.");
    }

    if (!name_present) {
        (void)cc_strlcpy(variant_name, "Default", sizeof variant_name);
    }

    if (!sku_present) {
        return cc_admin_send_validation(conn, "variant_sku is required.");
    }

    long long variant_price = input->price;
    long long variant_compare = input->compare_at_price;
    int variant_has_compare = input->has_compare_at_price;
    int has_variant_price = 0;
    if (cc_admin_json_int64(body, "variant_price", 0, 1000000000000LL, &variant_price, &has_variant_price) != 0) {
        return cc_admin_send_validation(conn, "variant_price is invalid.");
    }

    long long parsed_compare = 0;
    int compare_state = 0;
    if (json_nullable_int64(body, "variant_compare_at_price", 0, 1000000000000LL, &parsed_compare, &compare_state) != 0) {
        return cc_admin_send_validation(conn, "variant_compare_at_price is invalid.");
    }
    if (compare_state == 1) {
        variant_compare = parsed_compare;
        variant_has_compare = 1;
    } else if (compare_state == 2) {
        variant_has_compare = 0;
    }

    if (variant_has_compare && variant_compare < variant_price) {
        return cc_admin_send_validation(conn, "Variant compare price must be at least the variant price.");
    }

    long long weight = 0;
    int has_weight = 0;
    if (cc_admin_json_int64(body, "variant_weight_g", 0, 100000000, &weight, &has_weight) != 0) {
        return cc_admin_send_validation(conn, "variant_weight_g is invalid.");
    }

    char price_text[32];
    char compare_text[32];
    char weight_text[32];
    (void)snprintf(price_text, sizeof price_text, "%lld", variant_price);
    (void)snprintf(compare_text, sizeof compare_text, "%lld", variant_compare);
    (void)snprintf(weight_text, sizeof weight_text, "%lld", weight);

    const char *params[6] = {
        product_id,
        variant_name,
        variant_sku,
        price_text,
        variant_has_compare ? compare_text : NULL,
        has_weight ? weight_text : NULL
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO product_variants (product_id, name, sku, price, compare_at_price, weight_g) "
        "VALUES ($1::uuid, $2, $3, $4::bigint, $5::bigint, $6::int) RETURNING id::text",
        6,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return product_db_error(conn, result, db, 1);
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the variant.");
    }

    char variant_id[40];
    (void)cc_strlcpy(variant_id, PQgetvalue(result, 0, 0), sizeof variant_id);
    PQclear(result);

    long long stock_quantity = 0;
    int stock_present = 0;
    if (cc_admin_json_int64(body, "stock_quantity", 0, 100000000, &stock_quantity, &stock_present) != 0) {
        return cc_admin_send_validation(conn, "stock_quantity is invalid.");
    }

    if (stock_present && stock_quantity > 0) {
        char batch_no[81];
        int batch_present = 0;
        (void)cc_admin_json_string(body, "batch_no", batch_no, sizeof batch_no, &batch_present);

        if (!batch_present || !batch_no[0]) {
            (void)snprintf(batch_no, sizeof batch_no, "INIT-%.60s", variant_sku);
        }

        char expiry[32];
        char mfg[32];
        int expiry_present = 0;
        int mfg_present = 0;
        (void)cc_admin_json_string(body, "expiry_date", expiry, sizeof expiry, &expiry_present);
        (void)cc_admin_json_string(body, "mfg_date", mfg, sizeof mfg, &mfg_present);

        if ((expiry_present && expiry[0] && !looks_like_date(expiry))
            || (mfg_present && mfg[0] && !looks_like_date(mfg))) {
            return cc_admin_send_validation(conn, "Use YYYY-MM-DD for batch dates.");
        }

        char quantity_text[32];
        (void)snprintf(quantity_text, sizeof quantity_text, "%lld", stock_quantity);
        const char *batch_params[5] = {
            variant_id,
            batch_no,
            quantity_text,
            expiry_present && expiry[0] ? expiry : NULL,
            mfg_present && mfg[0] ? mfg : NULL
        };

        PGresult *batch_result = cc_db_exec(
            db,
            "INSERT INTO inventory_batches "
            "(variant_id, batch_no, qty_received, qty_remaining, expiry_date, mfg_date) "
            "VALUES ($1::uuid, $2, $3::int, $3::int, $4::date, $5::date) RETURNING id::text",
            5,
            batch_params
        );

        if (batch_result == NULL) {
            return cc_admin_send_db_unavailable(conn);
        }

        if (!cc_db_result_ok(batch_result)) {
            return product_db_error(conn, batch_result, db, 1);
        }

        char batch_id[40];
        (void)cc_strlcpy(batch_id, PQgetvalue(batch_result, 0, 0), sizeof batch_id);
        PQclear(batch_result);

        const char *movement_params[5] = {
            variant_id,
            batch_id,
            quantity_text,
            "Initial stock",
            context->user_id
        };
        PGresult *movement_result = cc_db_exec(
            db,
            "INSERT INTO inventory_movements "
            "(variant_id, batch_id, type, quantity, reference_type, reason, actor_id) "
            "VALUES ($1::uuid, $2::uuid, 'receive', $3::int, 'admin', $4, $5::uuid)",
            5,
            movement_params
        );

        if (movement_result == NULL || !cc_db_result_ok(movement_result)) {
            if (movement_result != NULL) {
                PQclear(movement_result);
            }
            return cc_admin_send_db_unavailable(conn);
        }

        PQclear(movement_result);
    }

    return 0;
}

static int handle_product_create(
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

    cc_admin_product_input input;
    memset(&input, 0, sizeof input);
    (void)cc_strlcpy(input.status, "draft", sizeof input.status);
    (void)cc_strlcpy(input.highlights, "{}", sizeof input.highlights);

    const int category_status = resolve_category(conn, db, body, &input);

    if (category_status != 0) {
        json_object_put(body);
        return category_status;
    }

    int apply_status = apply_product_body(conn, body, &input, 1);

    if (apply_status != 0) {
        json_object_put(body);
        return apply_status == 400 ? 400 : apply_status;
    }

    apply_status = validate_product_input(conn, &input);

    if (apply_status != 0) {
        json_object_put(body);
        return apply_status;
    }

    char price_text[32];
    char compare_text[32];
    char cost_text[32];
    const char *params[26];
    (void)product_sql_params(
        &input,
        price_text,
        sizeof price_text,
        compare_text,
        sizeof compare_text,
        cost_text,
        sizeof cost_text,
        params
    );

    if (cc_admin_transaction_begin(db) != 0) {
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO products "
        "(category_id, name, name_bn, name_en, slug, sku_base, short_description, "
        "short_description_bn, short_description_en, description_md, description_bn, "
        "description_en, size_bn, size_en, pack_label, status, is_featured, price, "
        "compare_at_price, cost_price, badge, tone, kind, highlights, seo_title, "
        "seo_description) "
        "VALUES ($1::uuid, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, "
        "$14, $15, $16, $17::boolean, $18::bigint, $19::bigint, $20::bigint, $21, "
        "$22, $23, $24::jsonb, $25, $26) RETURNING id::text",
        26,
        params
    );

    if (result == NULL) {
        cc_admin_transaction_rollback(db);
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = product_db_error(conn, result, db, 1);
        cc_admin_transaction_rollback(db);
        json_object_put(body);
        return sent;
    }

    char product_id[40];
    (void)cc_strlcpy(product_id, PQgetvalue(result, 0, 0), sizeof product_id);
    PQclear(result);

    const int variant_status = insert_initial_variant(
        conn,
        db,
        product_id,
        body,
        &input,
        context
    );

    json_object_put(body);

    if (variant_status != 0) {
        cc_admin_transaction_rollback(db);
        return variant_status;
    }

    if (cc_admin_transaction_commit(db) != 0) {
        cc_admin_transaction_rollback(db);
        return cc_admin_send_db_unavailable(conn);
    }

    cc_admin_audit(db, context->user_id, "product.create", "product", product_id, NULL, NULL);
    return send_product_detail(conn, db, product_id, 201);
}

static int handle_product_full_update(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *product_id
)
{
    if (!cc_validate_uuid(product_id)) {
        return send_product_not_found(conn);
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    cc_admin_product_input input;
    PGresult *load_error = NULL;
    const int load_status = load_product_input(db, product_id, &input, &load_error);

    if (load_error != NULL) {
        const int sent = cc_api_send_db_error(conn, "admin product load", load_error, db);
        PQclear(load_error);
        json_object_put(body);
        return sent;
    }

    if (load_status != 0) {
        json_object_put(body);
        return load_status == 1 ? send_product_not_found(conn) : cc_admin_send_db_unavailable(conn);
    }

    const int category_status = resolve_category(conn, db, body, &input);

    if (category_status != 0) {
        json_object_put(body);
        return category_status;
    }

    int apply_status = apply_product_body(conn, body, &input, 0);

    if (apply_status != 0) {
        json_object_put(body);
        return apply_status == 400 ? 400 : apply_status;
    }

    apply_status = validate_product_input(conn, &input);

    if (apply_status != 0) {
        json_object_put(body);
        return apply_status;
    }

    char price_text[32];
    char compare_text[32];
    char cost_text[32];
    const char *params[27];
    params[0] = product_id;
    const char *fields[26];
    (void)product_sql_params(
        &input,
        price_text,
        sizeof price_text,
        compare_text,
        sizeof compare_text,
        cost_text,
        sizeof cost_text,
        fields
    );
    for (int index = 0; index < 26; ++index) {
        params[index + 1] = fields[index];
    }

    PGresult *result = cc_db_exec(
        db,
        "UPDATE products SET category_id = $2::uuid, name = $3, name_bn = $4, "
        "name_en = $5, slug = $6, sku_base = $7, short_description = $8, "
        "short_description_bn = $9, short_description_en = $10, description_md = $11, "
        "description_bn = $12, description_en = $13, size_bn = $14, size_en = $15, "
        "pack_label = $16, status = $17, is_featured = $18::boolean, price = $19::bigint, "
        "compare_at_price = $20::bigint, cost_price = $21::bigint, badge = $22, "
        "tone = $23, kind = $24, highlights = $25::jsonb, seo_title = $26, "
        "seo_description = $27, updated_at = now() "
        "WHERE id = $1::uuid AND deleted_at IS NULL RETURNING id::text",
        27,
        params
    );

    if (result == NULL) {
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = product_db_error(conn, result, db, 0);
        json_object_put(body);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        json_object_put(body);
        return send_product_not_found(conn);
    }

    PQclear(result);

    const char *variant_count_params[1] = { product_id };
    PGresult *variant_count = cc_db_exec(
        db,
        "SELECT count(*)::bigint FROM product_variants "
        "WHERE product_id = $1::uuid AND is_active",
        1,
        variant_count_params
    );

    if (variant_count != NULL && cc_db_result_ok(variant_count)
        && PQntuples(variant_count) == 1
        && strtoll(PQgetvalue(variant_count, 0, 0), NULL, 10) == 1) {
        const char *variant_params[4] = {
            product_id,
            price_text,
            input.has_compare_at_price ? compare_text : NULL,
            price_text
        };
        PGresult *variant_update = cc_db_exec(
            db,
            "UPDATE product_variants SET price = $2::bigint, "
            "compare_at_price = $3::bigint, updated_at = now() "
            "WHERE product_id = $1::uuid AND is_active",
            3,
            variant_params
        );

        if (variant_update != NULL) {
            PQclear(variant_update);
        }
    }

    if (variant_count != NULL) {
        PQclear(variant_count);
    }

    json_object_put(body);
    cc_admin_audit(db, context->user_id, "product.update", "product", product_id, NULL, NULL);
    return send_product_detail(conn, db, product_id, 200);
}

static int handle_product_delete(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *product_id
)
{
    if (!cc_validate_uuid(product_id)) {
        return send_product_not_found(conn);
    }

    const char *params[1] = { product_id };
    PGresult *result = cc_db_exec(
        db,
        "UPDATE products SET status = 'archived', deleted_at = now(), "
        "is_featured = false, updated_at = now() "
        "WHERE id = $1::uuid AND deleted_at IS NULL RETURNING id::text",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin product delete", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_product_not_found(conn);
    }

    PQclear(result);

    PGresult *variant_result = cc_db_exec(
        db,
        "UPDATE product_variants SET is_active = false, updated_at = now() "
        "WHERE product_id = $1::uuid",
        1,
        params
    );

    if (variant_result != NULL) {
        PQclear(variant_result);
    }

    cc_admin_audit(db, context->user_id, "product.archive", "product", product_id, NULL, NULL);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int handle_variant_create(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *product_id
)
{
    if (!cc_validate_uuid(product_id)) {
        return send_product_not_found(conn);
    }

    const char *exists_params[1] = { product_id };
    PGresult *exists_result = cc_db_exec(
        db,
        "SELECT 1 FROM products WHERE id = $1::uuid AND deleted_at IS NULL",
        1,
        exists_params
    );

    if (exists_result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(exists_result)) {
        const int sent = cc_api_send_db_error(conn, "admin variant product", exists_result, db);
        PQclear(exists_result);
        return sent;
    }

    if (PQntuples(exists_result) != 1) {
        PQclear(exists_result);
        return send_product_not_found(conn);
    }

    PQclear(exists_result);

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    char name[121];
    char sku[81];
    int name_present = 0;
    int sku_present = 0;

    if (cc_admin_json_string(body, "name", name, sizeof name, &name_present) != 0
        || !name_present
        || cc_admin_copy_trimmed(name, name, sizeof name, 1, 120) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "name must be 1 to 120 characters.");
    }

    if (cc_admin_json_string(body, "sku", sku, sizeof sku, &sku_present) != 0
        || !sku_present
        || cc_admin_copy_trimmed(sku, sku, sizeof sku, 1, 64) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "sku must be 1 to 64 characters.");
    }

    long long price = 0;
    int price_present = 0;
    if (cc_admin_json_int64(body, "price", 0, 1000000000000LL, &price, &price_present) != 0
        || !price_present) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "price is required.");
    }

    long long compare = 0;
    int compare_state = 0;
    if (json_nullable_int64(body, "compare_at_price", 0, 1000000000000LL, &compare, &compare_state) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "compare_at_price is invalid.");
    }

    long long weight = 0;
    int weight_state = 0;
    if (json_nullable_int64(body, "weight_g", 0, 100000000, &weight, &weight_state) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "weight_g is invalid.");
    }

    int is_active = 1;
    int active_present = 0;
    if (cc_admin_json_bool(body, "is_active", &is_active, &active_present) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "is_active must be true or false.");
    }

    if (compare_state == 1 && compare < price) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "compare_at_price must be at least price.");
    }

    char price_text[32];
    char compare_text[32];
    char weight_text[32];
    (void)snprintf(price_text, sizeof price_text, "%lld", price);
    (void)snprintf(compare_text, sizeof compare_text, "%lld", compare);
    (void)snprintf(weight_text, sizeof weight_text, "%lld", weight);

    const char *params[7] = {
        product_id,
        name,
        sku,
        price_text,
        compare_state == 1 ? compare_text : NULL,
        weight_state == 1 ? weight_text : NULL,
        is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO product_variants "
        "(product_id, name, sku, price, compare_at_price, weight_g, is_active) "
        "VALUES ($1::uuid, $2, $3, $4::bigint, $5::bigint, $6::int, $7::boolean) "
        "RETURNING id::text, name, sku, price, compare_at_price, weight_g, is_active",
        7,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return product_db_error(conn, result, db, 1);
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the variant.");
    }

    json_object *variant = json_object_new_object();

    if (variant == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the variant.");
    }

    cc_api_add_pg_string(variant, "id", result, 0, 0);
    cc_api_add_pg_string(variant, "name", result, 0, 1);
    cc_api_add_pg_string(variant, "sku", result, 0, 2);
    cc_api_add_pg_int64(variant, "price", result, 0, 3);
    cc_api_add_pg_int64(variant, "compare_at_price", result, 0, 4);
    cc_api_add_pg_int64(variant, "weight_g", result, 0, 5);
    cc_api_add_pg_bool(variant, "is_active", result, 0, 6);

    PQclear(result);
    cc_admin_audit(db, context->user_id, "variant.create", "variant", product_id, NULL, NULL);
    return cc_admin_send_json_key(conn, 201, "variant", variant);
}

static int handle_variant_update(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *variant_id
)
{
    if (!cc_validate_uuid(variant_id)) {
        return send_variant_not_found(conn);
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    char name[121];
    char sku[81];
    int name_present = 0;
    int sku_present = 0;
    char price_text[32];
    char compare_text[32];
    char weight_text[32];
    int price_present = 0;
    int compare_state = 0;
    int weight_state = 0;
    long long price = 0;
    long long compare = 0;
    long long weight = 0;
    int active_present = 0;
    int is_active = 1;

    if (cc_admin_json_string(body, "name", name, sizeof name, &name_present) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "name is invalid.");
    }
    if (name_present && cc_admin_copy_trimmed(name, name, sizeof name, 1, 120) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "name must be 1 to 120 characters.");
    }

    if (cc_admin_json_string(body, "sku", sku, sizeof sku, &sku_present) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "sku is invalid.");
    }
    if (sku_present && cc_admin_copy_trimmed(sku, sku, sizeof sku, 1, 64) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "sku must be 1 to 64 characters.");
    }

    if (cc_admin_json_int64(body, "price", 0, 1000000000000LL, &price, &price_present) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "price is invalid.");
    }
    if (json_nullable_int64(body, "compare_at_price", 0, 1000000000000LL, &compare, &compare_state) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "compare_at_price is invalid.");
    }
    if (json_nullable_int64(body, "weight_g", 0, 100000000, &weight, &weight_state) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "weight_g is invalid.");
    }
    if (cc_admin_json_bool(body, "is_active", &is_active, &active_present) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "is_active must be true or false.");
    }

    if (price_present && compare_state == 1 && compare < price) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "compare_at_price must be at least price.");
    }

    (void)snprintf(price_text, sizeof price_text, "%lld", price);
    (void)snprintf(compare_text, sizeof compare_text, "%lld", compare);
    (void)snprintf(weight_text, sizeof weight_text, "%lld", weight);

    const int compare_clear = compare_state == 2;
    const int weight_clear = weight_state == 2;

    const char *params[15] = {
        variant_id,
        name_present ? "true" : "false",
        name_present ? name : NULL,
        sku_present ? "true" : "false",
        sku_present ? sku : NULL,
        price_present ? "true" : "false",
        price_text,
        compare_state == 1 ? "true" : "false",
        compare_text,
        compare_clear ? "true" : "false",
        weight_state == 1 ? "true" : "false",
        weight_text,
        weight_clear ? "true" : "false",
        active_present ? "true" : "false",
        is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE product_variants SET "
        "name = CASE WHEN $2::boolean THEN $3 ELSE name END, "
        "sku = CASE WHEN $4::boolean THEN $5 ELSE sku END, "
        "price = CASE WHEN $6::boolean THEN $7::bigint ELSE price END, "
        "compare_at_price = CASE WHEN $8::boolean THEN $9::bigint "
        "WHEN $10::boolean THEN NULL ELSE compare_at_price END, "
        "weight_g = CASE WHEN $11::boolean THEN $12::int "
        "WHEN $13::boolean THEN NULL ELSE weight_g END, "
        "is_active = CASE WHEN $14::boolean THEN $15::boolean ELSE is_active END, "
        "updated_at = now() "
        "WHERE id = $1::uuid RETURNING id::text, name, sku, price, compare_at_price, "
        "weight_g, is_active",
        15,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        return product_db_error(conn, result, db, 0);
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_variant_not_found(conn);
    }

    json_object *variant = json_object_new_object();

    if (variant == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the variant.");
    }

    cc_api_add_pg_string(variant, "id", result, 0, 0);
    cc_api_add_pg_string(variant, "name", result, 0, 1);
    cc_api_add_pg_string(variant, "sku", result, 0, 2);
    cc_api_add_pg_int64(variant, "price", result, 0, 3);
    cc_api_add_pg_int64(variant, "compare_at_price", result, 0, 4);
    cc_api_add_pg_int64(variant, "weight_g", result, 0, 5);
    cc_api_add_pg_bool(variant, "is_active", result, 0, 6);

    PQclear(result);
    cc_admin_audit(db, context->user_id, "variant.update", "variant", variant_id, NULL, NULL);
    return cc_admin_send_json_key(conn, 200, "variant", variant);
}

static int handle_variant_delete(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *variant_id
)
{
    if (!cc_validate_uuid(variant_id)) {
        return send_variant_not_found(conn);
    }

    const char *params[1] = { variant_id };
    PGresult *result = cc_db_exec(
        db,
        "UPDATE product_variants SET is_active = false, updated_at = now() "
        "WHERE id = $1::uuid RETURNING id::text",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin variant delete", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_variant_not_found(conn);
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "variant.deactivate", "variant", variant_id, NULL, NULL);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int handle_inventory_receive(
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

    char variant_id[40];
    char batch_no[81];
    char expiry[32];
    char mfg[32];
    int variant_present = 0;
    int batch_present = 0;
    int expiry_present = 0;
    int mfg_present = 0;

    if (cc_admin_json_string(body, "variant_id", variant_id, sizeof variant_id, &variant_present) != 0
        || !variant_present || !cc_validate_uuid(variant_id)) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "variant_id must be a UUID.");
    }

    if (cc_admin_json_string(body, "batch_no", batch_no, sizeof batch_no, &batch_present) != 0
        || !batch_present
        || cc_admin_copy_trimmed(batch_no, batch_no, sizeof batch_no, 1, 64) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "batch_no must be 1 to 64 characters.");
    }

    long long quantity = 0;
    int quantity_present = 0;
    if (cc_admin_json_int64(body, "quantity", 1, 100000000, &quantity, &quantity_present) != 0
        || !quantity_present) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "quantity must be a positive integer.");
    }

    (void)cc_admin_json_string(body, "expiry_date", expiry, sizeof expiry, &expiry_present);
    (void)cc_admin_json_string(body, "mfg_date", mfg, sizeof mfg, &mfg_present);

    if ((expiry_present && expiry[0] && !looks_like_date(expiry))
        || (mfg_present && mfg[0] && !looks_like_date(mfg))) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "Use YYYY-MM-DD for batch dates.");
    }

    char quantity_text[32];
    (void)snprintf(quantity_text, sizeof quantity_text, "%lld", quantity);
    const char *params[6] = {
        variant_id,
        batch_no,
        quantity_text,
        expiry_present && expiry[0] ? expiry : NULL,
        mfg_present && mfg[0] ? mfg : NULL,
        context->user_id
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO inventory_batches "
        "(variant_id, batch_no, qty_received, qty_remaining, expiry_date, mfg_date) "
        "SELECT v.id, $2, $3::int, $3::int, $4::date, $5::date "
        "FROM product_variants v WHERE v.id = $1::uuid RETURNING id::text",
        5,
        params
    );

    if (result == NULL) {
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = product_db_error(conn, result, db, 1);
        json_object_put(body);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        json_object_put(body);
        return send_variant_not_found(conn);
    }

    char batch_id[40];
    (void)cc_strlcpy(batch_id, PQgetvalue(result, 0, 0), sizeof batch_id);
    PQclear(result);

    const char *movement_params[5] = {
        variant_id,
        batch_id,
        quantity_text,
        "Admin received stock",
        context->user_id
    };
    PGresult *movement_result = cc_db_exec(
        db,
        "INSERT INTO inventory_movements "
        "(variant_id, batch_id, type, quantity, reference_type, reason, actor_id) "
        "VALUES ($1::uuid, $2::uuid, 'receive', $3::int, 'admin', $4, $5::uuid)",
        5,
        movement_params
    );

    json_object_put(body);

    if (movement_result == NULL || !cc_db_result_ok(movement_result)) {
        if (movement_result != NULL) {
            PQclear(movement_result);
        }
        return cc_admin_send_db_unavailable(conn);
    }

    PQclear(movement_result);

    const char *batch_params[1] = { batch_id };
    PGresult *batch_result = cc_db_exec(
        db,
        "SELECT id::text, variant_id::text, batch_no, "
        "to_char(mfg_date, 'YYYY-MM-DD'), to_char(expiry_date, 'YYYY-MM-DD'), "
        "qty_received, qty_remaining FROM inventory_batches WHERE id = $1::uuid",
        1,
        batch_params
    );

    if (batch_result == NULL || !cc_db_result_ok(batch_result)
        || PQntuples(batch_result) != 1) {
        if (batch_result != NULL) {
            PQclear(batch_result);
        }
        return cc_admin_send_db_unavailable(conn);
    }

    json_object *batch = json_object_new_object();

    if (batch == NULL) {
        PQclear(batch_result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not receive stock.");
    }

    cc_api_add_pg_string(batch, "id", batch_result, 0, 0);
    cc_api_add_pg_string(batch, "variant_id", batch_result, 0, 1);
    cc_api_add_pg_string(batch, "batch_no", batch_result, 0, 2);
    cc_api_add_pg_string(batch, "mfg_date", batch_result, 0, 3);
    cc_api_add_pg_string(batch, "expiry_date", batch_result, 0, 4);
    cc_api_add_pg_int64(batch, "qty_received", batch_result, 0, 5);
    cc_api_add_pg_int64(batch, "qty_remaining", batch_result, 0, 6);
    PQclear(batch_result);

    cc_admin_audit(db, context->user_id, "inventory.receive", "batch", batch_id, NULL, NULL);
    return cc_admin_send_json_key(conn, 201, "batch", batch);
}

static int handle_inventory_adjust(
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

    char batch_id[40];
    int batch_present = 0;
    if (cc_admin_json_string(body, "batch_id", batch_id, sizeof batch_id, &batch_present) != 0
        || !batch_present || !cc_validate_uuid(batch_id)) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "batch_id must be a UUID.");
    }

    long long delta = 0;
    int delta_present = 0;
    if (cc_admin_json_int64(body, "quantity_delta", -100000000LL, 100000000LL, &delta, &delta_present) != 0
        || !delta_present || delta == 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "quantity_delta must be a non-zero integer.");
    }

    char reason[201];
    int reason_present = 0;
    (void)cc_admin_json_string(body, "reason", reason, sizeof reason, &reason_present);

    if (reason_present && reason[0]
        && cc_admin_copy_trimmed(reason, reason, sizeof reason, 0, 200) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "reason is too long.");
    }

    char delta_text[32];
    (void)snprintf(delta_text, sizeof delta_text, "%lld", delta);
    const char *params[2] = { batch_id, delta_text };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE inventory_batches SET qty_remaining = qty_remaining + $2::int "
        "WHERE id = $1::uuid AND qty_remaining + $2::int >= 0 "
        "AND qty_remaining + $2::int <= qty_received "
        "RETURNING id::text, variant_id::text, qty_remaining",
        2,
        params
    );

    if (result == NULL) {
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin inventory adjust", result, db);
        PQclear(result);
        json_object_put(body);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        json_object_put(body);
        return cc_http_send_error(
            conn,
            409,
            "BATCH_ADJUSTMENT_INVALID",
            "The adjustment would exceed the received quantity or make stock negative."
        );
    }

    char variant_id[40];
    (void)cc_strlcpy(variant_id, PQgetvalue(result, 0, 1), sizeof variant_id);
    PQclear(result);

    const char *movement_params[6] = {
        variant_id,
        batch_id,
        delta_text,
        reason_present && reason[0] ? reason : "Admin adjustment",
        context->user_id,
        "admin"
    };
    PGresult *movement_result = cc_db_exec(
        db,
        "INSERT INTO inventory_movements "
        "(variant_id, batch_id, type, quantity, reference_type, reason, actor_id) "
        "VALUES ($1::uuid, $2::uuid, 'adjustment', $3::int, $6, $4, $5::uuid)",
        6,
        movement_params
    );

    json_object_put(body);

    if (movement_result == NULL || !cc_db_result_ok(movement_result)) {
        if (movement_result != NULL) {
            PQclear(movement_result);
        }
        return cc_admin_send_db_unavailable(conn);
    }

    PQclear(movement_result);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not adjust stock.");
    }

    json_object_object_add(root, "batch_id", json_object_new_string(batch_id));
    json_object_object_add(root, "variant_id", json_object_new_string(variant_id));
    json_object_object_add(root, "quantity_delta", json_object_new_int64(delta));
    const char *rendered = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, rendered);
    json_object_put(root);
    return sent;
}

static int handle_inventory_patch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *batch_id
)
{
    if (!cc_validate_uuid(batch_id)) {
        return send_batch_not_found(conn);
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    char expiry[32];
    char mfg[32];
    int expiry_present = 0;
    int mfg_present = 0;
    (void)cc_admin_json_string(body, "expiry_date", expiry, sizeof expiry, &expiry_present);
    (void)cc_admin_json_string(body, "mfg_date", mfg, sizeof mfg, &mfg_present);

    if ((expiry_present && expiry[0] && !looks_like_date(expiry))
        || (mfg_present && mfg[0] && !looks_like_date(mfg))) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "Use YYYY-MM-DD for batch dates.");
    }

    const char *params[5] = {
        batch_id,
        expiry_present ? (expiry[0] ? expiry : NULL) : NULL,
        expiry_present ? "true" : "false",
        mfg_present ? (mfg[0] ? mfg : NULL) : NULL,
        mfg_present ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE inventory_batches SET "
        "expiry_date = CASE WHEN $3::boolean THEN $2::date ELSE expiry_date END, "
        "mfg_date = CASE WHEN $5::boolean THEN $4::date ELSE mfg_date END "
        "WHERE id = $1::uuid RETURNING id::text, variant_id::text, batch_no, "
        "to_char(mfg_date, 'YYYY-MM-DD'), to_char(expiry_date, 'YYYY-MM-DD'), "
        "qty_received, qty_remaining",
        5,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = product_db_error(conn, result, db, 0);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_batch_not_found(conn);
    }

    json_object *batch = json_object_new_object();

    if (batch == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the batch.");
    }

    cc_api_add_pg_string(batch, "id", result, 0, 0);
    cc_api_add_pg_string(batch, "variant_id", result, 0, 1);
    cc_api_add_pg_string(batch, "batch_no", result, 0, 2);
    cc_api_add_pg_string(batch, "mfg_date", result, 0, 3);
    cc_api_add_pg_string(batch, "expiry_date", result, 0, 4);
    cc_api_add_pg_int64(batch, "qty_received", result, 0, 5);
    cc_api_add_pg_int64(batch, "qty_remaining", result, 0, 6);

    PQclear(result);
    cc_admin_audit(db, context->user_id, "inventory.update", "batch", batch_id, NULL, NULL);
    return cc_admin_send_json_key(conn, 200, "batch", batch);
}

static int handle_inventory_delete(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *batch_id
)
{
    if (!cc_validate_uuid(batch_id)) {
        return send_batch_not_found(conn);
    }

    const char *params[1] = { batch_id };
    PGresult *result = cc_db_exec(
        db,
        "DELETE FROM inventory_batches b WHERE b.id = $1::uuid "
        "AND NOT EXISTS (SELECT 1 FROM inventory_movements m WHERE m.batch_id = b.id) "
        "RETURNING b.id::text",
        1,
        params
    );

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin batch delete", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(
            conn,
            409,
            "BATCH_IN_USE",
            "This batch has movement history. Adjust its quantity to zero instead."
        );
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "inventory.delete", "batch", batch_id, NULL, NULL);
    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int handle_product_images(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *product_id
)
{
    if (!cc_validate_uuid(product_id)) {
        return send_product_not_found(conn);
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    json_object *images = NULL;

    if (!json_object_object_get_ex(body, "images", &images)
        || images == NULL
        || !json_object_is_type(images, json_type_array)) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "images must be an array.");
    }

    const int count = (int)json_object_array_length(images);

    if (count > 7) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "A product can have at most 7 images.");
    }

    int primary_index = 0;
    int primary_found = 0;

    for (int index = 0; index < count; ++index) {
        json_object *item = json_object_array_get_idx(images, index);

        if (item == NULL || !json_object_is_type(item, json_type_object)) {
            json_object_put(body);
            return cc_admin_send_validation(conn, "Each image must be an object.");
        }

        json_object *url_value = NULL;

        if (!json_object_object_get_ex(item, "url", &url_value)
            || url_value == NULL
            || !json_object_is_type(url_value, json_type_string)) {
            json_object_put(body);
            return cc_admin_send_validation(conn, "Each image needs a url.");
        }

        const char *url = json_object_get_string(url_value);
        const size_t url_length = url != NULL ? strlen(url) : 0;

        if (url_length == 0 || url_length > 500
            || (strncmp(url, "https://", 8) != 0 && strncmp(url, "http://", 7) != 0)) {
            json_object_put(body);
            return cc_admin_send_validation(
                conn,
                "image url must start with https:// or http://."
            );
        }

        json_object *public_id_value = NULL;

        if (json_object_object_get_ex(item, "public_id", &public_id_value)
            && public_id_value != NULL
            && !json_object_is_type(public_id_value, json_type_null)) {
            if (!json_object_is_type(public_id_value, json_type_string)
                || strlen(json_object_get_string(public_id_value)) > 200) {
                json_object_put(body);
                return cc_admin_send_validation(conn, "public_id is too long.");
            }
        }

        json_object *alt_value = NULL;

        if (json_object_object_get_ex(item, "alt_text", &alt_value)
            && alt_value != NULL
            && !json_object_is_type(alt_value, json_type_null)) {
            if (!json_object_is_type(alt_value, json_type_string)
                || strlen(json_object_get_string(alt_value)) > 200) {
                json_object_put(body);
                return cc_admin_send_validation(conn, "alt_text is too long.");
            }
        }

        json_object *primary_value = NULL;
        int is_primary = 0;

        if (json_object_object_get_ex(item, "is_primary", &primary_value)
            && primary_value != NULL
            && !json_object_is_type(primary_value, json_type_null)) {
            if (!json_object_is_type(primary_value, json_type_boolean)) {
                json_object_put(body);
                return cc_admin_send_validation(conn, "is_primary must be true or false.");
            }
            is_primary = json_object_get_boolean(primary_value);
        }

        if (is_primary && !primary_found) {
            primary_index = index;
            primary_found = 1;
        }
    }

    if (cc_admin_transaction_begin(db) != 0) {
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    const char *delete_params[1] = { product_id };
    PGresult *deleted = cc_db_exec(
        db,
        "DELETE FROM product_images WHERE product_id = $1::uuid",
        1,
        delete_params
    );

    if (deleted == NULL || !cc_db_result_ok(deleted)) {
        if (deleted != NULL) {
            PQclear(deleted);
        }
        cc_admin_transaction_rollback(db);
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    PQclear(deleted);

    for (int index = 0; index < count; ++index) {
        json_object *item = json_object_array_get_idx(images, index);
        json_object *url_value = NULL;
        json_object *public_id_value = NULL;
        json_object *alt_value = NULL;
        (void)json_object_object_get_ex(item, "url", &url_value);
        const char *url = json_object_get_string(url_value);
        const char *public_id = "";
        const char *alt_text = "";

        if (json_object_object_get_ex(item, "public_id", &public_id_value)
            && public_id_value != NULL
            && json_object_is_type(public_id_value, json_type_string)) {
            public_id = json_object_get_string(public_id_value);
        }

        if (json_object_object_get_ex(item, "alt_text", &alt_value)
            && alt_value != NULL
            && json_object_is_type(alt_value, json_type_string)) {
            alt_text = json_object_get_string(alt_value);
        }

        char public_key[256];

        if (public_id != NULL && public_id[0] != '\0') {
            char raw_public_id[201];

            if (strncmp(public_id, "external:", 9) == 0) {
                raw_public_id[0] = '\0';
            } else {
                const size_t product_length = strlen(product_id);

                if (strncmp(public_id, product_id, product_length) == 0
                    && public_id[product_length] == ':') {
                    (void)cc_strlcpy(
                        raw_public_id,
                        public_id + product_length + 1,
                        sizeof raw_public_id
                    );
                } else {
                    (void)cc_strlcpy(raw_public_id, public_id, sizeof raw_public_id);
                }
            }

            if (raw_public_id[0] != '\0') {
                (void)snprintf(
                    public_key,
                    sizeof public_key,
                    "%s:%s",
                    product_id,
                    raw_public_id
                );
            } else {
                (void)snprintf(
                    public_key,
                    sizeof public_key,
                    "external:%s:%d",
                    product_id,
                    index
                );
            }
        } else {
            (void)snprintf(public_key, sizeof public_key, "external:%s:%d", product_id, index);
        }

        char alt_copy[201];
        (void)cc_strlcpy(
            alt_copy,
            alt_text != NULL && alt_text[0] != '\0' ? alt_text : "Product image",
            sizeof alt_copy
        );

        char sort_text[16];
        (void)snprintf(sort_text, sizeof sort_text, "%d", index);

        const char *insert_params[6] = {
            product_id,
            public_key,
            url,
            alt_copy,
            sort_text,
            index == primary_index ? "true" : "false"
        };
        PGresult *inserted = cc_db_exec(
            db,
            "INSERT INTO product_images "
            "(product_id, cloudinary_public_id, url, alt_text, sort_order, is_primary) "
            "VALUES ($1::uuid, $2, $3, $4, $5::int, $6::boolean)",
            6,
            insert_params
        );

        if (inserted == NULL || !cc_db_result_ok(inserted)) {
            if (inserted != NULL) {
                PQclear(inserted);
            }
            cc_admin_transaction_rollback(db);
            json_object_put(body);
            return cc_admin_send_db_unavailable(conn);
        }

        PQclear(inserted);
    }

    if (cc_admin_transaction_commit(db) != 0) {
        cc_admin_transaction_rollback(db);
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    json_object_put(body);
    cc_admin_audit(db, context->user_id, "product.images", "product", product_id, NULL, NULL);
    return send_product_detail(conn, db, product_id, 200);
}

static int parse_last_uuid(
    struct mg_connection *conn,
    const char *value,
    char *out,
    size_t out_size
)
{
    (void)conn;

    if (value == NULL || value[0] == '\0' || strchr(value, '/') != NULL) {
        return -1;
    }

    return cc_api_decode_path(value, out, out_size);
}

int cc_admin_catalog_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *role,
    const char *suffix
)
{
    (void)role;

    if (strcmp(suffix, "/products") == 0) {
        if (cc_http_is_method(conn, "POST")) {
            return handle_product_create(conn, db, context);
        }
        return -2;
    }

    if (strncmp(suffix, "/products/", 10) == 0) {
        const char *rest = suffix + 10;
        const char *slash = strchr(rest, '/');

        if (slash == NULL) {
            char product_id[64];

            if (parse_last_uuid(conn, rest, product_id, sizeof product_id) != 0) {
                return send_product_not_found(conn);
            }

            if (cc_http_is_method(conn, "GET")) {
                return send_product_detail(conn, db, product_id, 200);
            }
            if (cc_http_is_method(conn, "PUT")) {
                return handle_product_full_update(conn, db, context, product_id);
            }
            if (cc_http_is_method(conn, "DELETE")) {
                return handle_product_delete(conn, db, context, product_id);
            }

            return -2;
        }

        if (strcmp(slash, "/images") == 0) {
            char product_id[64];
            const size_t id_length = (size_t)(slash - rest);

            if (id_length == 0 || id_length >= sizeof product_id) {
                return send_product_not_found(conn);
            }

            memcpy(product_id, rest, id_length);
            product_id[id_length] = '\0';

            char decoded[64];
            if (cc_api_decode_path(product_id, decoded, sizeof decoded) != 0) {
                return send_product_not_found(conn);
            }

            if (!cc_http_is_method(conn, "PUT")) {
                return cc_http_send_method_not_allowed(conn, "PUT", "Use PUT for this endpoint.");
            }

            return handle_product_images(conn, db, context, decoded);
        }

    if (strcmp(slash, "/variants") == 0) {
            char product_id[64];
            const size_t id_length = (size_t)(slash - rest);

            if (id_length == 0 || id_length >= sizeof product_id) {
                return send_product_not_found(conn);
            }

            memcpy(product_id, rest, id_length);
            product_id[id_length] = '\0';

            char decoded[64];
            if (cc_api_decode_path(product_id, decoded, sizeof decoded) != 0) {
                return send_product_not_found(conn);
            }

            if (!cc_http_is_method(conn, "POST")) {
                return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
            }

            return handle_variant_create(conn, db, context, decoded);
        }

        return -2;
    }

    if (strncmp(suffix, "/variants/", 10) == 0) {
        char variant_id[64];

        if (parse_last_uuid(conn, suffix + 10, variant_id, sizeof variant_id) != 0) {
            return send_variant_not_found(conn);
        }

        if (cc_http_is_method(conn, "PATCH")) {
            return handle_variant_update(conn, db, context, variant_id);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_variant_delete(conn, db, context, variant_id);
        }

        return -2;
    }

    if (strcmp(suffix, "/inventory") == 0 && cc_http_is_method(conn, "POST")) {
        return handle_inventory_receive(conn, db, context);
    }

    if (strcmp(suffix, "/inventory/adjust") == 0 && cc_http_is_method(conn, "POST")) {
        return handle_inventory_adjust(conn, db, context);
    }

    if (strncmp(suffix, "/inventory/", 11) == 0) {
        char batch_id[64];

        if (parse_last_uuid(conn, suffix + 11, batch_id, sizeof batch_id) != 0) {
            return send_batch_not_found(conn);
        }

        if (cc_http_is_method(conn, "PATCH")) {
            return handle_inventory_patch(conn, db, context, batch_id);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_inventory_delete(conn, db, context, batch_id);
        }
    }

    return -2;
}
