#include "admin_customer_extra.h"

#include "admin_util.h"
#include "api_util.h"
#include "http.h"
#include "mail.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stdio.h>
#include <string.h>

static int send_customer_not_found(struct mg_connection *conn)
{
    return cc_http_send_error(conn, 404, "CUSTOMER_NOT_FOUND", "The customer was not found.");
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

static json_object *customer_addresses(cc_db *db, const char *user_id)
{
    const char *params[1] = { user_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text, label, recipient, phone, division, district, thana, "
        "address_line, postcode, is_default "
        "FROM addresses WHERE user_id = $1::uuid ORDER BY is_default DESC, created_at",
        1,
        params
    );

    if (result == NULL || !cc_db_result_ok(result)) {
        if (result != NULL) {
            PQclear(result);
        }
        return NULL;
    }

    json_object *addresses = json_object_new_array();

    if (addresses == NULL) {
        PQclear(result);
        return NULL;
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *address = json_object_new_object();

        if (address == NULL) {
            continue;
        }

        cc_api_add_pg_string(address, "id", result, row, 0);
        cc_api_add_pg_string(address, "label", result, row, 1);
        cc_api_add_pg_string(address, "recipient", result, row, 2);
        cc_api_add_pg_string(address, "phone", result, row, 3);
        cc_api_add_pg_string(address, "division", result, row, 4);
        cc_api_add_pg_string(address, "district", result, row, 5);
        cc_api_add_pg_string(address, "thana", result, row, 6);
        cc_api_add_pg_string(address, "address_line", result, row, 7);
        cc_api_add_pg_string(address, "postcode", result, row, 8);
        cc_api_add_pg_bool(address, "is_default", result, row, 9);
        json_object_array_add(addresses, address);
    }

    PQclear(result);
    return addresses;
}

static json_object *customer_orders(cc_db *db, const char *user_id)
{
    const char *params[1] = { user_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT o.id::text, o.order_number, o.status, o.payment_status, o.payment_provider, "
        "o.total, o.currency, "
        "(SELECT COALESCE(SUM(oi.quantity), 0) FROM order_items oi WHERE oi.order_id = o.id)::bigint, "
        "to_char(o.placed_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM orders o WHERE o.user_id = $1::uuid "
        "ORDER BY o.placed_at DESC, o.id LIMIT 50",
        1,
        params
    );

    if (result == NULL || !cc_db_result_ok(result)) {
        if (result != NULL) {
            PQclear(result);
        }
        return NULL;
    }

    json_object *orders = json_object_new_array();

    if (orders == NULL) {
        PQclear(result);
        return NULL;
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *order = json_object_new_object();

        if (order == NULL) {
            continue;
        }

        cc_api_add_pg_string(order, "id", result, row, 0);
        cc_api_add_pg_string(order, "order_number", result, row, 1);
        cc_api_add_pg_string(order, "status", result, row, 2);
        cc_api_add_pg_string(order, "payment_status", result, row, 3);
        cc_api_add_pg_string(order, "payment_provider", result, row, 4);
        cc_api_add_pg_int64(order, "total", result, row, 5);
        cc_api_add_pg_string(order, "currency", result, row, 6);
        cc_api_add_pg_int64(order, "items_count", result, row, 7);
        cc_api_add_pg_string(order, "placed_at", result, row, 8);
        json_object_array_add(orders, order);
    }

    PQclear(result);
    return orders;
}

static json_object *customer_reviews(cc_db *db, const char *user_id)
{
    const char *params[1] = { user_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT r.id::text, r.rating, r.title, r.body, r.status, r.admin_reply, "
        "to_char(r.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "p.id::text, p.slug, COALESCE(NULLIF(p.name_en, ''), p.name) "
        "FROM reviews r JOIN products p ON p.id = r.product_id "
        "WHERE r.user_id = $1::uuid ORDER BY r.created_at DESC, r.id LIMIT 50",
        1,
        params
    );

    if (result == NULL || !cc_db_result_ok(result)) {
        if (result != NULL) {
            PQclear(result);
        }
        return NULL;
    }

    json_object *reviews = json_object_new_array();

    if (reviews == NULL) {
        PQclear(result);
        return NULL;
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
        cc_api_add_pg_string(review, "status", result, row, 4);
        cc_api_add_pg_string(review, "admin_reply", result, row, 5);
        cc_api_add_pg_string(review, "created_at", result, row, 6);
        cc_api_add_pg_string(review, "product_id", result, row, 7);
        cc_api_add_pg_string(review, "product_slug", result, row, 8);
        cc_api_add_pg_string(review, "product_name", result, row, 9);
        json_object_array_add(reviews, review);
    }

    PQclear(result);
    return reviews;
}

static json_object *customer_detail(cc_db *db, const char *user_id, int *found, PGresult **out_error)
{
    *found = 0;

    const char *params[1] = { user_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT u.id::text, u.full_name, u.email::text, u.phone, u.role, u.status, "
        "to_char(u.email_verified_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(u.phone_verified_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(u.last_login_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(u.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(u.updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "(SELECT count(*) FROM orders o WHERE o.user_id = u.id)::bigint, "
        "(SELECT COALESCE(SUM(o.total), 0) FROM orders o WHERE o.user_id = u.id "
        " AND (o.payment_status = 'paid' OR o.status = 'delivered'))::bigint, "
        "(SELECT to_char(max(o.placed_at) AT TIME ZONE 'UTC', "
        " 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') FROM orders o WHERE o.user_id = u.id), "
        "(SELECT count(*) FROM reviews r WHERE r.user_id = u.id)::bigint "
        "FROM users u WHERE u.id = $1::uuid AND u.deleted_at IS NULL",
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
    json_object *profile = json_object_new_object();

    if (profile == NULL) {
        PQclear(result);
        return NULL;
    }

    cc_api_add_pg_string(profile, "id", result, 0, 0);
    cc_api_add_pg_string(profile, "full_name", result, 0, 1);
    cc_api_add_pg_string(profile, "email", result, 0, 2);
    cc_api_add_pg_string(profile, "phone", result, 0, 3);
    cc_api_add_pg_string(profile, "role", result, 0, 4);
    cc_api_add_pg_string(profile, "status", result, 0, 5);
    cc_api_add_pg_string(profile, "email_verified_at", result, 0, 6);
    cc_api_add_pg_string(profile, "phone_verified_at", result, 0, 7);
    cc_api_add_pg_string(profile, "last_login_at", result, 0, 8);
    cc_api_add_pg_string(profile, "created_at", result, 0, 9);
    cc_api_add_pg_string(profile, "updated_at", result, 0, 10);
    cc_api_add_pg_int64(profile, "order_count", result, 0, 11);
    cc_api_add_pg_int64(profile, "total_spent", result, 0, 12);
    cc_api_add_pg_string(profile, "last_order_at", result, 0, 13);
    cc_api_add_pg_int64(profile, "review_count", result, 0, 14);

    PQclear(result);

    json_object *addresses = customer_addresses(db, user_id);
    json_object *orders = customer_orders(db, user_id);
    json_object *reviews = customer_reviews(db, user_id);

    if (addresses == NULL || orders == NULL || reviews == NULL) {
        if (addresses != NULL) {
            json_object_put(addresses);
        }
        if (orders != NULL) {
            json_object_put(orders);
        }
        if (reviews != NULL) {
            json_object_put(reviews);
        }
        json_object_put(profile);
        return NULL;
    }

    json_object_object_add(profile, "addresses", addresses);
    json_object_object_add(profile, "orders", orders);
    json_object_object_add(profile, "reviews", reviews);

    return profile;
}

static int send_customer_detail(
    struct mg_connection *conn,
    cc_db *db,
    const char *user_id,
    int status
)
{
    int found = 0;
    PGresult *error_result = NULL;
    json_object *customer = customer_detail(db, user_id, &found, &error_result);

    if (error_result != NULL) {
        const int sent = cc_api_send_db_error(conn, "admin customer detail", error_result, db);
        PQclear(error_result);
        return sent;
    }

    if (customer == NULL || !found) {
        return send_customer_not_found(conn);
    }

    return cc_admin_send_json_key(conn, status, "customer", customer);
}

static int handle_customer_update(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *customer_id,
    const char *role
)
{
    if (!cc_validate_uuid(customer_id)) {
        return send_customer_not_found(conn);
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    char full_name[121];
    char email[256];
    char phone[16];
    char status[16];
    char target_role[32];
    int has_name = 0;
    int has_email = 0;
    int has_phone = 0;
    int has_status = 0;
    int has_role = 0;

    if (cc_admin_json_string(body, "full_name", full_name, sizeof full_name, &has_name) != 0
        || (has_name
            && cc_admin_copy_trimmed(full_name, full_name, sizeof full_name, 1, 120) != 0)) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "full_name must be 1 to 120 characters.");
    }

    if (cc_admin_json_string(body, "email", email, sizeof email, &has_email) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "email is invalid.");
    }
    if (has_email && email[0] != '\0' && cc_normalize_email(email, email, sizeof email) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "email is not a valid address.");
    }

    if (cc_admin_json_string(body, "phone", phone, sizeof phone, &has_phone) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "phone is invalid.");
    }
    if (has_phone && phone[0] != '\0' && cc_normalize_phone(phone, phone, sizeof phone) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "phone is not a valid Bangladeshi mobile number.");
    }

    if (cc_admin_json_string(body, "status", status, sizeof status, &has_status) != 0
        || (has_status && strcmp(status, "active") != 0 && strcmp(status, "disabled") != 0)) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "status must be active or disabled.");
    }

    if (cc_admin_json_string(body, "role", target_role, sizeof target_role, &has_role) != 0
        || (has_role
            && strcmp(target_role, "customer") != 0
            && strcmp(target_role, "support") != 0
            && strcmp(target_role, "catalog_manager") != 0
            && strcmp(target_role, "admin") != 0
            && strcmp(target_role, "super_admin") != 0)) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "role is invalid.");
    }

    if (has_role && strcmp(role, "admin") != 0 && strcmp(role, "super_admin") != 0) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            403,
            "FORBIDDEN",
            "Only administrators can change a staff role."
        );
    }

    if (strcmp(customer_id, context->user_id) == 0 && (has_status || has_role)) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            403,
            "SELF_CHANGE_FORBIDDEN",
            "You cannot change your own status or role from this panel."
        );
    }

    if (!has_name && !has_email && !has_phone && !has_status && !has_role) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "Provide at least one customer field to update.");
    }

    const char *params[11] = {
        customer_id,
        has_name ? "true" : "false",
        has_name ? full_name : NULL,
        has_email ? "true" : "false",
        has_email ? email : NULL,
        has_phone ? "true" : "false",
        has_phone ? phone : NULL,
        has_status ? "true" : "false",
        has_status ? status : NULL,
        has_role ? "true" : "false",
        has_role ? target_role : NULL
    };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE users SET "
        "full_name = CASE WHEN $2::boolean THEN $3 ELSE full_name END, "
        "email = CASE WHEN $4::boolean THEN NULLIF($5, '')::citext ELSE email END, "
        "phone = CASE WHEN $6::boolean THEN NULLIF($7, '') ELSE phone END, "
        "status = CASE WHEN $8::boolean THEN $9 ELSE status END, "
        "role = CASE WHEN $10::boolean THEN $11 ELSE role END, "
        "updated_at = now() "
        "WHERE id = $1::uuid AND deleted_at IS NULL RETURNING id::text",
        11,
        params
    );

    json_object_put(body);

    if (result == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const char *state = cc_db_sqlstate(result);
        const char *constraint = cc_db_constraint(result);

        if (state != NULL && strcmp(state, "23505") == 0) {
            const char *code = constraint != NULL && strstr(constraint, "phone") != NULL
                ? "PHONE_TAKEN"
                : "EMAIL_TAKEN";
            const char *message = constraint != NULL && strstr(constraint, "phone") != NULL
                ? "That phone number is already in use."
                : "That email address is already in use.";
            PQclear(result);
            return cc_http_send_error(conn, 409, code, message);
        }

        if (state != NULL && strcmp(state, "23514") == 0) {
            PQclear(result);
            return cc_admin_send_validation(
                conn,
                "A customer must keep at least one verified contact method."
            );
        }

        const int sent = cc_api_send_db_error(conn, "admin customer update", result, db);
        PQclear(result);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return send_customer_not_found(conn);
    }

    PQclear(result);
    cc_admin_audit(db, context->user_id, "customer.update", "user", customer_id, NULL, NULL);
    return send_customer_detail(conn, db, customer_id, 200);
}

