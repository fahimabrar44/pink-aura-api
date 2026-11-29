#include "commerce.h"

#include "api_util.h"
#include "app.h"
#include "cart.h"
#include "http.h"
#include "util/log.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CC_ORDER_MAX_QUANTITY 99
#define CC_ORDER_MAX_NOTE 2000
#define CC_ORDER_MAX_COUPON 64
#define CC_ORDER_MAX_IDEMPOTENCY 128
#define CC_ORDER_ITEM_LIMIT 500
#define CC_ORDER_COOKIE_SIZE 256u

#define CC_ADDRESS_LABEL_SIZE 241u
#define CC_ADDRESS_NAME_SIZE 481u
#define CC_ADDRESS_LINE_SIZE 2001u
#define CC_ADDRESS_POSTCODE_SIZE 81u
#define CC_ADDRESS_PHONE_SIZE 16u

typedef struct cc_order_address {
    char label[CC_ADDRESS_LABEL_SIZE];
    char recipient[CC_ADDRESS_NAME_SIZE];
    char phone[CC_ADDRESS_PHONE_SIZE];
    char division[CC_ADDRESS_NAME_SIZE];
    char district[CC_ADDRESS_NAME_SIZE];
    char thana[CC_ADDRESS_NAME_SIZE];
    char address_line[CC_ADDRESS_LINE_SIZE];
    char postcode[CC_ADDRESS_POSTCODE_SIZE];
} cc_order_address;

typedef struct cc_coupon_apply {
    int valid;
    int free_shipping;
    char id[40];
    long long discount;
    char message[192];
} cc_coupon_apply;

typedef struct cc_shipping_settings {
    long long inside_kolkata;
    long long outside_kolkata;
    long long free_threshold;
} cc_shipping_settings;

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

static int copy_trimmed(
    const char *input,
    char *output,
    size_t output_size,
    size_t minimum,
    size_t maximum
)
{
    if (input == NULL || cc_strlcpy(output, input, output_size) >= output_size) {
        return -1;
    }

    cc_trim_whitespace(output);

    if (!cc_validate_text(output, minimum, maximum)) {
        return -1;
    }

    return 0;
}

static int address_is_kolkata(const char *division, const char *district)
{
    if (district != NULL
        && (cc_str_ieq(district, "Kolkata") || cc_str_ieq(district, "Calcutta")
            || strcmp(district, "কলকাতা") == 0)) {
        return 1;
    }

    return division != NULL
        && (cc_str_ieq(division, "Kolkata") || cc_str_ieq(division, "Calcutta")
            || strcmp(division, "কলকাতা") == 0);
}

static int load_shipping_settings(cc_db *db, cc_shipping_settings *settings)
{
    settings->inside_kolkata = 7900;
    settings->outside_kolkata = 12900;
    settings->free_threshold = 149900;

    PGresult *result = cc_db_exec(
        db,
        "SELECT key, value::text FROM settings "
        "WHERE key IN ("
        "'shipping.inside_kolkata_fee', "
        "'shipping.outside_kolkata_fee', "
        "'shipping.free_threshold'"
        ")",
        0,
        NULL
    );

    if (result == NULL) {
        return -1;
    }

    if (!cc_db_result_ok(result)) {
        PQclear(result);
        return -1;
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        if (PQgetisnull(result, row, 0) || PQgetisnull(result, row, 1)) {
            continue;
        }

        const char *key = PQgetvalue(result, row, 0);
        const char *text = PQgetvalue(result, row, 1);

        char *end = NULL;
        const long long parsed_number = strtoll(text, &end, 10);

        if (end == text || *end != '\0' || parsed_number < 0) {
            continue;
        }

        if (strcmp(key, "shipping.inside_kolkata_fee") == 0) {
            settings->inside_kolkata = parsed_number;
        } else if (strcmp(key, "shipping.outside_kolkata_fee") == 0) {
            settings->outside_kolkata = parsed_number;
        } else if (strcmp(key, "shipping.free_threshold") == 0) {
            settings->free_threshold = parsed_number;
        }
    }

    PQclear(result);
    return 0;
}

static const char *snapshot_text(json_object *snapshot, const char *key)
{
    json_object *value = NULL;

    if (snapshot != NULL
        && json_object_object_get_ex(snapshot, key, &value)
        && json_object_is_type(value, json_type_string)) {
        return json_object_get_string(value);
    }

    return "";
}

static long long shipping_for(
    const cc_shipping_settings *settings,
    const char *division,
    const char *district,
    long long subtotal,
    int free_shipping
)
{
    if (free_shipping) {
        return 0;
    }

    if (settings->free_threshold > 0 && subtotal >= settings->free_threshold) {
        return 0;
    }

    if (address_is_kolkata(division, district)) {
        return settings->inside_kolkata;
    }

    return settings->outside_kolkata;
}

static int count_query(cc_db *db, const char *sql, int param_count, const char *const *params,
                       long long *out)
{
    PGresult *result = cc_db_exec(db, sql, param_count, params);

    if (result == NULL) {
        return -1;
    }

    if (!cc_db_result_ok(result) || PQntuples(result) != 1) {
        PQclear(result);
        return -1;
    }

    *out = PQgetisnull(result, 0, 0) ? 0 : strtoll(PQgetvalue(result, 0, 0), NULL, 10);
    PQclear(result);
    return 0;
}

static int apply_coupon(
    cc_db *db,
    const char *code,
    const char *user_id,
    const char *guest_email,
    const char *guest_phone,
    long long subtotal,
    cc_coupon_apply *out
)
{
    memset(out, 0, sizeof *out);
    (void)cc_strlcpy(out->message, "Coupon is not available.", sizeof out->message);

    if (code == NULL || code[0] == '\0') {
        return 0;
    }

    const char *params[1] = { code };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text, type, value, min_order, max_discount, is_active, "
        "(starts_at <= now()), (ends_at IS NULL OR ends_at > now()), "
        "usage_limit, per_user_limit, first_order_only "
        "FROM coupons WHERE code = $1::citext",
        1,
        params
    );

    if (result == NULL) {
        return -1;
    }

    if (!cc_db_result_ok(result)) {
        PQclear(result);
        return -1;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return 0;
    }

    const int active = cc_api_pg_bool(result, 0, 5);
    const int started = cc_api_pg_bool(result, 0, 6);
    const int not_ended = cc_api_pg_bool(result, 0, 7);

    if (!active || !started || !not_ended) {
        (void)cc_strlcpy(
            out->message,
            "This coupon is not active.",
            sizeof out->message
        );
        PQclear(result);
        return 0;
    }

    const long long value = PQgetisnull(result, 0, 2)
        ? 0
        : strtoll(PQgetvalue(result, 0, 2), NULL, 10);
    const long long min_order = PQgetisnull(result, 0, 3)
        ? 0
        : strtoll(PQgetvalue(result, 0, 3), NULL, 10);

    if (subtotal < min_order) {
        (void)cc_strlcpy(
            out->message,
            "The cart does not meet this coupon's minimum order.",
            sizeof out->message
        );
        PQclear(result);
        return 0;
    }

    char coupon_id[40];
    char coupon_type[24];
    (void)cc_strlcpy(coupon_id, PQgetvalue(result, 0, 0), sizeof coupon_id);
    (void)cc_strlcpy(coupon_type, PQgetvalue(result, 0, 1), sizeof coupon_type);

    long long usage_limit = -1;
    long long per_user_limit = -1;
    long long max_discount = -1;
    const int first_order_only = cc_api_pg_bool(result, 0, 10);

    if (!PQgetisnull(result, 0, 8)) {
        usage_limit = strtoll(PQgetvalue(result, 0, 8), NULL, 10);
    }
    if (!PQgetisnull(result, 0, 9)) {
        per_user_limit = strtoll(PQgetvalue(result, 0, 9), NULL, 10);
    }
    if (!PQgetisnull(result, 0, 4)) {
        max_discount = strtoll(PQgetvalue(result, 0, 4), NULL, 10);
    }

    PQclear(result);

    if (usage_limit >= 0) {
        const char *usage_params[1] = { coupon_id };
        long long usage = 0;

        if (count_query(
                db,
                "SELECT count(*)::bigint FROM coupon_redemptions "
                "WHERE coupon_id = $1::uuid",
                1,
                usage_params,
                &usage
            )
            != 0) {
            return -1;
        }

        if (usage >= usage_limit) {
            (void)cc_strlcpy(
                out->message,
                "This coupon has reached its usage limit.",
                sizeof out->message
            );
            return 0;
        }
    }

    if (per_user_limit >= 0) {
        long long used = 0;

        if (user_id != NULL && user_id[0] != '\0') {
            const char *per_params[2] = { coupon_id, user_id };

            if (count_query(
                    db,
                    "SELECT count(*)::bigint FROM coupon_redemptions "
                    "WHERE coupon_id = $1::uuid AND user_id = $2::uuid",
                    2,
                    per_params,
                    &used
                )
                != 0) {
                return -1;
            }
        } else if (guest_email != NULL && guest_email[0] != '\0'
                   && guest_phone != NULL && guest_phone[0] != '\0') {
            const char *per_params[3] = { coupon_id, guest_email, guest_phone };

            if (count_query(
                    db,
                    "SELECT count(*)::bigint FROM coupon_redemptions cr "
                    "JOIN orders o ON o.id = cr.order_id "
                    "WHERE cr.coupon_id = $1::uuid "
                    "AND o.guest_email = $2::citext AND o.guest_phone = $3",
                    3,
                    per_params,
                    &used
                )
                != 0) {
                return -1;
            }
        } else {
            (void)cc_strlcpy(
                out->message,
                "Sign in to use this coupon.",
                sizeof out->message
            );
            return 0;
        }

        if (used >= per_user_limit) {
            (void)cc_strlcpy(
                out->message,
                "You have already used this coupon.",
                sizeof out->message
            );
            return 0;
        }
    }

    if (first_order_only) {
        long long previous_orders = 0;

        if (user_id != NULL && user_id[0] != '\0') {
            const char *order_params[1] = { user_id };

            if (count_query(
                    db,
                    "SELECT count(*)::bigint FROM orders WHERE user_id = $1::uuid",
                    1,
                    order_params,
                    &previous_orders
                )
                != 0) {
                return -1;
            }
        } else if (guest_email != NULL && guest_email[0] != '\0'
                   && guest_phone != NULL && guest_phone[0] != '\0') {
            const char *order_params[2] = { guest_email, guest_phone };

            if (count_query(
                    db,
                    "SELECT count(*)::bigint FROM orders "
                    "WHERE guest_email = $1::citext AND guest_phone = $2",
                    2,
                    order_params,
                    &previous_orders
                )
                != 0) {
                return -1;
            }
        } else {
            (void)cc_strlcpy(
                out->message,
                "This coupon is valid on a first order only.",
                sizeof out->message
            );
            return 0;
        }

        if (previous_orders > 0) {
            (void)cc_strlcpy(
                out->message,
                "This coupon is valid on a first order only.",
                sizeof out->message
            );
            return 0;
        }
    }

    long long discount = 0;

    if (strcmp(coupon_type, "free_shipping") == 0) {
        out->free_shipping = 1;
    } else if (strcmp(coupon_type, "fixed") == 0) {
        discount = value;
        if (discount > subtotal) {
            discount = subtotal;
        }
    } else if (strcmp(coupon_type, "percent") == 0) {
        discount = (subtotal / 100) * value + ((subtotal % 100) * value) / 100;
        if (discount > subtotal) {
            discount = subtotal;
        }
    }

    if (max_discount >= 0 && discount > max_discount) {
        discount = max_discount;
    }

    out->valid = 1;
    out->discount = discount;
    (void)cc_strlcpy(out->id, coupon_id, sizeof out->id);
    (void)cc_strlcpy(out->message, "Coupon applied.", sizeof out->message);
    return 0;
}

static int parse_shipping_fields(
    struct mg_connection *conn,
    json_object *shipping,
    cc_order_address *address,
    char *guest_email,
    size_t guest_email_size
)
{
    const char *value = NULL;
    int kind = cc_api_json_field_string(shipping, "recipient", &value);

    if (kind != 1 || value == NULL
        || copy_trimmed(value, address->recipient, sizeof address->recipient, 1, 120) != 0) {
        return send_validation_error(conn, "recipient must be 1 to 120 characters.");
    }

    kind = cc_api_json_field_string(shipping, "phone", &value);

    if (kind != 1 || value == NULL
        || cc_normalize_phone(value, address->phone, sizeof address->phone) != 0) {
        return send_validation_error(
            conn,
            "phone must be a valid Indian mobile number."
        );
    }

    kind = cc_api_json_field_string(shipping, "division", &value);

    if (kind != 1 || value == NULL
        || copy_trimmed(value, address->division, sizeof address->division, 1, 120) != 0) {
        return send_validation_error(conn, "division must be 1 to 120 characters.");
    }

    kind = cc_api_json_field_string(shipping, "district", &value);

    if (kind != 1 || value == NULL
        || copy_trimmed(value, address->district, sizeof address->district, 1, 120) != 0) {
        return send_validation_error(conn, "district must be 1 to 120 characters.");
    }

    kind = cc_api_json_field_string(shipping, "thana", &value);

    if (kind != 1 || value == NULL
        || copy_trimmed(value, address->thana, sizeof address->thana, 1, 120) != 0) {
        return send_validation_error(conn, "thana must be 1 to 120 characters.");
    }

    kind = cc_api_json_field_string(shipping, "address_line", &value);

    if (kind != 1 || value == NULL
        || copy_trimmed(
               value,
               address->address_line,
               sizeof address->address_line,
               3,
               500
           )
            != 0) {
        return send_validation_error(conn, "address_line must be 3 to 500 characters.");
    }

    (void)cc_strlcpy(address->label, "Shipping", sizeof address->label);

    kind = cc_api_json_field_string(shipping, "label", &value);

    if (kind == -1) {
        return send_validation_error(conn, "label has an invalid type.");
    }
    if (kind == 1 && value != NULL && !cc_text_is_blank(value)) {
        if (copy_trimmed(value, address->label, sizeof address->label, 1, 60) != 0) {
            return send_validation_error(conn, "label must be 1 to 60 characters.");
        }
    }

    address->postcode[0] = '\0';
    kind = cc_api_json_field_string(shipping, "postcode", &value);

    if (kind == -1) {
        return send_validation_error(conn, "postcode has an invalid type.");
    }
    if (kind == 1 && value != NULL && !cc_text_is_blank(value)) {
        if (copy_trimmed(
                value,
                address->postcode,
                sizeof address->postcode,
                1,
                20
            )
            != 0) {
            return send_validation_error(conn, "postcode must be at most 20 characters.");
        }
    }

    kind = cc_api_json_field_string(shipping, "email", &value);

    if (kind == -1) {
        return send_validation_error(conn, "email has an invalid type.");
    }
    if (kind == 1 && value != NULL && !cc_text_is_blank(value) && guest_email[0] == '\0') {
        if (cc_normalize_email(value, guest_email, guest_email_size) != 0) {
            return send_validation_error(conn, "email is not a valid address.");
        }
    }

    return 0;
}

static json_object *address_json_from_values(const cc_order_address *address)
{
    json_object *snapshot = json_object_new_object();

    if (snapshot == NULL) {
        return NULL;
    }

    json_object_object_add(snapshot, "label", json_object_new_string(address->label));
    json_object_object_add(snapshot, "recipient", json_object_new_string(address->recipient));
    json_object_object_add(snapshot, "phone", json_object_new_string(address->phone));
    json_object_object_add(snapshot, "division", json_object_new_string(address->division));
    json_object_object_add(snapshot, "district", json_object_new_string(address->district));
    json_object_object_add(snapshot, "thana", json_object_new_string(address->thana));
    json_object_object_add(
        snapshot,
        "address_line",
        json_object_new_string(address->address_line)
    );
    json_object_object_add(
        snapshot,
        "postcode",
        address->postcode[0] != '\0'
            ? json_object_new_string(address->postcode)
            : NULL
    );

    return snapshot;
}

static int resolve_address_snapshot(
    struct mg_connection *conn,
    cc_db *db,
    const char *user_id,
    json_object *body,
    json_object **out_snapshot,
    char *guest_email,
    size_t guest_email_size,
    char *guest_phone,
    size_t guest_phone_size
)
{
    *out_snapshot = NULL;
    guest_email[0] = '\0';
    guest_phone[0] = '\0';

    const char *guest_email_value = NULL;
    int kind = cc_api_json_field_string(body, "guest_email", &guest_email_value);

    if (kind == -1) {
        return send_validation_error(conn, "guest_email has an invalid type.");
    }
    if (kind != 1 || guest_email_value == NULL || cc_text_is_blank(guest_email_value)) {
        kind = cc_api_json_field_string(body, "email", &guest_email_value);
        if (kind == -1) {
            return send_validation_error(conn, "email has an invalid type.");
        }
        if (kind != 1) {
            guest_email_value = NULL;
        }
    }

    if (guest_email_value != NULL && !cc_text_is_blank(guest_email_value)) {
        if (cc_normalize_email(guest_email_value, guest_email, guest_email_size) != 0) {
            return send_validation_error(conn, "email is not a valid address.");
        }
    }

    const char *address_id_value = NULL;
    const int address_id_kind = cc_api_json_field_string(body, "address_id", &address_id_value);
    json_object *shipping = NULL;
    const int shipping_kind = cc_api_json_field_object(body, "shipping_address", &shipping);

    if (address_id_kind < 0 || shipping_kind < 0) {
        return send_validation_error(conn, "The address fields have invalid types.");
    }

    cc_order_address address;
    memset(&address, 0, sizeof address);

    if (address_id_kind == 1 && shipping_kind == 1) {
        return send_validation_error(conn, "Provide either address_id or shipping_address.");
    }

    if (address_id_kind == 1 && address_id_value != NULL) {
        if (user_id == NULL || user_id[0] == '\0') {
            return cc_http_send_error(
                conn,
                401,
                "ADDRESS_REQUIRES_AUTH",
                "Sign in to use a saved delivery address."
            );
        }

        char address_id[40];

        if (cc_strlcpy(address_id, address_id_value, sizeof address_id) >= sizeof address_id) {
            return send_validation_error(conn, "address_id must be a UUID.");
        }

        cc_trim_whitespace(address_id);

        if (!cc_validate_uuid(address_id)) {
            return cc_http_send_error(
                conn,
                404,
                "ADDRESS_NOT_FOUND",
                "The delivery address was not found."
            );
        }

        const char *params[2] = { address_id, user_id };
        PGresult *result = cc_db_exec(
            db,
            "SELECT label, recipient, phone, division, district, thana, address_line, postcode "
            "FROM addresses WHERE id = $1::uuid AND user_id = $2::uuid",
            2,
            params
        );

        if (result == NULL) {
            return send_db_unavailable(conn);
        }

        if (!cc_db_result_ok(result)) {
            const int sent = cc_api_send_db_error(conn, "checkout address", result, db);
            PQclear(result);
            return sent;
        }

        if (PQntuples(result) != 1) {
            PQclear(result);
            return cc_http_send_error(
                conn,
                404,
                "ADDRESS_NOT_FOUND",
                "The delivery address was not found."
            );
        }

        (void)cc_strlcpy(address.label, PQgetvalue(result, 0, 0), sizeof address.label);
        (void)cc_strlcpy(address.recipient, PQgetvalue(result, 0, 1), sizeof address.recipient);
        (void)cc_strlcpy(address.phone, PQgetvalue(result, 0, 2), sizeof address.phone);
        (void)cc_strlcpy(address.division, PQgetvalue(result, 0, 3), sizeof address.division);
        (void)cc_strlcpy(address.district, PQgetvalue(result, 0, 4), sizeof address.district);
        (void)cc_strlcpy(address.thana, PQgetvalue(result, 0, 5), sizeof address.thana);
        (void)cc_strlcpy(
            address.address_line,
            PQgetvalue(result, 0, 6),
            sizeof address.address_line
        );

        if (!PQgetisnull(result, 0, 7)) {
            (void)cc_strlcpy(address.postcode, PQgetvalue(result, 0, 7), sizeof address.postcode);
        }

        PQclear(result);
        (void)cc_strlcpy(guest_phone, address.phone, guest_phone_size);
    } else if (shipping_kind == 1 && shipping != NULL) {
        const int parse_status = parse_shipping_fields(
            conn,
            shipping,
            &address,
            guest_email,
            guest_email_size
        );

        if (parse_status != 0) {
            return parse_status;
        }

        (void)cc_strlcpy(guest_phone, address.phone, guest_phone_size);
    } else {
        return send_validation_error(
            conn,
            "address_id or shipping_address is required."
        );
    }

    *out_snapshot = address_json_from_values(&address);

    if (*out_snapshot == NULL) {
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not build the delivery address."
        );
    }

    return 0;
}