static int handle_customer_email(
    struct mg_connection *conn,
    cc_db *db,
    const cc_config *config,
    const cc_auth_context *context,
    const char *customer_id
)
{
    if (!cc_validate_uuid(customer_id)) {
        return send_customer_not_found(conn);
    }

    const char *lookup_params[1] = { customer_id };
    PGresult *lookup = cc_db_exec(
        db,
        "SELECT email::text, full_name FROM users "
        "WHERE id = $1::uuid AND deleted_at IS NULL",
        1,
        lookup_params
    );

    if (lookup == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(lookup)) {
        const int sent = cc_api_send_db_error(conn, "admin customer email lookup", lookup, db);
        PQclear(lookup);
        return sent;
    }

    if (PQntuples(lookup) != 1) {
        PQclear(lookup);
        return send_customer_not_found(conn);
    }

    if (PQgetisnull(lookup, 0, 0) || PQgetvalue(lookup, 0, 0)[0] == '\0') {
        PQclear(lookup);
        return cc_admin_send_validation(conn, "This customer does not have an email address.");
    }

    char email[256];
    char full_name[121];
    (void)cc_strlcpy(email, PQgetvalue(lookup, 0, 0), sizeof email);
    (void)cc_strlcpy(full_name, PQgetvalue(lookup, 0, 1), sizeof full_name);
    PQclear(lookup);

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    char subject[201];
    char message[10001];
    int has_subject = 0;
    int has_message = 0;

    if (cc_admin_json_string(body, "subject", subject, sizeof subject, &has_subject) != 0
        || !has_subject
        || cc_admin_copy_trimmed(subject, subject, sizeof subject, 1, 200) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "subject must be 1 to 200 characters.");
    }

    if (cc_admin_json_string(body, "body", message, sizeof message, &has_message) != 0
        || !has_message
        || cc_admin_copy_trimmed(message, message, sizeof message, 1, 10000) != 0) {
        json_object_put(body);
        return cc_admin_send_validation(conn, "body must be 1 to 10000 characters.");
    }

    json_object *payload = json_object_new_object();

    if (payload == NULL) {
        json_object_put(body);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not queue the email.");
    }

    json_object_object_add(payload, "to", json_object_new_string(email));
    json_object_object_add(payload, "subject", json_object_new_string(subject));
    json_object_object_add(payload, "body", json_object_new_string(message));

    const char *payload_text = json_object_to_json_string_ext(payload, JSON_C_TO_STRING_PLAIN);
    const char *notification_params[3] = {
        customer_id,
        "admin_message",
        payload_text
    };

    PGresult *notification = cc_db_exec(
        db,
        "INSERT INTO notifications (user_id, type, payload) "
        "VALUES ($1::uuid, $2, $3::jsonb)",
        3,
        notification_params
    );

    if (notification == NULL || !cc_db_result_ok(notification)) {
        if (notification != NULL) {
            PQclear(notification);
        }
        json_object_put(payload);
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    PQclear(notification);

    const char *event_params[2] = { "admin.email", payload_text };
    PGresult *event = cc_db_exec(
        db,
        "INSERT INTO outbox_events (event_type, payload) "
        "VALUES ($1, $2::jsonb) RETURNING id::text",
        2,
        event_params
    );

    if (event == NULL || !cc_db_result_ok(event) || PQntuples(event) != 1) {
        if (event != NULL) {
            PQclear(event);
        }
        json_object_put(payload);
        json_object_put(body);
        return cc_admin_send_db_unavailable(conn);
    }

    char event_id[40];
    (void)cc_strlcpy(event_id, PQgetvalue(event, 0, 0), sizeof event_id);
    PQclear(event);

    int sent = 0;
    int queued = 1;
    char delivery[16] = "outbox";
    char mail_error[256];
    mail_error[0] = '\0';

    const int mail_status = cc_mail_send(
        config,
        email,
        subject,
        message,
        mail_error,
        sizeof mail_error
    );

    if (mail_status == 0) {
        sent = 1;
        queued = 0;
        (void)cc_strlcpy(delivery, "smtp", sizeof delivery);
        const char *update_params[1] = { event_id };
        PGresult *update = cc_db_exec(
            db,
            "UPDATE outbox_events SET status = 'processed', processed_at = now() "
            "WHERE id = $1::uuid",
            1,
            update_params
        );
        if (update != NULL) {
            PQclear(update);
        }
    } else if (mail_status == -1) {
        const char *update_params[2] = { event_id, mail_error };
        PGresult *update = cc_db_exec(
            db,
            "UPDATE outbox_events SET status = 'failed', attempts = attempts + 1, "
            "last_error = $2 WHERE id = $1::uuid",
            2,
            update_params
        );
        if (update != NULL) {
            PQclear(update);
        }
    }

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(payload);
        json_object_put(body);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not send the email.");
    }

    json_object *email_result = json_object_new_object();
    json_object_object_add(email_result, "to", json_object_new_string(email));
    json_object_object_add(email_result, "customer_name", json_object_new_string(full_name));
    json_object_object_add(email_result, "sent", json_object_new_boolean(sent));
    json_object_object_add(email_result, "queued", json_object_new_boolean(queued));
    json_object_object_add(email_result, "delivery", json_object_new_string(delivery));
    json_object_object_add(
        email_result,
        "message",
        json_object_new_string(
            sent
                ? "Email sent."
                : mail_status == -1
                    ? "Email delivery failed and was queued for retry."
                    : "Email queued. Configure SMTP_HOST/SMTP_USER to deliver immediately."
        )
    );
    json_object_object_add(root, "email", email_result);

    json_object_put(payload);
    json_object_put(body);
    cc_admin_audit(db, context->user_id, "customer.email", "user", customer_id, NULL, NULL);

    const char *rendered = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int result_status = cc_http_send_json(conn, 200, rendered);
    json_object_put(root);
    return result_status;
}