static int parse_payment_method(
    struct mg_connection *conn,
    json_object *body,
    char *out,
    size_t out_size
)
{
    const char *value = NULL;
    const int kind = cc_api_json_field_string(body, "payment_method", &value);

    if (kind == -1) {
        return send_validation_error(conn, "payment_method has an invalid type.");
    }

    (void)cc_strlcpy(out, "cod", out_size);

    if (kind == 1 && value != NULL) {
        if (strcmp(value, "cod") != 0) {
            return cc_http_send_error(
                conn,
                400,
                "PAYMENT_METHOD_UNAVAILABLE",
                "Only cash on delivery is available."
            );
        }
    }

    return 0;
}

static int parse_coupon_code(
    struct mg_connection *conn,
    json_object *body,
    char *out,
    size_t out_size
)
{
    const char *value = NULL;
    const int kind = cc_api_json_field_string(body, "coupon_code", &value);

    out[0] = '\0';

    if (kind == 0 || kind == 2) {
        return 0;
    }
    if (kind == -1) {
        return send_validation_error(conn, "coupon_code has an invalid type.");
    }
    if (value == NULL || cc_text_is_blank(value)) {
        return 0;
    }

    if (cc_strlcpy(out, value, out_size) >= out_size) {
        return send_validation_error(conn, "coupon_code is too long.");
    }

    cc_trim_whitespace(out);

    if (out[0] == '\0' || strlen(out) > CC_ORDER_MAX_COUPON) {
        out[0] = '\0';
        return send_validation_error(conn, "coupon_code is too long.");
    }

    return 0;
}

static int request_order_identity(
    struct mg_connection *conn,
    const cc_config *config,
    char *user_id,
    size_t user_id_size,
    char *guest_hash,
    size_t guest_hash_size
)
{
    guest_hash[0] = '\0';

    const int auth_status = cc_cart_optional_user(conn, config, user_id, user_id_size);

    if (auth_status != 0) {
        return auth_status;
    }

    if (user_id[0] == '\0') {
        char token[CC_CART_TOKEN_SIZE];

        if (cc_cart_read_token(conn, token, sizeof token)
            && cc_cart_hash_token(token, guest_hash, guest_hash_size) != 0) {
            guest_hash[0] = '\0';
        }
    }

    return 0;
}

static int order_owner_matches(
    const char *row_user_id,
    const char *row_guest_hash,
    const char *user_id,
    const char *guest_hash
)
{
    if (user_id != NULL && user_id[0] != '\0' && row_user_id != NULL
        && strcmp(row_user_id, user_id) == 0) {
        return 1;
    }

    if (guest_hash != NULL && guest_hash[0] != '\0' && row_guest_hash != NULL
        && strcmp(row_guest_hash, guest_hash) == 0) {
        return 1;
    }

    return 0;
}

static json_object *order_header_json(const PGresult *result, int row)
{
    if (result == NULL || row < 0 || row >= PQntuples(result) || PQgetisnull(result, row, 0)) {
        return NULL;
    }

    json_object *order = json_object_new_object();

    if (order == NULL) {
        return NULL;
    }

    cc_api_add_pg_string(order, "id", result, row, 0);
    cc_api_add_pg_string(order, "order_number", result, row, 1);
    cc_api_add_pg_string(order, "status", result, row, 2);
    cc_api_add_pg_string(order, "payment_status", result, row, 3);
    cc_api_add_pg_string(order, "payment_provider", result, row, 4);
    cc_api_add_pg_int64(order, "subtotal", result, row, 5);
    cc_api_add_pg_int64(order, "discount", result, row, 6);
    cc_api_add_pg_int64(order, "shipping_fee", result, row, 7);
    cc_api_add_pg_int64(order, "total", result, row, 8);
    cc_api_add_pg_string(order, "currency", result, row, 9);
    cc_api_add_pg_string(order, "customer_note", result, row, 10);
    json_object_object_add(order, "shipping_address", cc_api_parse_jsonb(result, row, 11));
    cc_api_add_pg_string(order, "placed_at", result, row, 12);
    cc_api_add_pg_string(order, "cancelled_at", result, row, 13);
    cc_api_add_pg_string(order, "delivered_at", result, row, 14);
    cc_api_add_pg_string(order, "created_at", result, row, 15);
    cc_api_add_pg_string(order, "updated_at", result, row, 16);
    cc_api_add_pg_string(order, "customer_name", result, row, 19);
    cc_api_add_pg_string(order, "customer_email", result, row, 20);
    cc_api_add_pg_string(order, "customer_phone", result, row, 21);

    return order;
}

json_object *cc_commerce_order_json(
    cc_db *db,
    const char *order_id,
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

    if (db == NULL || order_id == NULL) {
        return NULL;
    }

    const char *params[1] = { order_id };
    PGresult *header_result = cc_db_exec(
        db,
        "SELECT o.id::text, o.order_number, o.status, o.payment_status, o.payment_provider, "
        "o.subtotal, o.discount, o.shipping_fee, o.total, o.currency, o.customer_note, "
        "o.shipping_address::text, "
        "to_char(o.placed_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(o.cancelled_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(o.delivered_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(o.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(o.updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "o.guest_email::text, o.guest_phone, "
        "COALESCE(u.full_name, o.shipping_address->>'recipient'), "
        "COALESCE(u.email::text, o.guest_email::text), "
        "COALESCE(u.phone, o.guest_phone, o.shipping_address->>'phone') "
        "FROM orders o LEFT JOIN users u ON u.id = o.user_id "
        "WHERE o.id = $1::uuid",
        1,
        params
    );

    if (header_result == NULL) {
        return NULL;
    }

    if (!cc_db_result_ok(header_result)) {
        if (out_error != NULL) {
            *out_error = header_result;
        } else {
            PQclear(header_result);
        }
        return NULL;
    }

    if (PQntuples(header_result) != 1) {
        PQclear(header_result);
        return NULL;
    }

    if (out_found != NULL) {
        *out_found = 1;
    }

    json_object *order = order_header_json(header_result, 0);
    PQclear(header_result);

    if (order == NULL) {
        return NULL;
    }

    PGresult *item_result = cc_db_exec(
        db,
        "SELECT id::text, variant_id::text, product_name, variant_name, sku, quantity, "
        "unit_price, line_total, batch_allocations::text, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM order_items WHERE order_id = $1::uuid ORDER BY created_at, id",
        1,
        params
    );

    if (item_result == NULL) {
        json_object_put(order);
        return NULL;
    }

    if (!cc_db_result_ok(item_result)) {
        if (out_error != NULL) {
            *out_error = item_result;
        } else {
            PQclear(item_result);
        }
        json_object_put(order);
        return NULL;
    }

    json_object *items = json_object_new_array();
    long long item_count = 0;

    if (items == NULL) {
        PQclear(item_result);
        json_object_put(order);
        return NULL;
    }

    for (int row = 0; row < PQntuples(item_result); ++row) {
        json_object *item = json_object_new_object();

        if (item == NULL) {
            continue;
        }

        if (!PQgetisnull(item_result, row, 5)) {
            item_count += strtoll(PQgetvalue(item_result, row, 5), NULL, 10);
        }

        cc_api_add_pg_string(item, "id", item_result, row, 0);
        cc_api_add_pg_string(item, "variant_id", item_result, row, 1);
        cc_api_add_pg_string(item, "product_name", item_result, row, 2);
        cc_api_add_pg_string(item, "variant_name", item_result, row, 3);
        cc_api_add_pg_string(item, "sku", item_result, row, 4);
        cc_api_add_pg_int64(item, "quantity", item_result, row, 5);
        cc_api_add_pg_int64(item, "unit_price", item_result, row, 6);
        cc_api_add_pg_int64(item, "line_total", item_result, row, 7);
        json_object_object_add(item, "batch_allocations", cc_api_parse_jsonb(item_result, row, 8));
        cc_api_add_pg_string(item, "created_at", item_result, row, 9);

        json_object_array_add(items, item);
    }

    PQclear(item_result);
    json_object_object_add(order, "items", items);
    json_object_object_add(order, "items_count", json_object_new_int64(item_count));

    PGresult *history_result = cc_db_exec(
        db,
        "SELECT id::text, from_status, to_status, note, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM order_status_history WHERE order_id = $1::uuid ORDER BY created_at, id",
        1,
        params
    );

    if (history_result == NULL) {
        json_object_put(order);
        return NULL;
    }

    if (!cc_db_result_ok(history_result)) {
        if (out_error != NULL) {
            *out_error = history_result;
        } else {
            PQclear(history_result);
        }
        json_object_put(order);
        return NULL;
    }

    json_object *history = json_object_new_array();

    if (history == NULL) {
        PQclear(history_result);
        json_object_put(order);
        return NULL;
    }

    for (int row = 0; row < PQntuples(history_result); ++row) {
        json_object *event = json_object_new_object();

        if (event == NULL) {
            continue;
        }

        cc_api_add_pg_string(event, "id", history_result, row, 0);
        cc_api_add_pg_string(event, "from_status", history_result, row, 1);
        cc_api_add_pg_string(event, "to_status", history_result, row, 2);
        cc_api_add_pg_string(event, "note", history_result, row, 3);
        cc_api_add_pg_string(event, "created_at", history_result, row, 4);
        json_object_array_add(history, event);
    }

    PQclear(history_result);
    json_object_object_add(order, "status_history", history);

    PGresult *payment_result = cc_db_exec(
        db,
        "SELECT id::text, provider, provider_txn_id, amount, status, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM payments WHERE order_id = $1::uuid ORDER BY created_at DESC, id",
        1,
        params
    );

    if (payment_result == NULL) {
        json_object_put(order);
        return NULL;
    }

    if (!cc_db_result_ok(payment_result)) {
        if (out_error != NULL) {
            *out_error = payment_result;
        } else {
            PQclear(payment_result);
        }
        json_object_put(order);
        return NULL;
    }

    json_object *payments = json_object_new_array();

    if (payments == NULL) {
        PQclear(payment_result);
        json_object_put(order);
        return NULL;
    }

    for (int row = 0; row < PQntuples(payment_result); ++row) {
        json_object *payment = json_object_new_object();

        if (payment == NULL) {
            continue;
        }

        cc_api_add_pg_string(payment, "id", payment_result, row, 0);
        cc_api_add_pg_string(payment, "provider", payment_result, row, 1);
        cc_api_add_pg_string(payment, "provider_txn_id", payment_result, row, 2);
        cc_api_add_pg_int64(payment, "amount", payment_result, row, 3);
        cc_api_add_pg_string(payment, "status", payment_result, row, 4);
        cc_api_add_pg_string(payment, "created_at", payment_result, row, 5);
        cc_api_add_pg_string(payment, "updated_at", payment_result, row, 6);
        json_object_array_add(payments, payment);
    }

    PQclear(payment_result);
    json_object_object_add(order, "payments", payments);

    return order;
}

static int send_order_json(
    struct mg_connection *conn,
    cc_db *db,
    const char *order_id,
    int status
)
{
    int found = 0;
    PGresult *error_result = NULL;
    json_object *order = cc_commerce_order_json(db, order_id, &found, &error_result);

    if (error_result != NULL) {
        const int sent = cc_api_send_db_error(conn, "order load", error_result, db);
        PQclear(error_result);
        return sent;
    }

    if (order == NULL || !found) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the order.");
    }

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(order);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the order.");
    }

    json_object_object_add(root, "order", order);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, status, body);
    json_object_put(root);
    return sent;
}

static int send_stock_conflict(struct mg_connection *conn, const PGresult *items)
{
    json_object *root = json_object_new_object();
    json_object *error = json_object_new_object();
    json_object *conflicts = json_object_new_array();

    if (root == NULL || error == NULL || conflicts == NULL) {
        json_object_put(root);
        json_object_put(error);
        json_object_put(conflicts);
        return cc_http_send_error(
            conn,
            409,
            "OUT_OF_STOCK",
            "One or more items are out of stock."
        );
    }

    for (int row = 0; items != NULL && row < PQntuples(items); ++row) {
        const long long quantity = PQgetisnull(items, row, 6)
            ? 0
            : strtoll(PQgetvalue(items, row, 6), NULL, 10);
        const long long stock = PQgetisnull(items, row, 8)
            ? 0
            : strtoll(PQgetvalue(items, row, 8), NULL, 10);

        if (quantity <= stock) {
            continue;
        }

        json_object *entry = json_object_new_object();

        if (entry == NULL) {
            continue;
        }

        cc_api_add_pg_string(entry, "variant_id", items, row, 1);
        cc_api_add_pg_string(entry, "product_name", items, row, 3);
        cc_api_add_pg_string(entry, "variant_name", items, row, 4);
        json_object_object_add(entry, "requested_quantity", json_object_new_int64(quantity));
        json_object_object_add(entry, "available_quantity", json_object_new_int64(stock));
        json_object_array_add(conflicts, entry);
    }

    json_object_object_add(error, "code", json_object_new_string("OUT_OF_STOCK"));
    json_object_object_add(
        error,
        "message",
        json_object_new_string("One or more items no longer have enough stock.")
    );
    json_object_object_add(error, "items", conflicts);
    json_object_object_add(root, "error", error);

    char request_id[65];
    cc_http_request_id(conn, request_id, sizeof request_id);
    json_object_object_add(root, "request_id", json_object_new_string(request_id));

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 409, body);
    json_object_put(root);
    return sent;
}

static int replay_order_by_idempotency(
    struct mg_connection *conn,
    cc_db *db,
    const char *key,
    const char *user_id,
    const char *guest_hash
)
{
    const char *params[1] = { key };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text, user_id::text, guest_token_hash, status "
        "FROM orders WHERE idempotency_key = $1",
        1,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "idempotency lookup", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return 0;
    }

    const char *row_user_id = PQgetisnull(result, 0, 1) ? NULL : PQgetvalue(result, 0, 1);
    const char *row_guest_hash = PQgetisnull(result, 0, 2) ? NULL : PQgetvalue(result, 0, 2);

    if (!order_owner_matches(row_user_id, row_guest_hash, user_id, guest_hash)) {
        PQclear(result);
        return cc_http_send_error(
            conn,
            409,
            "IDEMPOTENCY_KEY_REUSED",
            "This idempotency key belongs to another order."
        );
    }

    char order_id[40];
    (void)cc_strlcpy(order_id, PQgetvalue(result, 0, 0), sizeof order_id);
    PQclear(result);

    return send_order_json(conn, db, order_id, 200);
}

static int allocate_order_item(
    cc_db *db,
    const char *order_id,
    const PGresult *items,
    int row,
    PGresult **out_error
)
{
    *out_error = NULL;

    const char *variant_id = PQgetvalue(items, row, 1);
    const char *product_id = PQgetvalue(items, row, 2);
    const char *product_name = PQgetvalue(items, row, 3);
    const char *variant_name = PQgetvalue(items, row, 4);
    const char *sku = PQgetvalue(items, row, 5);
    const long long quantity = PQgetisnull(items, row, 6)
        ? 0
        : strtoll(PQgetvalue(items, row, 6), NULL, 10);
    const long long unit_price = PQgetisnull(items, row, 7)
        ? 0
        : strtoll(PQgetvalue(items, row, 7), NULL, 10);

    if (quantity <= 0 || quantity > CC_ORDER_MAX_QUANTITY || unit_price < 0
        || unit_price > LLONG_MAX / quantity) {
        return 3;
    }

    const long long line_total = unit_price * quantity;
    const char *batch_params[1] = { variant_id };
    PGresult *batch_result = cc_db_exec(
        db,
        "SELECT id::text, batch_no, to_char(expiry_date, 'YYYY-MM-DD'), qty_remaining "
        "FROM inventory_batches WHERE variant_id = $1::uuid AND qty_remaining > 0 "
        "AND (expiry_date IS NULL OR expiry_date >= CURRENT_DATE) "
        "ORDER BY expiry_date NULLS LAST, id FOR UPDATE",
        1,
        batch_params
    );

    if (batch_result == NULL) {
        return 2;
    }

    if (!cc_db_result_ok(batch_result)) {
        *out_error = batch_result;
        return 2;
    }

    json_object *allocations = json_object_new_array();

    if (allocations == NULL) {
        PQclear(batch_result);
        return 3;
    }

    long long remaining = quantity;
    int shortage = 0;

    for (int batch_row = 0; batch_row < PQntuples(batch_result) && remaining > 0; ++batch_row) {
        const long long available = PQgetisnull(batch_result, batch_row, 3)
            ? 0
            : strtoll(PQgetvalue(batch_result, batch_row, 3), NULL, 10);

        if (available <= 0) {
            continue;
        }

        const long long allocated = remaining < available ? remaining : available;
        const char *batch_id = PQgetvalue(batch_result, batch_row, 0);

        char allocated_text[32];
        (void)snprintf(allocated_text, sizeof allocated_text, "%lld", allocated);

        const char *update_params[2] = { batch_id, allocated_text };
        PGresult *update_result = cc_db_exec(
            db,
            "UPDATE inventory_batches SET qty_remaining = qty_remaining - $2::int "
            "WHERE id = $1::uuid AND qty_remaining >= $2::int",
            2,
            update_params
        );

        if (update_result == NULL || !cc_db_result_ok(update_result)) {
            if (update_result != NULL) {
                PQclear(update_result);
            }
            json_object_put(allocations);
            PQclear(batch_result);
            return 2;
        }

        const int changed = strcmp(PQcmdTuples(update_result), "1") == 0;
        PQclear(update_result);

        if (!changed) {
            shortage = 1;
            break;
        }

        char movement_text[32];
        (void)snprintf(movement_text, sizeof movement_text, "-%lld", allocated);
        const char *movement_params[4] = {
            variant_id,
            batch_id,
            movement_text,
            order_id
        };
        PGresult *movement_result = cc_db_exec(
            db,
            "INSERT INTO inventory_movements "
            "(variant_id, batch_id, type, quantity, reference_type, reference_id, reason) "
            "VALUES ($1::uuid, $2::uuid, 'sale', $3::int, 'order', $4::uuid, 'checkout')",
            4,
            movement_params
        );

        if (movement_result == NULL || !cc_db_result_ok(movement_result)) {
            if (movement_result != NULL) {
                PQclear(movement_result);
            }
            json_object_put(allocations);
            PQclear(batch_result);
            return 2;
        }

        PQclear(movement_result);

        json_object *entry = json_object_new_object();

        if (entry != NULL) {
            cc_api_add_pg_string(entry, "batch_id", batch_result, batch_row, 0);
            cc_api_add_pg_string(entry, "batch_no", batch_result, batch_row, 1);
            json_object_object_add(
                entry,
                "quantity",
                json_object_new_int64(allocated)
            );
            json_object *expiry = cc_api_pg_string(batch_result, batch_row, 2);
            json_object_object_add(entry, "expiry_date", expiry);
            json_object_array_add(allocations, entry);
        }

        remaining -= allocated;
    }

    PQclear(batch_result);

    if (remaining > 0 || shortage) {
        json_object_put(allocations);
        return 1;
    }

    const char *allocation_text = json_object_to_json_string_ext(
        allocations,
        JSON_C_TO_STRING_PLAIN
    );

    char quantity_text[32];
    char price_text[32];
    char line_text[32];
    (void)snprintf(quantity_text, sizeof quantity_text, "%lld", quantity);
    (void)snprintf(price_text, sizeof price_text, "%lld", unit_price);
    (void)snprintf(line_text, sizeof line_text, "%lld", line_total);

    const char *item_params[9] = {
        order_id,
        variant_id,
        product_name,
        variant_name,
        sku,
        quantity_text,
        price_text,
        line_text,
        allocation_text
    };

    PGresult *item_result = cc_db_exec(
        db,
        "INSERT INTO order_items "
        "(order_id, variant_id, product_name, variant_name, sku, quantity, unit_price, "
        "line_total, batch_allocations) "
        "VALUES ($1::uuid, $2::uuid, $3, $4, $5, $6::int, $7::bigint, $8::bigint, "
        "$9::jsonb)",
        9,
        item_params
    );

    json_object_put(allocations);

    if (item_result == NULL || !cc_db_result_ok(item_result)) {
        if (item_result != NULL) {
            *out_error = item_result;
        }
        return 2;
    }

    PQclear(item_result);

    const char *sold_params[2] = { product_id, quantity_text };
    PGresult *sold_result = cc_db_exec(
        db,
        "UPDATE products SET sold_count = sold_count + $2::int WHERE id = $1::uuid",
        2,
        sold_params
    );

    if (sold_result == NULL || !cc_db_result_ok(sold_result)) {
        if (sold_result != NULL) {
            *out_error = sold_result;
        }
        return 2;
    }

    PQclear(sold_result);
    return 0;
}