int cc_admin_customer_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_config *config,
    const cc_auth_context *context,
    const char *role,
    const char *suffix
)
{
    if (strncmp(suffix, "/customers/", 11) != 0) {
        return -2;
    }

    const char *rest = suffix + 11;
    const char *slash = strchr(rest, '/');

    if (slash == NULL) {
        char customer_id[64];

        if (rest[0] == '\0' || cc_api_decode_path(rest, customer_id, sizeof customer_id) != 0) {
            return send_customer_not_found(conn);
        }

        if (cc_http_is_method(conn, "GET")) {
            return send_customer_detail(conn, db, customer_id, 200);
        }
        if (cc_http_is_method(conn, "PATCH")) {
            return handle_customer_update(conn, db, context, customer_id, role);
        }

        return -2;
    }

    if (strcmp(slash, "/email") != 0) {
        return -2;
    }

    const size_t id_length = (size_t)(slash - rest);

    if (id_length == 0 || id_length >= 64) {
        return send_customer_not_found(conn);
    }

    char encoded_id[64];
    memcpy(encoded_id, rest, id_length);
    encoded_id[id_length] = '\0';

    char decoded[64];

    if (cc_api_decode_path(encoded_id, decoded, sizeof decoded) != 0) {
        return send_customer_not_found(conn);
    }

    if (!cc_http_is_method(conn, "POST")) {
        return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
    }

    return handle_customer_email(conn, db, config, context, decoded);
}