int cc_commerce_restock_order(
    cc_db *db,
    const char *order_id,
    const char *reason,
    const char *actor_id
)
{
    const char *params[1] = { order_id };
    PGresult *item_result = cc_db_exec(
        db,
        "SELECT variant_id::text, batch_allocations::text "
        "FROM order_items WHERE order_id = $1::uuid FOR UPDATE",
        1,
        params
    );

    if (item_result == NULL) {
        return -1;
    }

    if (!cc_db_result_ok(item_result)) {
        PQclear(item_result);
        return -1;
    }

    for (int row = 0; row < PQntuples(item_result); ++row) {
        if (PQgetisnull(item_result, row, 0) || PQgetisnull(item_result, row, 1)) {
            continue;
        }

        const char *variant_id = PQgetvalue(item_result, row, 0);
        json_object *allocations = json_tokener_parse(PQgetvalue(item_result, row, 1));

        if (allocations == NULL || !json_object_is_type(allocations, json_type_array)) {
            json_object_put(allocations);
            PQclear(item_result);
            return -1;
        }

        const size_t count = json_object_array_length(allocations);

        for (size_t index = 0; index < count; ++index) {
            json_object *entry = json_object_array_get_idx(allocations, index);
            json_object *batch_value = NULL;
            json_object *quantity_value = NULL;

            if (entry == NULL
                || !json_object_object_get_ex(entry, "batch_id", &batch_value)
                || batch_value == NULL
                || !json_object_is_type(batch_value, json_type_string)
                || !json_object_object_get_ex(entry, "quantity", &quantity_value)
                || quantity_value == NULL
                || !json_object_is_type(quantity_value, json_type_int)) {
                continue;
            }

            const long long quantity = (long long)json_object_get_int64(quantity_value);

            if (quantity <= 0) {
                continue;
            }

            char quantity_text[32];
            (void)snprintf(quantity_text, sizeof quantity_text, "%lld", quantity);

            const char *batch_id = json_object_get_string(batch_value);
            const char *restore_params[2] = { batch_id, quantity_text };
            PGresult *restore_result = cc_db_exec(
                db,
                "UPDATE inventory_batches SET qty_remaining = qty_remaining + $2::int "
                "WHERE id = $1::uuid",
                2,
                restore_params
            );

            if (restore_result == NULL || !cc_db_result_ok(restore_result)) {
                if (restore_result != NULL) {
                    PQclear(restore_result);
                }
                json_object_put(allocations);
                PQclear(item_result);
                return -1;
            }

            const int restored = strcmp(PQcmdTuples(restore_result), "1") == 0;
            PQclear(restore_result);

            if (!restored) {
                json_object_put(allocations);
                PQclear(item_result);
                return -1;
            }

            const char *movement_params[6] = {
                variant_id,
                batch_id,
                quantity_text,
                order_id,
                reason != NULL ? reason : "restock",
                actor_id
            };
            PGresult *movement_result = cc_db_exec(
                db,
                "INSERT INTO inventory_movements "
                "(variant_id, batch_id, type, quantity, reference_type, reference_id, "
                "reason, actor_id) "
                "VALUES ($1::uuid, $2::uuid, 'return', $3::int, 'order', $4::uuid, $5, "
                "$6::uuid)",
                6,
                movement_params
            );

            if (movement_result == NULL || !cc_db_result_ok(movement_result)) {
                if (movement_result != NULL) {
                    PQclear(movement_result);
                }
                json_object_put(allocations);
                PQclear(item_result);
                return -1;
            }

            PQclear(movement_result);
        }

        json_object_put(allocations);
    }

    PQclear(item_result);
    return 0;
}

static int handle_checkout_validate(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    char payment_method[32];
    const int payment_status = parse_payment_method(
        conn,
        body,
        payment_method,
        sizeof payment_method
    );

    if (payment_status != 0) {
        json_object_put(body);
        return payment_status;
    }

    char coupon_code[CC_ORDER_MAX_COUPON + 1];
    const int coupon_status = parse_coupon_code(
        conn,
        body,
        coupon_code,
        sizeof coupon_code
    );

    if (coupon_status != 0) {
        json_object_put(body);
        return coupon_status;
    }

    char user_id[40];
    const int auth_status = cc_cart_optional_user(conn, config, user_id, sizeof user_id);

    if (auth_status != 0) {
        json_object_put(body);
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        json_object_put(body);
        return send_db_unavailable(conn);
    }

    json_object *snapshot = NULL;
    char guest_email[256];
    char guest_phone[32];
    const int address_status = resolve_address_snapshot(
        conn,
        &db,
        user_id,
        body,
        &snapshot,
        guest_email,
        sizeof guest_email,
        guest_phone,
        sizeof guest_phone
    );

    json_object_put(body);

    if (address_status != 0) {
        cc_db_close(&db);
        return address_status;
    }

    const char *division = snapshot_text(snapshot, "division");
    const char *district = snapshot_text(snapshot, "district");

    json_object *issues = json_object_new_array();
    json_object *root = json_object_new_object();
    json_object *cart = NULL;
    long long subtotal = 0;
    long long discount = 0;
    long long shipping_fee = 0;
    long long total = 0;
    int free_shipping = 0;

    if (issues == NULL || root == NULL) {
        json_object_put(issues);
        json_object_put(root);
        json_object_put(snapshot);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not validate checkout.");
    }

    cc_cart_ref cart_ref;
    const int resolve_status = cc_cart_resolve(conn, config, &db, 0, &cart_ref, NULL, 0);

    if (resolve_status != 0 && resolve_status != 1) {
        json_object_put(issues);
        json_object_put(root);
        json_object_put(snapshot);
        cc_db_close(&db);
        return resolve_status;
    }

    if (resolve_status == 1) {
        json_object *issue = json_object_new_object();

        if (issue != NULL) {
            json_object_object_add(issue, "code", json_object_new_string("CART_EMPTY"));
            json_object_object_add(
                issue,
                "message",
                json_object_new_string("The cart is empty.")
            );
            json_object_array_add(issues, issue);
        }
    } else {
        int found = 0;
        PGresult *error_result = NULL;
        cart = cc_cart_json(&db, cart_ref.id, &found, &error_result);

        if (error_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "cart load", error_result, &db);
            PQclear(error_result);
            json_object_put(issues);
            json_object_put(root);
            json_object_put(snapshot);
            cc_db_close(&db);
            return sent;
        }

        if (cart == NULL || !found) {
            json_object_put(issues);
            json_object_put(root);
            json_object_put(snapshot);
            cc_db_close(&db);
            return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the cart.");
        }

        json_object *subtotal_value = NULL;

        if (json_object_object_get_ex(cart, "subtotal", &subtotal_value)
            && json_object_is_type(subtotal_value, json_type_int)) {
            subtotal = json_object_get_int64(subtotal_value);
        }

        json_object *items = NULL;

        if (json_object_object_get_ex(cart, "items", &items)
            && json_object_is_type(items, json_type_array)) {
            const size_t count = json_object_array_length(items);

            for (size_t index = 0; index < count; ++index) {
                json_object *item = json_object_array_get_idx(items, index);
                json_object *quantity_value = NULL;
                json_object *stock_value = NULL;

                if (item == NULL
                    || !json_object_object_get_ex(item, "quantity", &quantity_value)
                    || !json_object_object_get_ex(item, "stock", &stock_value)) {
                    continue;
                }

                const long long quantity = json_object_get_int64(quantity_value);
                const long long stock = json_object_get_int64(stock_value);

                if (quantity > stock) {
                    json_object *issue = json_object_new_object();

                    if (issue != NULL) {
                        json_object_object_add(
                            issue,
                            "code",
                            json_object_new_string("OUT_OF_STOCK")
                        );
                        json_object_object_add(
                            issue,
                            "message",
                            json_object_new_string("An item no longer has enough stock.")
                        );
                        json_object *variant_value = NULL;
                        if (json_object_object_get_ex(item, "variant_id", &variant_value)) {
                            json_object_object_add(
                                issue,
                                "variant_id",
                                json_object_get(variant_value)
                            );
                        }
                        json_object_object_add(
                            issue,
                            "requested_quantity",
                            json_object_new_int64(quantity)
                        );
                        json_object_object_add(
                            issue,
                            "available_quantity",
                            json_object_new_int64(stock)
                        );
                        json_object_array_add(issues, issue);
                    }
                }
            }
        }

        if (coupon_code[0] != '\0') {
            cc_coupon_apply coupon;
            const int coupon_result = apply_coupon(
                &db,
                coupon_code,
                user_id,
                guest_email,
                guest_phone,
                subtotal,
                &coupon
            );

            if (coupon_result != 0) {
                json_object_put(cart);
                json_object_put(issues);
                json_object_put(root);
                json_object_put(snapshot);
                cc_db_close(&db);
                return send_db_unavailable(conn);
            }

            if (coupon.valid) {
                discount = coupon.discount;
                free_shipping = coupon.free_shipping;
            } else {
                json_object *issue = json_object_new_object();

                if (issue != NULL) {
                    json_object_object_add(
                        issue,
                        "code",
                        json_object_new_string("INVALID_COUPON")
                    );
                    json_object_object_add(
                        issue,
                        "message",
                        json_object_new_string(coupon.message)
                    );
                    json_object_array_add(issues, issue);
                }
            }
        }
    }

    cc_shipping_settings settings;

    if (load_shipping_settings(&db, &settings) != 0) {
        json_object_put(cart);
        json_object_put(issues);
        json_object_put(root);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    shipping_fee = shipping_for(&settings, division, district, subtotal, free_shipping);

    if (cart == NULL) {
        shipping_fee = 0;
    }

    total = subtotal - discount + shipping_fee;

    if (total < 0) {
        total = 0;
    }

    json_object_object_add(
        root,
        "cart",
        cart != NULL ? cart : json_object_new_null()
    );
    json_object_object_add(root, "shipping_fee", json_object_new_int64(shipping_fee));
    json_object_object_add(root, "discount", json_object_new_int64(discount));
    json_object_object_add(root, "total", json_object_new_int64(total));
    json_object_object_add(root, "issues", issues);
    json_object_object_add(root, "currency", json_object_new_string("INR"));
    json_object_object_add(
        root,
        "free_shipping",
        json_object_new_boolean(free_shipping || shipping_fee == 0)
    );

    json_object_put(snapshot);
    cc_db_close(&db);

    const char *response_body = json_object_to_json_string_ext(
        root,
        JSON_C_TO_STRING_PLAIN
    );
    const int sent = cc_http_send_json(conn, 200, response_body);
    json_object_put(root);
    return sent;
}

static int parse_customer_note(
    struct mg_connection *conn,
    json_object *body,
    char *out,
    size_t out_size
)
{
    const char *value = NULL;
    const int kind = cc_api_json_field_string(body, "customer_note", &value);

    out[0] = '\0';

    if (kind == 0 || kind == 2) {
        return 0;
    }
    if (kind == -1) {
        return send_validation_error(conn, "customer_note has an invalid type.");
    }
    if (value == NULL || cc_text_is_blank(value)) {
        return 0;
    }
    if (cc_strlcpy(out, value, out_size) >= out_size) {
        return send_validation_error(conn, "customer_note is too long.");
    }

    cc_trim_whitespace(out);

    if (!cc_validate_text(out, 1, CC_ORDER_MAX_NOTE)) {
        return send_validation_error(conn, "customer_note is too long.");
    }

    return 0;
}

static int handle_create_order(struct mg_connection *conn, const cc_config *config)
{
    const char *idempotency_header = mg_get_header(conn, "Idempotency-Key");
    char idempotency_key[CC_ORDER_MAX_IDEMPOTENCY + 1];

    if (idempotency_header == NULL || idempotency_header[0] == '\0'
        || cc_strlcpy(idempotency_key, idempotency_header, sizeof idempotency_key)
               >= sizeof idempotency_key) {
        return cc_http_send_error(
            conn,
            400,
            "IDEMPOTENCY_KEY_REQUIRED",
            "Provide an Idempotency-Key header of at most 128 characters."
        );
    }

    cc_trim_whitespace(idempotency_key);

    if (idempotency_key[0] == '\0') {
        return cc_http_send_error(
            conn,
            400,
            "IDEMPOTENCY_KEY_REQUIRED",
            "Provide an Idempotency-Key header of at most 128 characters."
        );
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    char payment_method[32];
    const int payment_status = parse_payment_method(
        conn,
        body,
        payment_method,
        sizeof payment_method
    );

    if (payment_status != 0) {
        json_object_put(body);
        return payment_status;
    }

    char coupon_code[CC_ORDER_MAX_COUPON + 1];
    const int coupon_status = parse_coupon_code(
        conn,
        body,
        coupon_code,
        sizeof coupon_code
    );

    if (coupon_status != 0) {
        json_object_put(body);
        return coupon_status;
    }

    char customer_note[2001];
    const int note_status = parse_customer_note(
        conn,
        body,
        customer_note,
        sizeof customer_note
    );

    if (note_status != 0) {
        json_object_put(body);
        return note_status;
    }

    char user_id[40];
    char guest_hash[CC_CART_HASH_SIZE];
    const int auth_status = request_order_identity(
        conn,
        config,
        user_id,
        sizeof user_id,
        guest_hash,
        sizeof guest_hash
    );

    if (auth_status != 0) {
        json_object_put(body);
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        json_object_put(body);
        return send_db_unavailable(conn);
    }

    const int replayed = replay_order_by_idempotency(
        conn,
        &db,
        idempotency_key,
        user_id,
        guest_hash
    );

    if (replayed != 0) {
        json_object_put(body);
        cc_db_close(&db);
        return replayed;
    }

    json_object *snapshot = NULL;
    char guest_email[256];
    char guest_phone[32];
    const int address_status = resolve_address_snapshot(
        conn,
        &db,
        user_id,
        body,
        &snapshot,
        guest_email,
        sizeof guest_email,
        guest_phone,
        sizeof guest_phone
    );

    json_object_put(body);

    if (address_status != 0) {
        cc_db_close(&db);
        return address_status;
    }

    if (user_id[0] == '\0'
        && (guest_email[0] == '\0' || guest_phone[0] == '\0')) {
        json_object_put(snapshot);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            400,
            "GUEST_CONTACT_REQUIRED",
            "Guest checkout requires an email address and phone number."
        );
    }

    cc_cart_ref cart_ref;
    const int resolve_status = cc_cart_resolve(conn, config, &db, 0, &cart_ref, NULL, 0);

    if (resolve_status != 0) {
        json_object_put(snapshot);
        cc_db_close(&db);
        if (resolve_status == 1) {
            return cc_http_send_error(conn, 409, "CART_EMPTY", "The cart is empty.");
        }
        return resolve_status;
    }

    if (transaction_begin(&db) != 0) {
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const char *cart_params[1] = { cart_ref.id };
    PGresult *cart_result = cc_db_exec(
        &db,
        "SELECT id::text, user_id::text, status FROM carts "
        "WHERE id = $1::uuid FOR UPDATE",
        1,
        cart_params
    );

    if (cart_result == NULL || !cc_db_result_ok(cart_result)) {
        if (cart_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "checkout cart", cart_result, &db);
            PQclear(cart_result);
            transaction_rollback(&db);
            json_object_put(snapshot);
            cc_db_close(&db);
            return sent;
        }
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (PQntuples(cart_result) != 1
        || strcmp(PQgetvalue(cart_result, 0, 2), "active") != 0) {
        PQclear(cart_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return cc_http_send_error(conn, 409, "CART_EMPTY", "The cart is empty.");
    }

    const char *cart_user = PQgetisnull(cart_result, 0, 1)
        ? NULL
        : PQgetvalue(cart_result, 0, 1);

    if ((user_id[0] != '\0' && (cart_user == NULL || strcmp(cart_user, user_id) != 0))
        || (user_id[0] == '\0' && cart_user != NULL)) {
        PQclear(cart_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return cc_http_send_error(conn, 409, "CART_OWNER_MISMATCH", "The cart owner changed.");
    }

    PQclear(cart_result);

    const char *cart_items_params[2] = { cart_ref.id, "500" };

    PGresult *item_result = cc_db_exec(
        &db,
        "SELECT ci.id::text, ci.variant_id::text, v.product_id::text, "
        "COALESCE(NULLIF(p.name_en, ''), p.name), v.name, v.sku, ci.quantity, "
        "COALESCE(v.price, p.price), "
        "COALESCE(("
        "SELECT SUM(b.qty_remaining) FROM inventory_batches b "
        "WHERE b.variant_id = v.id "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint, "
        "v.is_active, p.status, (p.deleted_at IS NULL) "
        "FROM cart_items ci "
        "JOIN product_variants v ON v.id = ci.variant_id "
        "JOIN products p ON p.id = v.product_id "
        "WHERE ci.cart_id = $1::uuid "
        "ORDER BY ci.created_at, ci.id "
        "LIMIT $2::int FOR UPDATE OF ci, v",
        2,
        cart_items_params
    );

    if (item_result == NULL || !cc_db_result_ok(item_result)) {
        if (item_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "checkout items", item_result, &db);
            PQclear(item_result);
            transaction_rollback(&db);
            json_object_put(snapshot);
            cc_db_close(&db);
            return sent;
        }
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (PQntuples(item_result) == 0) {
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return cc_http_send_error(conn, 409, "CART_EMPTY", "The cart is empty.");
    }

    if (PQntuples(item_result) >= CC_ORDER_ITEM_LIMIT) {
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            409,
            "CART_TOO_LARGE",
            "The cart has too many different items."
        );
    }

    long long subtotal = 0;
    int unavailable = 0;

    for (int row = 0; row < PQntuples(item_result); ++row) {
        const long long quantity = PQgetisnull(item_result, row, 6)
            ? 0
            : strtoll(PQgetvalue(item_result, row, 6), NULL, 10);
        const long long price = PQgetisnull(item_result, row, 7)
            ? 0
            : strtoll(PQgetvalue(item_result, row, 7), NULL, 10);
        const int active = cc_api_pg_bool(item_result, row, 9);
        const int not_deleted = cc_api_pg_bool(item_result, row, 11);

        if (!active || !not_deleted || strcmp(PQgetvalue(item_result, row, 10), "active") != 0) {
            unavailable = 1;
            break;
        }

        if (quantity <= 0 || quantity > CC_ORDER_MAX_QUANTITY || price < 0
            || price > LLONG_MAX / quantity
            || subtotal > LLONG_MAX - (price * quantity)) {
            unavailable = 1;
            break;
        }

        subtotal += price * quantity;
    }

    if (unavailable) {
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            409,
            "PRODUCT_UNAVAILABLE",
            "One or more products are no longer available."
        );
    }

    cc_coupon_apply coupon;
    memset(&coupon, 0, sizeof coupon);

    if (coupon_code[0] != '\0') {
        const int coupon_result = apply_coupon(
            &db,
            coupon_code,
            user_id,
            guest_email,
            guest_phone,
            subtotal,
            &coupon
        );

        if (coupon_result != 0) {
            PQclear(item_result);
            transaction_rollback(&db);
            json_object_put(snapshot);
            cc_db_close(&db);
            return send_db_unavailable(conn);
        }

        if (!coupon.valid) {
            PQclear(item_result);
            transaction_rollback(&db);
            json_object_put(snapshot);
            cc_db_close(&db);
            return cc_http_send_error(conn, 400, "COUPON_INVALID", coupon.message);
        }
    }

    cc_shipping_settings settings;

    if (load_shipping_settings(&db, &settings) != 0) {
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const char *division = snapshot_text(snapshot, "division");
    const char *district = snapshot_text(snapshot, "district");

    const long long shipping_fee = shipping_for(
        &settings,
        division,
        district,
        subtotal,
        coupon.valid ? coupon.free_shipping : 0
    );
    const long long discount = coupon.valid ? coupon.discount : 0;
    const long long total = subtotal - discount + shipping_fee;

    PGresult *number_result = cc_db_exec(
        &db,
        "SELECT 'PA-' || to_char(now(), 'YYMMDD') || '-' || "
        "lpad(nextval('order_number_seq')::text, 4, '0')",
        0,
        NULL
    );

    if (number_result == NULL || !cc_db_result_ok(number_result)
        || PQntuples(number_result) != 1) {
        if (number_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "order number", number_result, &db);
            PQclear(number_result);
            transaction_rollback(&db);
            PQclear(item_result);
            json_object_put(snapshot);
            cc_db_close(&db);
            return sent;
        }
        transaction_rollback(&db);
        PQclear(item_result);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    char order_number[40];
    (void)cc_strlcpy(order_number, PQgetvalue(number_result, 0, 0), sizeof order_number);
    PQclear(number_result);

    char subtotal_text[32];
    char discount_text[32];
    char shipping_text[32];
    char total_text[32];
    (void)snprintf(subtotal_text, sizeof subtotal_text, "%lld", subtotal);
    (void)snprintf(discount_text, sizeof discount_text, "%lld", discount);
    (void)snprintf(shipping_text, sizeof shipping_text, "%lld", shipping_fee);
    (void)snprintf(total_text, sizeof total_text, "%lld", total);

    const char *address_text = json_object_to_json_string_ext(
        snapshot,
        JSON_C_TO_STRING_PLAIN
    );

    const char *order_params[13] = {
        order_number,
        user_id[0] != '\0' ? user_id : NULL,
        user_id[0] == '\0' && guest_email[0] != '\0' ? guest_email : NULL,
        user_id[0] == '\0' && guest_phone[0] != '\0' ? guest_phone : NULL,
        user_id[0] == '\0' && guest_hash[0] != '\0' ? guest_hash : NULL,
        subtotal_text,
        discount_text,
        shipping_text,
        total_text,
        address_text,
        customer_note[0] != '\0' ? customer_note : NULL,
        coupon.valid ? coupon.id : NULL,
        idempotency_key
    };

    PGresult *insert_result = cc_db_exec(
        &db,
        "INSERT INTO orders "
        "(order_number, user_id, guest_email, guest_phone, guest_token_hash, status, "
        "payment_status, payment_provider, subtotal, discount, shipping_fee, total, "
        "shipping_address, customer_note, coupon_id, idempotency_key, placed_at) "
        "VALUES ($1, $2::uuid, $3::citext, $4, $5, 'pending', 'unpaid', 'cod', "
        "$6::bigint, $7::bigint, $8::bigint, $9::bigint, $10::jsonb, $11, "
        "$12::uuid, $13, now()) "
        "RETURNING id::text",
        13,
        order_params
    );

    if (insert_result == NULL) {
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(insert_result)) {
        char sqlstate_copy[8];
        const char *sqlstate = cc_db_sqlstate(insert_result);
        sqlstate_copy[0] = '\0';

        if (sqlstate != NULL) {
            (void)cc_strlcpy(sqlstate_copy, sqlstate, sizeof sqlstate_copy);
        }

        PQclear(insert_result);
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);

        if (sqlstate_copy[0] != '\0' && strcmp(sqlstate_copy, "23505") == 0) {
            const int replay = replay_order_by_idempotency(
                conn,
                &db,
                idempotency_key,
                user_id,
                guest_hash
            );

            if (replay != 0) {
                cc_db_close(&db);
                return replay;
            }
        }

        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            409,
            "ORDER_CONFLICT",
            "The order could not be created. Please retry."
        );
    }

    char order_id[40];
    (void)cc_strlcpy(order_id, PQgetvalue(insert_result, 0, 0), sizeof order_id);
    PQclear(insert_result);

    const char *payment_params[2] = { order_id, total_text };
    PGresult *payment_result = cc_db_exec(
        &db,
        "INSERT INTO payments (order_id, provider, amount, status) "
        "VALUES ($1::uuid, 'cod', $2::bigint, 'pending')",
        2,
        payment_params
    );

    if (payment_result == NULL || !cc_db_result_ok(payment_result)) {
        if (payment_result != NULL) {
            PQclear(payment_result);
        }
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(payment_result);

    int stock_shortage = 0;
    int allocation_failed = 0;
    PGresult *allocation_error = NULL;

    for (int row = 0; row < PQntuples(item_result); ++row) {
        const int allocation_status = allocate_order_item(
            &db,
            order_id,
            item_result,
            row,
            &allocation_error
        );

        if (allocation_status == 1) {
            stock_shortage = 1;
            break;
        }
        if (allocation_status == 2) {
            allocation_failed = 1;
            break;
        }
        if (allocation_status != 0) {
            allocation_failed = 1;
            break;
        }
    }

    if (allocation_error != NULL) {
        const int sent = cc_api_send_db_error(conn, "order allocation", allocation_error, &db);
        PQclear(allocation_error);
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return sent;
    }

    if (allocation_failed) {
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not reserve inventory for the order."
        );
    }

    if (stock_shortage) {
        const int sent = send_stock_conflict(conn, item_result);
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return sent;
    }

    if (coupon.valid) {
        const char *redemption_params[4] = {
            coupon.id,
            user_id[0] != '\0' ? user_id : NULL,
            order_id,
            discount_text
        };
        PGresult *redemption_result = cc_db_exec(
            &db,
            "INSERT INTO coupon_redemptions (coupon_id, user_id, order_id, discount_amount) "
            "VALUES ($1::uuid, $2::uuid, $3::uuid, $4::bigint)",
            4,
            redemption_params
        );

        if (redemption_result == NULL || !cc_db_result_ok(redemption_result)) {
            if (redemption_result != NULL) {
                PQclear(redemption_result);
            }
            PQclear(item_result);
            transaction_rollback(&db);
            json_object_put(snapshot);
            cc_db_close(&db);
            return send_db_unavailable(conn);
        }

        PQclear(redemption_result);
    }

    PGresult *clear_result = cc_db_exec(
        &db,
        "DELETE FROM cart_items WHERE cart_id = $1::uuid",
        1,
        cart_params
    );

    if (clear_result == NULL || !cc_db_result_ok(clear_result)) {
        if (clear_result != NULL) {
            PQclear(clear_result);
        }
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(clear_result);

    PGresult *convert_result = cc_db_exec(
        &db,
        "UPDATE carts SET status = 'converted' WHERE id = $1::uuid",
        1,
        cart_params
    );

    if (convert_result == NULL || !cc_db_result_ok(convert_result)) {
        if (convert_result != NULL) {
            PQclear(convert_result);
        }
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(convert_result);

    const char *history_params[4] = {
        order_id,
        NULL,
        "pending",
        "Order placed"
    };
    PGresult *history_result = cc_db_exec(
        &db,
        "INSERT INTO order_status_history (order_id, from_status, to_status, note) "
        "VALUES ($1::uuid, $2, $3, $4)",
        4,
        history_params
    );

    if (history_result == NULL || !cc_db_result_ok(history_result)) {
        if (history_result != NULL) {
            PQclear(history_result);
        }
        PQclear(item_result);
        transaction_rollback(&db);
        json_object_put(snapshot);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(history_result);
    PQclear(item_result);
    json_object_put(snapshot);

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const int sent = send_order_json(conn, &db, order_id, 201);
    cc_db_close(&db);
    return sent;
}

static int handle_get_order(
    struct mg_connection *conn,
    const cc_config *config,
    const char *order_id
)
{
    if (!cc_validate_uuid(order_id)) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    char user_id[40];
    char guest_hash[CC_CART_HASH_SIZE];
    const int auth_status = request_order_identity(
        conn,
        config,
        user_id,
        sizeof user_id,
        guest_hash,
        sizeof guest_hash
    );

    if (auth_status != 0) {
        return auth_status;
    }

    char email[256];
    char phone[32];
    email[0] = '\0';
    phone[0] = '\0';

    char query_value[256];
    int found = cc_api_query_param(conn, "email", query_value, sizeof query_value);

    if (found < 0) {
        return send_validation_error(conn, "email is too long.");
    }
    if (found == 1 && query_value[0] != '\0') {
        if (cc_normalize_email(query_value, email, sizeof email) != 0) {
            return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
        }
    }

    found = cc_api_query_param(conn, "phone", query_value, sizeof query_value);

    if (found < 0) {
        return send_validation_error(conn, "phone is too long.");
    }
    if (found == 1 && query_value[0] != '\0') {
        if (cc_normalize_phone(query_value, phone, sizeof phone) != 0) {
            return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
        }
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { order_id };
    PGresult *access_result = cc_db_exec(
        &db,
        "SELECT user_id::text, guest_token_hash, guest_email::text, guest_phone "
        "FROM orders WHERE id = $1::uuid",
        1,
        params
    );

    if (access_result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(access_result)) {
        const int sent = cc_api_send_db_error(conn, "order access", access_result, &db);
        PQclear(access_result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(access_result) != 1) {
        PQclear(access_result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    const char *row_user = PQgetisnull(access_result, 0, 0)
        ? NULL
        : PQgetvalue(access_result, 0, 0);
    const char *row_hash = PQgetisnull(access_result, 0, 1)
        ? NULL
        : PQgetvalue(access_result, 0, 1);
    const char *row_email = PQgetisnull(access_result, 0, 2)
        ? NULL
        : PQgetvalue(access_result, 0, 2);
    const char *row_phone = PQgetisnull(access_result, 0, 3)
        ? NULL
        : PQgetvalue(access_result, 0, 3);

    int allowed = order_owner_matches(row_user, row_hash, user_id, guest_hash);

    if (!allowed && email[0] != '\0' && row_email != NULL && cc_str_ieq(email, row_email)) {
        allowed = 1;
    }
    if (!allowed && phone[0] != '\0' && row_phone != NULL && strcmp(phone, row_phone) == 0) {
        allowed = 1;
    }

    PQclear(access_result);

    if (!allowed) {
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    const int sent = send_order_json(conn, &db, order_id, 200);
    cc_db_close(&db);
    return sent;
}

static int handle_track_order(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *order_value = NULL;
    const char *contact_value = NULL;
    const int order_kind = cc_api_json_field_string(body, "order_number", &order_value);
    const int contact_kind = cc_api_json_field_string(body, "contact", &contact_value);

    if (order_kind != 1 || order_value == NULL
        || contact_kind != 1 || contact_value == NULL) {
        json_object_put(body);
        return send_validation_error(
            conn,
            "order_number and contact (email or phone) are required."
        );
    }

    char order_number[41];
    char contact[256];

    if (cc_strlcpy(order_number, order_value, sizeof order_number) >= sizeof order_number
        || cc_strlcpy(contact, contact_value, sizeof contact) >= sizeof contact) {
        json_object_put(body);
        return send_validation_error(conn, "The tracking details are too long.");
    }

    cc_trim_whitespace(order_number);
    cc_trim_whitespace(contact);

    if (!cc_validate_text(order_number, 5, 40)
        || !cc_validate_text(contact, 3, 255)) {
        json_object_put(body);
        return send_validation_error(conn, "Enter a valid order number and contact.");
    }

    char email[256];
    char phone[32];
    email[0] = '\0';
    phone[0] = '\0';

    if (strchr(contact, '@') != NULL) {
        if (cc_normalize_email(contact, email, sizeof email) != 0) {
            json_object_put(body);
            return send_validation_error(conn, "Enter a valid email address or phone number.");
        }
    } else {
        if (cc_normalize_phone(contact, phone, sizeof phone) != 0) {
            json_object_put(body);
            return send_validation_error(conn, "Enter a valid email address or phone number.");
        }
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        json_object_put(body);
        return send_db_unavailable(conn);
    }

    const char *params[3] = {
        order_number,
        email[0] != '\0' ? email : NULL,
        phone[0] != '\0' ? phone : NULL
    };

    PGresult *result = cc_db_exec(
        &db,
        "SELECT o.id::text FROM orders o LEFT JOIN users u ON u.id = o.user_id "
        "WHERE upper(o.order_number) = upper($1) AND ("
        "  ($2::citext IS NOT NULL AND (u.email = $2::citext "
        "       OR o.guest_email = $2::citext)) "
        "  OR ($3::text IS NOT NULL AND (u.phone = $3 OR o.guest_phone = $3 "
        "       OR o.shipping_address->>'phone' = $3))"
        ") LIMIT 1",
        3,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "order track", result, &db);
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
            "ORDER_NOT_FOUND",
            "No order matched that order number and contact."
        );
    }

    char order_id[40];
    (void)cc_strlcpy(order_id, PQgetvalue(result, 0, 0), sizeof order_id);
    PQclear(result);

    const int sent = send_order_json(conn, &db, order_id, 200);
    cc_db_close(&db);
    return sent;
}

static int handle_cancel_order(
    struct mg_connection *conn,
    const cc_config *config,
    const char *order_id
)
{
    if (!cc_validate_uuid(order_id)) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    char user_id[40];
    char guest_hash[CC_CART_HASH_SIZE];
    const int auth_status = request_order_identity(
        conn,
        config,
        user_id,
        sizeof user_id,
        guest_hash,
        sizeof guest_hash
    );

    if (auth_status != 0) {
        return auth_status;
    }

    if (user_id[0] == '\0' && guest_hash[0] == '\0') {
        return cc_http_send_error(
            conn,
            401,
            "UNAUTHORIZED",
            "Sign in or provide the guest cart cookie to cancel this order."
        );
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    if (transaction_begin(&db) != 0) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const char *params[1] = { order_id };
    PGresult *order_result = cc_db_exec(
        &db,
        "SELECT status, user_id::text, guest_token_hash FROM orders "
        "WHERE id = $1::uuid FOR UPDATE",
        1,
        params
    );

    if (order_result == NULL || !cc_db_result_ok(order_result)) {
        if (order_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "cancel order", order_result, &db);
            PQclear(order_result);
            transaction_rollback(&db);
            cc_db_close(&db);
            return sent;
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (PQntuples(order_result) != 1) {
        PQclear(order_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    const char *row_user = PQgetisnull(order_result, 0, 1)
        ? NULL
        : PQgetvalue(order_result, 0, 1);
    const char *row_hash = PQgetisnull(order_result, 0, 2)
        ? NULL
        : PQgetvalue(order_result, 0, 2);

    if (!order_owner_matches(row_user, row_hash, user_id, guest_hash)) {
        PQclear(order_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    char current_status[24];
    (void)cc_strlcpy(current_status, PQgetvalue(order_result, 0, 0), sizeof current_status);
    PQclear(order_result);

    if (strcmp(current_status, "pending") != 0
        && strcmp(current_status, "confirmed") != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            409,
            "INVALID_ORDER_STATUS",
            "Only pending or confirmed orders can be cancelled."
        );
    }

    if (cc_commerce_restock_order(&db, order_id, "customer cancel", NULL) != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PGresult *update_result = cc_db_exec(
        &db,
        "UPDATE orders SET status = 'cancelled', cancelled_at = now(), "
        "payment_status = CASE WHEN payment_status = 'paid' THEN 'refunded' "
        "ELSE payment_status END WHERE id = $1::uuid",
        1,
        params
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

    PGresult *payment_result = cc_db_exec(
        &db,
        "UPDATE payments SET status = 'cancelled' "
        "WHERE order_id = $1::uuid AND status = 'pending'",
        1,
        params
    );

    if (payment_result == NULL || !cc_db_result_ok(payment_result)) {
        if (payment_result != NULL) {
            PQclear(payment_result);
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(payment_result);

    const char *history_params[4] = {
        order_id,
        current_status,
        "cancelled",
        "Cancelled by customer"
    };
    PGresult *history_result = cc_db_exec(
        &db,
        "INSERT INTO order_status_history (order_id, from_status, to_status, note) "
        "VALUES ($1::uuid, $2, $3, $4)",
        4,
        history_params
    );

    if (history_result == NULL || !cc_db_result_ok(history_result)) {
        if (history_result != NULL) {
            PQclear(history_result);
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(history_result);

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const int sent = send_order_json(conn, &db, order_id, 200);
    cc_db_close(&db);
    return sent;
}

static int handle_payment_methods(struct mg_connection *conn, const cc_config *config)
{
    int cod = 1;
    int upi = 0;
    int card = 0;

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) == 0) {
        PGresult *result = cc_db_exec(
            &db,
            "SELECT key, value::text FROM settings WHERE key IN ("
            "'payments.cod_enabled', "
            "'payments.upi_enabled', "
            "'payments.card_enabled'"
            ")",
            0,
            NULL
        );

        if (result != NULL && cc_db_result_ok(result)) {
            for (int row = 0; row < PQntuples(result); ++row) {
                if (PQgetisnull(result, row, 0) || PQgetisnull(result, row, 1)) {
                    continue;
                }

                const char *key = PQgetvalue(result, row, 0);
                const int enabled = strcmp(PQgetvalue(result, row, 1), "true") == 0;

                if (strcmp(key, "payments.cod_enabled") == 0) {
                    cod = enabled;
                } else if (strcmp(key, "payments.upi_enabled") == 0) {
                    upi = enabled;
                } else if (strcmp(key, "payments.card_enabled") == 0) {
                    card = enabled;
                }
            }
        }

        if (result != NULL) {
            PQclear(result);
        }

        cc_db_close(&db);
    }

    json_object *root = json_object_new_object();
    json_object *methods = json_object_new_array();

    if (root == NULL || methods == NULL) {
        json_object_put(root);
        json_object_put(methods);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list payment methods.");
    }

    struct {
        const char *id;
        const char *label;
        int enabled;
    } providers[3] = {
        { "cod", "Cash on delivery", cod },
        { "upi", "UPI", upi },
        { "card", "Cards", card }
    };

    for (size_t index = 0; index < 3; ++index) {
        json_object *method = json_object_new_object();

        if (method == NULL) {
            continue;
        }

        json_object_object_add(method, "id", json_object_new_string(providers[index].id));
        json_object_object_add(
            method,
            "label",
            json_object_new_string(providers[index].label)
        );
        json_object_object_add(
            method,
            "enabled",
            json_object_new_boolean(providers[index].enabled != 0)
        );
        json_object_object_add(
            method,
            "available",
            json_object_new_boolean(providers[index].enabled != 0)
        );
        json_object_array_add(methods, method);
    }

    json_object_object_add(root, "methods", methods);
    json_object_object_add(root, "currency", json_object_new_string("INR"));

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

int cc_commerce_checkout_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/checkout", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (strcmp(suffix, "/validate") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        return handle_checkout_validate(conn, &app->config);
    }

    return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
}

int cc_commerce_orders_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/orders", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (suffix[0] == '\0' || strcmp(suffix, "/") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        return handle_create_order(conn, &app->config);
    }

    if (strcmp(suffix, "/track") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        return handle_track_order(conn, &app->config);
    }

    if (strncmp(suffix, "/", 1) != 0) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    const char *raw_id = suffix + 1;

    if (raw_id[0] == '\0') {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    const char *slash = strchr(raw_id, '/');

    if (slash == NULL) {
        char decoded[64];

        if (cc_api_decode_path(raw_id, decoded, sizeof decoded) != 0) {
            return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
        }

        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        }

        return handle_get_order(conn, &app->config, decoded);
    }

    const size_t id_length = (size_t)(slash - raw_id);

    if (id_length == 0 || id_length >= 64 || strcmp(slash, "/cancel") != 0) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    char encoded_id[64];
    memcpy(encoded_id, raw_id, id_length);
    encoded_id[id_length] = '\0';

    char decoded[64];

    if (cc_api_decode_path(encoded_id, decoded, sizeof decoded) != 0) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    if (!cc_http_is_method(conn, "POST")) {
        return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
    }

    return handle_cancel_order(conn, &app->config, decoded);
}

int cc_commerce_payments_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/payments", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (strcmp(suffix, "/methods") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        }
        return handle_payment_methods(conn, &app->config);
    }

    return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
}
