#include "admin.h"

#include "admin_extra.h"
#include "admin_util.h"
#include "api_util.h"
#include "app.h"
#include "auth.h"
#include "commerce.h"
#include "db.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <ctype.h>
#include <json-c/json.h>
#include <libpq-fe.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CC_ADMIN_MAX_NOTE 500
#define CC_ADMIN_LOW_STOCK 10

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

static int admin_role_allowed(const char *role)
{
    return role != NULL
        && (strcmp(role, "support") == 0
            || strcmp(role, "catalog_manager") == 0
            || strcmp(role, "admin") == 0
            || strcmp(role, "super_admin") == 0);
}

static int handle_dashboard(struct mg_connection *conn, cc_db *db)
{
    const char *params[1] = { "10" };

    PGresult *result = cc_db_exec(
        db,
        "SELECT "
        "(SELECT count(*) FROM orders WHERE placed_at >= CURRENT_DATE)::bigint, "
        "(SELECT count(*) FROM orders)::bigint, "
        "(SELECT COALESCE(SUM(total), 0) FROM orders "
        " WHERE payment_status = 'paid' OR status = 'delivered')::bigint, "
        "(SELECT count(*) FROM users WHERE role = 'customer' AND deleted_at IS NULL)::bigint, "
        "(SELECT count(*) FROM product_variants v "
        " JOIN products p ON p.id = v.product_id "
        " WHERE v.is_active AND p.deleted_at IS NULL AND COALESCE(("
        " SELECT SUM(b.qty_remaining) FROM inventory_batches b "
        " WHERE b.variant_id = v.id "
        " AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0) <= $1::int)::bigint, "
        "(SELECT count(*) FROM reviews WHERE status = 'pending')::bigint, "
        "(SELECT count(*) FROM orders WHERE status = 'pending')::bigint, "
        "(SELECT count(*) FROM orders WHERE status = 'confirmed')::bigint",
        1,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result) || PQntuples(result) != 1) {
        if (result != NULL) {
            const int sent = cc_api_send_db_error(conn, "admin dashboard", result, db);
            PQclear(result);
            return sent;
        }
        return send_db_unavailable(conn);
    }

    json_object *dashboard = json_object_new_object();

    if (dashboard == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the dashboard.");
    }

    cc_api_add_pg_int64(dashboard, "orders_today", result, 0, 0);
    cc_api_add_pg_int64(dashboard, "total_orders", result, 0, 1);
    cc_api_add_pg_int64(dashboard, "total_revenue", result, 0, 2);
    cc_api_add_pg_int64(dashboard, "customers", result, 0, 3);
    cc_api_add_pg_int64(dashboard, "low_stock_variants", result, 0, 4);
    cc_api_add_pg_int64(dashboard, "pending_reviews", result, 0, 5);
    cc_api_add_pg_int64(dashboard, "pending_orders", result, 0, 6);
    cc_api_add_pg_int64(dashboard, "confirmed_orders", result, 0, 7);

    PQclear(result);
    return send_json_with_key(conn, 200, "dashboard", dashboard);
}

static int order_status_valid(const char *status)
{
    static const char *const statuses[] = {
        "pending",
        "confirmed",
        "processing",
        "shipped",
        "delivered",
        "cancelled",
        "return_requested",
        "returned",
        "refunded"
    };

    for (size_t index = 0; index < sizeof statuses / sizeof statuses[0]; ++index) {
        if (strcmp(status, statuses[index]) == 0) {
            return 1;
        }
    }

    return 0;
}

static int order_transition_allowed(const char *from, const char *to)
{
    if (strcmp(from, "pending") == 0) {
        return strcmp(to, "confirmed") == 0 || strcmp(to, "cancelled") == 0;
    }
    if (strcmp(from, "confirmed") == 0) {
        return strcmp(to, "processing") == 0
            || strcmp(to, "shipped") == 0
            || strcmp(to, "cancelled") == 0;
    }
    if (strcmp(from, "processing") == 0) {
        return strcmp(to, "shipped") == 0 || strcmp(to, "cancelled") == 0;
    }
    if (strcmp(from, "shipped") == 0) {
        return strcmp(to, "delivered") == 0 || strcmp(to, "return_requested") == 0;
    }
    if (strcmp(from, "delivered") == 0) {
        return strcmp(to, "return_requested") == 0;
    }
    if (strcmp(from, "return_requested") == 0) {
        return strcmp(to, "returned") == 0;
    }
    if (strcmp(from, "returned") == 0) {
        return strcmp(to, "refunded") == 0;
    }

    return 0;
}

static int handle_orders_list(struct mg_connection *conn, cc_db *db)
{
    int page = 1;
    int limit = 20;

    if (cc_api_pagination(conn, 20, 100, &page, &limit) != 0) {
        return send_validation_error(conn, "page and limit must be positive integers.");
    }

    char status[32];
    status[0] = '\0';

    const int status_found = cc_api_query_param(conn, "status", status, sizeof status);

    if (status_found < 0) {
        return send_validation_error(conn, "status is too long.");
    }
    if (status_found == 1 && status[0] != '\0' && !order_status_valid(status)) {
        return send_validation_error(conn, "status is not a valid order status.");
    }

    char q[201];
    q[0] = '\0';

    const int q_found = cc_api_query_param(conn, "q", q, sizeof q);

    if (q_found < 0) {
        return send_validation_error(conn, "q is too long.");
    }

    char pattern[256];
    pattern[0] = '\0';

    if (q_found == 1 && q[0] != '\0') {
        const int written = snprintf(pattern, sizeof pattern, "%%%s%%", q);

        if (written < 0 || (size_t)written >= sizeof pattern) {
            return send_validation_error(conn, "q is too long.");
        }
    }

    const char *filter_params[2] = {
        status_found == 1 && status[0] != '\0' ? status : NULL,
        pattern[0] != '\0' ? pattern : NULL
    };

    PGresult *count_result = cc_db_exec(
        db,
        "SELECT count(*)::bigint FROM orders o "
        "LEFT JOIN users u ON u.id = o.user_id "
        "WHERE ($1::text IS NULL OR o.status = $1) "
        "AND ($2::text IS NULL OR o.order_number ILIKE $2 "
        "OR COALESCE(u.email::text, '') ILIKE $2 "
        "OR COALESCE(u.phone, '') ILIKE $2 "
        "OR COALESCE(u.full_name, '') ILIKE $2 "
        "OR COALESCE(o.guest_email::text, '') ILIKE $2 "
        "OR COALESCE(o.guest_phone, '') ILIKE $2)",
        2,
        filter_params
    );

    if (count_result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(count_result)) {
        const int sent = cc_api_send_db_error(conn, "admin order count", count_result, db);
        PQclear(count_result);
        return sent;
    }

    long long total = PQgetisnull(count_result, 0, 0)
        ? 0
        : strtoll(PQgetvalue(count_result, 0, 0), NULL, 10);
    PQclear(count_result);

    char limit_text[32];
    char offset_text[32];
    (void)snprintf(limit_text, sizeof limit_text, "%d", limit);
    (void)snprintf(
        offset_text,
        sizeof offset_text,
        "%lld",
        (long long)(page - 1) * (long long)limit
    );

    const char *params[4] = {
        status_found == 1 && status[0] != '\0' ? status : NULL,
        pattern[0] != '\0' ? pattern : NULL,
        limit_text,
        offset_text
    };

    PGresult *result = cc_db_exec(
        db,
        "SELECT o.id::text, o.order_number, o.status, o.payment_status, "
        "o.payment_provider, o.total, o.currency, "
        "COALESCE(u.full_name, o.shipping_address->>'recipient'), "
        "COALESCE(u.email::text, o.guest_email::text), "
        "COALESCE(u.phone, o.guest_phone, o.shipping_address->>'phone'), "
        "(SELECT COALESCE(SUM(oi.quantity), 0) FROM order_items oi "
        " WHERE oi.order_id = o.id)::bigint, "
        "to_char(o.placed_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM orders o LEFT JOIN users u ON u.id = o.user_id "
        "WHERE ($1::text IS NULL OR o.status = $1) "
        "AND ($2::text IS NULL OR o.order_number ILIKE $2 "
        "OR COALESCE(u.email::text, '') ILIKE $2 "
        "OR COALESCE(u.phone, '') ILIKE $2 "
        "OR COALESCE(u.full_name, '') ILIKE $2 "
        "OR COALESCE(o.guest_email::text, '') ILIKE $2 "
        "OR COALESCE(o.guest_phone, '') ILIKE $2) "
        "ORDER BY o.created_at DESC, o.id LIMIT $3::int OFFSET $4::int",
        4,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin order list", result, db);
        PQclear(result);
        return sent;
    }

    json_object *orders = json_object_new_array();

    if (orders == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list orders.");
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
        cc_api_add_pg_string(order, "customer_name", result, row, 7);
        cc_api_add_pg_string(order, "customer_email", result, row, 8);
        cc_api_add_pg_string(order, "customer_phone", result, row, 9);
        cc_api_add_pg_int64(order, "items_count", result, row, 10);
        cc_api_add_pg_string(order, "placed_at", result, row, 11);
        json_object_array_add(orders, order);
    }

    PQclear(result);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(orders);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list orders.");
    }

    json_object_object_add(root, "orders", orders);
    json_object_object_add(root, "page", json_object_new_int(page));
    json_object_object_add(root, "limit", json_object_new_int(limit));
    json_object_object_add(root, "total", json_object_new_int64(total));

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_order_status(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *order_id
)
{
    if (!cc_validate_uuid(order_id)) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *status_value = NULL;
    const int status_kind = cc_api_json_field_string(body, "status", &status_value);

    if (status_kind != 1 || status_value == NULL) {
        json_object_put(body);
        return send_validation_error(conn, "status is required.");
    }

    char target[32];

    if (cc_strlcpy(target, status_value, sizeof target) >= sizeof target
        || !order_status_valid(target)) {
        json_object_put(body);
        return send_validation_error(conn, "status is not a valid order status.");
    }

    const char *note_value = NULL;
    const int note_kind = cc_api_json_field_string(body, "note", &note_value);
    char note[2001];
    note[0] = '\0';

    if (note_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "note has an invalid type.");
    }
    if (note_kind == 1 && note_value != NULL && !cc_text_is_blank(note_value)) {
        if (cc_strlcpy(note, note_value, sizeof note) >= sizeof note) {
            json_object_put(body);
            return send_validation_error(conn, "note is too long.");
        }
        cc_trim_whitespace(note);

        if (!cc_validate_text(note, 1, CC_ADMIN_MAX_NOTE)) {
            json_object_put(body);
            return send_validation_error(conn, "note is too long.");
        }
    }

    json_object_put(body);

    if (transaction_begin(db) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { order_id };
    PGresult *order_result = cc_db_exec(
        db,
        "SELECT status FROM orders WHERE id = $1::uuid FOR UPDATE",
        1,
        params
    );

    if (order_result == NULL || !cc_db_result_ok(order_result)) {
        if (order_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "admin order status", order_result, db);
            PQclear(order_result);
            transaction_rollback(db);
            return sent;
        }
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    if (PQntuples(order_result) != 1) {
        PQclear(order_result);
        transaction_rollback(db);
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    char current[32];
    (void)cc_strlcpy(current, PQgetvalue(order_result, 0, 0), sizeof current);
    PQclear(order_result);

    if (!order_transition_allowed(current, target)) {
        transaction_rollback(db);
        return cc_http_send_error(
            conn,
            409,
            "INVALID_ORDER_TRANSITION",
            "That status transition is not allowed."
        );
    }

    if (strcmp(target, "cancelled") == 0 || strcmp(target, "returned") == 0) {
        if (cc_commerce_restock_order(db, order_id, "admin status change", context->user_id) != 0) {
            transaction_rollback(db);
            return send_db_unavailable(conn);
        }
    }

    const char *update_params[2] = {
        order_id,
        target
    };

    PGresult *update_result = cc_db_exec(
        db,
        "UPDATE orders SET status = $2::text, "
        "cancelled_at = CASE WHEN $2::text = 'cancelled' THEN now() ELSE cancelled_at END, "
        "delivered_at = CASE WHEN $2::text = 'delivered' THEN now() ELSE delivered_at END, "
        "payment_status = CASE WHEN $2::text IN ('cancelled', 'returned') "
        "AND payment_status = 'paid' THEN 'refunded' ELSE payment_status END "
        "WHERE id = $1::uuid",
        2,
        update_params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result)) {
        if (update_result != NULL) {
            PQclear(update_result);
        }
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    PQclear(update_result);

    if (strcmp(target, "cancelled") == 0) {
        PGresult *payment_result = cc_db_exec(
            db,
            "UPDATE payments SET status = 'cancelled' "
            "WHERE order_id = $1::uuid AND status = 'pending'",
            1,
            params
        );

        if (payment_result == NULL || !cc_db_result_ok(payment_result)) {
            if (payment_result != NULL) {
                PQclear(payment_result);
            }
            transaction_rollback(db);
            return send_db_unavailable(conn);
        }

        PQclear(payment_result);
    } else if (strcmp(target, "returned") == 0 || strcmp(target, "refunded") == 0) {
        PGresult *payment_result = cc_db_exec(
            db,
            "UPDATE payments SET status = 'refunded' "
            "WHERE order_id = $1::uuid AND status = 'paid'",
            1,
            params
        );

        if (payment_result == NULL || !cc_db_result_ok(payment_result)) {
            if (payment_result != NULL) {
                PQclear(payment_result);
            }
            transaction_rollback(db);
            return send_db_unavailable(conn);
        }

        PQclear(payment_result);
    }

    const char *history_params[5] = {
        order_id,
        current,
        target,
        note[0] != '\0' ? note : NULL,
        context->user_id
    };

    PGresult *history_result = cc_db_exec(
        db,
        "INSERT INTO order_status_history "
        "(order_id, from_status, to_status, note, actor_id) "
        "VALUES ($1::uuid, $2, $3, $4, $5::uuid)",
        5,
        history_params
    );

    if (history_result == NULL || !cc_db_result_ok(history_result)) {
        if (history_result != NULL) {
            PQclear(history_result);
        }
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    PQclear(history_result);

    if (transaction_commit(db) != 0) {
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    int found = 0;
    PGresult *error_result = NULL;
    json_object *order = cc_commerce_order_json(db, order_id, &found, &error_result);

    if (error_result != NULL) {
        const int sent = cc_api_send_db_error(conn, "admin order load", error_result, db);
        PQclear(error_result);
        return sent;
    }

    if (order == NULL || !found) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the order.");
    }

    return send_json_with_key(conn, 200, "order", order);
}

static int handle_order_shipping(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *order_id
)
{
    if (!cc_validate_uuid(order_id)) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    long long shipping_fee = 0;
    int present = 0;

    if (cc_admin_json_int64(
            body,
            "shipping_fee",
            0,
            1000000000000LL,
            &shipping_fee,
            &present
        )
            != 0
        || !present) {
        json_object_put(body);
        return send_validation_error(conn, "shipping_fee is required in paisa.");
    }

    json_object_put(body);

    if (transaction_begin(db) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { order_id };
    PGresult *order_result = cc_db_exec(
        db,
        "SELECT status, subtotal, discount FROM orders "
        "WHERE id = $1::uuid FOR UPDATE",
        1,
        params
    );

    if (order_result == NULL || !cc_db_result_ok(order_result)) {
        if (order_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "admin order shipping", order_result, db);
            PQclear(order_result);
            transaction_rollback(db);
            return sent;
        }
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    if (PQntuples(order_result) != 1) {
        PQclear(order_result);
        transaction_rollback(db);
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    char status[32];
    (void)cc_strlcpy(status, PQgetvalue(order_result, 0, 0), sizeof status);
    PQclear(order_result);

    if (strcmp(status, "cancelled") == 0
        || strcmp(status, "returned") == 0
        || strcmp(status, "refunded") == 0) {
        transaction_rollback(db);
        return cc_http_send_error(
            conn,
            409,
            "ORDER_LOCKED",
            "The delivery charge cannot be changed for this order."
        );
    }

    char fee_text[32];
    (void)snprintf(fee_text, sizeof fee_text, "%lld", shipping_fee);
    const char *update_params[2] = { order_id, fee_text };
    PGresult *update_result = cc_db_exec(
        db,
        "UPDATE orders SET shipping_fee = $2::bigint, "
        "total = GREATEST(0, subtotal + $2::bigint - discount), "
        "updated_at = now() WHERE id = $1::uuid",
        2,
        update_params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result)) {
        if (update_result != NULL) {
            PQclear(update_result);
        }
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    PQclear(update_result);

    if (transaction_commit(db) != 0) {
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    cc_admin_audit(db, context->user_id, "order.shipping", "order", order_id, NULL, NULL);

    int found = 0;
    PGresult *error_result = NULL;
    json_object *order = cc_commerce_order_json(db, order_id, &found, &error_result);

    if (error_result != NULL) {
        const int sent = cc_api_send_db_error(conn, "admin order shipping load", error_result, db);
        PQclear(error_result);
        return sent;
    }

    if (order == NULL || !found) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the order.");
    }

    return send_json_with_key(conn, 200, "order", order);
}

static int handle_products_list(struct mg_connection *conn, cc_db *db)
{
    int page = 1;
    int limit = 20;

    if (cc_api_pagination(conn, 20, 100, &page, &limit) != 0) {
        return send_validation_error(conn, "page and limit must be positive integers.");
    }

    char status[32];
    status[0] = '\0';

    const int status_found = cc_api_query_param(conn, "status", status, sizeof status);

    if (status_found < 0) {
        return send_validation_error(conn, "status is too long.");
    }
    if (status_found == 1 && status[0] != '\0'
        && strcmp(status, "draft") != 0
        && strcmp(status, "active") != 0
        && strcmp(status, "archived") != 0) {
        return send_validation_error(conn, "status must be draft, active or archived.");
    }

    char q[201];
    q[0] = '\0';

    const int q_found = cc_api_query_param(conn, "q", q, sizeof q);

    if (q_found < 0) {
        return send_validation_error(conn, "q is too long.");
    }

    char pattern[256];
    pattern[0] = '\0';

    if (q_found == 1 && q[0] != '\0') {
        const int written = snprintf(pattern, sizeof pattern, "%%%s%%", q);

        if (written < 0 || (size_t)written >= sizeof pattern) {
            return send_validation_error(conn, "q is too long.");
        }
    }

    const char *filter_params[2] = {
        status_found == 1 && status[0] != '\0' ? status : NULL,
        pattern[0] != '\0' ? pattern : NULL
    };

    PGresult *count_result = cc_db_exec(
        db,
        "SELECT count(*)::bigint FROM products p WHERE p.deleted_at IS NULL "
        "AND ($1::text IS NULL OR p.status = $1) "
        "AND ($2::text IS NULL OR p.name ILIKE $2 OR p.slug ILIKE $2)",
        2,
        filter_params
    );

    if (count_result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(count_result)) {
        const int sent = cc_api_send_db_error(conn, "admin product count", count_result, db);
        PQclear(count_result);
        return sent;
    }

    long long total = PQgetisnull(count_result, 0, 0)
        ? 0
        : strtoll(PQgetvalue(count_result, 0, 0), NULL, 10);
    PQclear(count_result);

    char limit_text[32];
    char offset_text[32];
    (void)snprintf(limit_text, sizeof limit_text, "%d", limit);
    (void)snprintf(
        offset_text,
        sizeof offset_text,
        "%lld",
        (long long)(page - 1) * (long long)limit
    );

    const char *params[4] = {
        status_found == 1 && status[0] != '\0' ? status : NULL,
        pattern[0] != '\0' ? pattern : NULL,
        limit_text,
        offset_text
    };

    PGresult *result = cc_db_exec(
        db,
        "SELECT p.id::text, p.slug, "
        "COALESCE(NULLIF(p.name_en, ''), p.name), p.status, p.price, "
        "p.compare_at_price, p.is_featured, p.sold_count, p.avg_rating::text, "
        "p.review_count, "
        "COALESCE(("
        "SELECT SUM(b.qty_remaining) FROM product_variants v "
        "JOIN inventory_batches b ON b.variant_id = v.id "
        "WHERE v.product_id = p.id AND v.is_active "
        "AND (b.expiry_date IS NULL OR b.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint, "
        "to_char(p.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM products p WHERE p.deleted_at IS NULL "
        "AND ($1::text IS NULL OR p.status = $1) "
        "AND ($2::text IS NULL OR p.name ILIKE $2 OR p.slug ILIKE $2) "
        "ORDER BY p.created_at DESC, p.id LIMIT $3::int OFFSET $4::int",
        4,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin product list", result, db);
        PQclear(result);
        return sent;
    }

    json_object *products = json_object_new_array();

    if (products == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list products.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *product = json_object_new_object();

        if (product == NULL) {
            continue;
        }

        cc_api_add_pg_string(product, "id", result, row, 0);
        cc_api_add_pg_string(product, "slug", result, row, 1);
        cc_api_add_pg_string(product, "name", result, row, 2);
        cc_api_add_pg_string(product, "status", result, row, 3);
        cc_api_add_pg_int64(product, "price", result, row, 4);
        cc_api_add_pg_int64(product, "compare_at_price", result, row, 5);
        cc_api_add_pg_bool(product, "is_featured", result, row, 6);
        cc_api_add_pg_int64(product, "sold_count", result, row, 7);
        json_object_object_add(product, "rating", cc_api_pg_double(result, row, 8));
        cc_api_add_pg_int64(product, "review_count", result, row, 9);
        cc_api_add_pg_int64(product, "stock_available", result, row, 10);
        cc_api_add_pg_string(product, "created_at", result, row, 11);
        json_object_array_add(products, product);
    }

    PQclear(result);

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

static int handle_product_update(
    struct mg_connection *conn,
    cc_db *db,
    const char *product_id
)
{
    if (!cc_validate_uuid(product_id)) {
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *status_value = NULL;
    const int status_kind = cc_api_json_field_string(body, "status", &status_value);
    long long price = 0;
    const int price_kind = cc_api_json_field_int64(
        body,
        "price",
        0,
        1000000000000LL,
        &price
    );
    int featured = 0;
    const int featured_kind = cc_api_json_field_bool(body, "is_featured", &featured);

    if (status_kind == -1 || price_kind == -1 || featured_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "One or more product fields have invalid values.");
    }

    char status[32];
    status[0] = '\0';
    const int has_status = status_kind == 1;

    if (has_status) {
        if (status_value == NULL
            || cc_strlcpy(status, status_value, sizeof status) >= sizeof status
            || (strcmp(status, "draft") != 0
                && strcmp(status, "active") != 0
                && strcmp(status, "archived") != 0)) {
            json_object_put(body);
            return send_validation_error(conn, "status must be draft, active or archived.");
        }
    }

    json_object *compare_value = NULL;
    int has_compare = 0;
    int compare_is_null = 0;
    long long compare_price = 0;

    if (json_object_object_get_ex(body, "compare_at_price", &compare_value)) {
        has_compare = 1;

        if (compare_value == NULL || json_object_is_type(compare_value, json_type_null)) {
            compare_is_null = 1;
        } else if (!json_object_is_type(compare_value, json_type_int)) {
            json_object_put(body);
            return send_validation_error(conn, "compare_at_price must be an integer or null.");
        } else {
            compare_price = (long long)json_object_get_int64(compare_value);

            if (compare_price < 0 || compare_price > 1000000000000LL) {
                json_object_put(body);
                return send_validation_error(conn, "compare_at_price is out of range.");
            }
        }
    }

    if (!has_status && price_kind != 1 && !has_compare && featured_kind != 1) {
        json_object_put(body);
        return send_validation_error(conn, "Provide at least one product field to update.");
    }

    if (price_kind == 1 && has_compare && !compare_is_null && compare_price < price) {
        json_object_put(body);
        return send_validation_error(conn, "compare_at_price must be at least price.");
    }

    json_object_put(body);

    char price_text[32];
    char compare_text[32];
    (void)snprintf(price_text, sizeof price_text, "%lld", price);
    (void)snprintf(compare_text, sizeof compare_text, "%lld", compare_price);

    const char *params[9] = {
        product_id,
        has_status ? "true" : "false",
        has_status ? status : NULL,
        price_kind == 1 ? "true" : "false",
        price_text,
        has_compare ? "true" : "false",
        compare_is_null ? NULL : compare_text,
        featured_kind == 1 ? "true" : "false",
        featured ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE products SET "
        "status = CASE WHEN $2::boolean THEN $3 ELSE status END, "
        "price = CASE WHEN $4::boolean THEN $5::bigint ELSE price END, "
        "compare_at_price = CASE WHEN $6::boolean THEN $7::bigint "
        "ELSE compare_at_price END, "
        "is_featured = CASE WHEN $8::boolean THEN $9::boolean ELSE is_featured END "
        "WHERE id = $1::uuid AND deleted_at IS NULL "
        "RETURNING id::text, slug, COALESCE(NULLIF(name_en, ''), name), status, "
        "price, compare_at_price, is_featured, sold_count, avg_rating::text, "
        "review_count, "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')",
        9,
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

        if (sqlstate_copy[0] != '\0' && strcmp(sqlstate_copy, "23514") == 0) {
            return send_validation_error(conn, "compare_at_price must be at least price.");
        }

        return send_db_unavailable(conn);
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 404, "PRODUCT_NOT_FOUND", "The product was not found.");
    }

    json_object *product = json_object_new_object();

    if (product == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the product.");
    }

    cc_api_add_pg_string(product, "id", result, 0, 0);
    cc_api_add_pg_string(product, "slug", result, 0, 1);
    cc_api_add_pg_string(product, "name", result, 0, 2);
    cc_api_add_pg_string(product, "status", result, 0, 3);
    cc_api_add_pg_int64(product, "price", result, 0, 4);
    cc_api_add_pg_int64(product, "compare_at_price", result, 0, 5);
    cc_api_add_pg_bool(product, "is_featured", result, 0, 6);
    cc_api_add_pg_int64(product, "sold_count", result, 0, 7);
    json_object_object_add(product, "rating", cc_api_pg_double(result, 0, 8));
    cc_api_add_pg_int64(product, "review_count", result, 0, 9);
    cc_api_add_pg_string(product, "updated_at", result, 0, 10);

    PQclear(result);
    return send_json_with_key(conn, 200, "product", product);
}

static int handle_customers(struct mg_connection *conn, cc_db *db)
{
    int page = 1;
    int limit = 20;

    if (cc_api_pagination(conn, 20, 100, &page, &limit) != 0) {
        return send_validation_error(conn, "page and limit must be positive integers.");
    }

    char q[201];
    q[0] = '\0';

    const int q_found = cc_api_query_param(conn, "q", q, sizeof q);

    if (q_found < 0) {
        return send_validation_error(conn, "q is too long.");
    }

    char pattern[256];
    pattern[0] = '\0';

    if (q_found == 1 && q[0] != '\0') {
        const int written = snprintf(pattern, sizeof pattern, "%%%s%%", q);

        if (written < 0 || (size_t)written >= sizeof pattern) {
            return send_validation_error(conn, "q is too long.");
        }
    }

    const char *filter_params[1] = { pattern[0] != '\0' ? pattern : NULL };
    PGresult *count_result = cc_db_exec(
        db,
        "SELECT count(*)::bigint FROM users u "
        "WHERE u.deleted_at IS NULL "
        "AND ($1::text IS NULL OR u.full_name ILIKE $1 "
        "OR COALESCE(u.email::text, '') ILIKE $1 "
        "OR COALESCE(u.phone, '') ILIKE $1)",
        1,
        filter_params
    );

    if (count_result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(count_result)) {
        const int sent = cc_api_send_db_error(conn, "admin customer count", count_result, db);
        PQclear(count_result);
        return sent;
    }

    long long total = PQgetisnull(count_result, 0, 0)
        ? 0
        : strtoll(PQgetvalue(count_result, 0, 0), NULL, 10);
    PQclear(count_result);

    char limit_text[32];
    char offset_text[32];
    (void)snprintf(limit_text, sizeof limit_text, "%d", limit);
    (void)snprintf(
        offset_text,
        sizeof offset_text,
        "%lld",
        (long long)(page - 1) * (long long)limit
    );

    const char *params[3] = {
        pattern[0] != '\0' ? pattern : NULL,
        limit_text,
        offset_text
    };

    PGresult *result = cc_db_exec(
        db,
        "SELECT u.id::text, u.full_name, u.email::text, u.phone, u.status, u.role, "
        "to_char(u.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "(SELECT count(*) FROM orders o WHERE o.user_id = u.id)::bigint, "
        "(SELECT COALESCE(SUM(o.total), 0) FROM orders o WHERE o.user_id = u.id "
        " AND (o.payment_status = 'paid' OR o.status = 'delivered'))::bigint, "
        "(SELECT to_char(max(o.placed_at) AT TIME ZONE 'UTC', "
        " 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') FROM orders o "
        " WHERE o.user_id = u.id) "
        "FROM users u WHERE u.deleted_at IS NULL "
        "AND ($1::text IS NULL OR u.full_name ILIKE $1 "
        "OR COALESCE(u.email::text, '') ILIKE $1 "
        "OR COALESCE(u.phone, '') ILIKE $1) "
        "ORDER BY u.created_at DESC, u.id LIMIT $2::int OFFSET $3::int",
        3,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin customer list", result, db);
        PQclear(result);
        return sent;
    }

    json_object *customers = json_object_new_array();

    if (customers == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list customers.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *customer = json_object_new_object();

        if (customer == NULL) {
            continue;
        }

        cc_api_add_pg_string(customer, "id", result, row, 0);
        cc_api_add_pg_string(customer, "full_name", result, row, 1);
        cc_api_add_pg_string(customer, "email", result, row, 2);
        cc_api_add_pg_string(customer, "phone", result, row, 3);
        cc_api_add_pg_string(customer, "status", result, row, 4);
        cc_api_add_pg_string(customer, "role", result, row, 5);
        cc_api_add_pg_string(customer, "created_at", result, row, 6);
        cc_api_add_pg_int64(customer, "order_count", result, row, 7);
        cc_api_add_pg_int64(customer, "total_spent", result, row, 8);
        cc_api_add_pg_string(customer, "last_order_at", result, row, 9);
        json_object_array_add(customers, customer);
    }

    PQclear(result);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(customers);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list customers.");
    }

    json_object_object_add(root, "customers", customers);
    json_object_object_add(root, "page", json_object_new_int(page));
    json_object_object_add(root, "limit", json_object_new_int(limit));
    json_object_object_add(root, "total", json_object_new_int64(total));

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_inventory(struct mg_connection *conn, cc_db *db)
{
    int low_stock = 0;
    char value[32];
    int found = cc_api_query_param(conn, "low_stock", value, sizeof value);

    if (found < 0) {
        return send_validation_error(conn, "low_stock has an invalid value.");
    }
    if (found == 1 && cc_api_parse_bool(value, &low_stock) != 0) {
        return send_validation_error(conn, "low_stock must be true or false.");
    }

    char expiring_text[32];
    expiring_text[0] = '\0';
    found = cc_api_query_param(conn, "expiring_days", value, sizeof value);

    if (found < 0) {
        return send_validation_error(conn, "expiring_days must be a number.");
    }
    if (found == 1) {
        long parsed = 0;

        if (cc_api_parse_long(value, 1, 3650, &parsed) != 0) {
            return send_validation_error(conn, "expiring_days must be 1 to 3650.");
        }
        (void)snprintf(expiring_text, sizeof expiring_text, "%ld", parsed);
    }

    const char *params[3] = {
        low_stock ? "true" : "false",
        expiring_text[0] != '\0' ? expiring_text : NULL,
        "10"
    };

    PGresult *result = cc_db_exec(
        db,
        "SELECT v.id::text, v.sku, v.name, p.id::text, "
        "COALESCE(NULLIF(p.name_en, ''), p.name), p.slug, "
        "b.id::text, b.batch_no, to_char(b.expiry_date, 'YYYY-MM-DD'), "
        "b.qty_remaining, "
        "COALESCE(("
        "SELECT SUM(ib.qty_remaining) FROM inventory_batches ib "
        "WHERE ib.variant_id = v.id "
        "AND (ib.expiry_date IS NULL OR ib.expiry_date >= CURRENT_DATE)"
        "), 0)::bigint "
        "FROM product_variants v JOIN products p ON p.id = v.product_id "
        "LEFT JOIN LATERAL ("
        "SELECT ib.id, ib.batch_no, ib.expiry_date, ib.qty_remaining "
        "FROM inventory_batches ib "
        "WHERE ib.variant_id = v.id AND ib.qty_remaining > 0 "
        "AND ($2::int IS NULL OR (ib.expiry_date IS NOT NULL "
        "AND ib.expiry_date <= CURRENT_DATE + $2::int)) "
        "ORDER BY ib.expiry_date NULLS LAST, ib.id"
        ") b ON true "
        "WHERE v.is_active AND p.deleted_at IS NULL "
        "AND (NOT $1::boolean OR COALESCE(("
        "SELECT SUM(ib2.qty_remaining) FROM inventory_batches ib2 "
        "WHERE ib2.variant_id = v.id "
        "AND (ib2.expiry_date IS NULL OR ib2.expiry_date >= CURRENT_DATE)"
        "), 0) <= $3::int) "
        "ORDER BY v.sku, b.expiry_date NULLS LAST, b.id LIMIT 500",
        3,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin inventory", result, db);
        PQclear(result);
        return sent;
    }

    json_object *inventory = json_object_new_array();

    if (inventory == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load inventory.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *entry = json_object_new_object();

        if (entry == NULL) {
            continue;
        }

        cc_api_add_pg_string(entry, "variant_id", result, row, 0);
        cc_api_add_pg_string(entry, "sku", result, row, 1);
        cc_api_add_pg_string(entry, "variant_name", result, row, 2);
        cc_api_add_pg_string(entry, "product_id", result, row, 3);
        cc_api_add_pg_string(entry, "product_name", result, row, 4);
        cc_api_add_pg_string(entry, "product_slug", result, row, 5);
        cc_api_add_pg_string(entry, "batch_id", result, row, 6);
        cc_api_add_pg_string(entry, "batch_no", result, row, 7);
        cc_api_add_pg_string(entry, "expiry_date", result, row, 8);
        cc_api_add_pg_int64(entry, "qty_remaining", result, row, 9);
        cc_api_add_pg_int64(entry, "variant_stock", result, row, 10);
        json_object_array_add(inventory, entry);
    }

    PQclear(result);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(inventory);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load inventory.");
    }

    json_object_object_add(root, "inventory", inventory);
    json_object_object_add(
        root,
        "low_stock_threshold",
        json_object_new_int(CC_ADMIN_LOW_STOCK)
    );

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_reviews_list(struct mg_connection *conn, cc_db *db)
{
    int page = 1;
    int limit = 20;

    if (cc_api_pagination(conn, 20, 100, &page, &limit) != 0) {
        return send_validation_error(conn, "page and limit must be positive integers.");
    }

    char status[32];
    status[0] = '\0';

    const int status_found = cc_api_query_param(conn, "status", status, sizeof status);

    if (status_found < 0) {
        return send_validation_error(conn, "status is too long.");
    }

    if (status_found == 0 || status[0] == '\0') {
        (void)cc_strlcpy(status, "pending", sizeof status);
    }

    const char *status_param = NULL;

    if (strcmp(status, "all") != 0) {
        if (strcmp(status, "pending") != 0
            && strcmp(status, "approved") != 0
            && strcmp(status, "rejected") != 0) {
            return send_validation_error(
                conn,
                "status must be pending, approved, rejected or all."
            );
        }
        status_param = status;
    }

    char product[161];
    product[0] = '\0';

    const int product_found = cc_api_query_param(conn, "product", product, sizeof product);

    if (product_found < 0) {
        return send_validation_error(conn, "product is too long.");
    }

    const char *product_param = product_found == 1 && product[0] != '\0'
        ? product
        : NULL;

    const char *count_params[2] = { status_param, product_param };
    PGresult *count_result = cc_db_exec(
        db,
        "SELECT count(*)::bigint FROM reviews r "
        "JOIN products p ON p.id = r.product_id "
        "WHERE ($1::text IS NULL OR r.status = $1) "
        "AND ($2::text IS NULL OR p.slug = $2 OR p.id::text = $2)",
        2,
        count_params
    );

    if (count_result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(count_result)) {
        const int sent = cc_api_send_db_error(conn, "admin review count", count_result, db);
        PQclear(count_result);
        return sent;
    }

    long long total = PQgetisnull(count_result, 0, 0)
        ? 0
        : strtoll(PQgetvalue(count_result, 0, 0), NULL, 10);
    PQclear(count_result);

    char limit_text[32];
    char offset_text[32];
    (void)snprintf(limit_text, sizeof limit_text, "%d", limit);
    (void)snprintf(
        offset_text,
        sizeof offset_text,
        "%lld",
        (long long)(page - 1) * (long long)limit
    );

    const char *params[4] = { status_param, product_param, limit_text, offset_text };
    PGresult *result = cc_db_exec(
        db,
        "SELECT r.id::text, r.rating, r.title, r.body, r.status, r.admin_reply, "
        "to_char(r.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "p.id::text, p.slug, COALESCE(NULLIF(p.name_en, ''), p.name), "
        "COALESCE(u.full_name, 'Guest'), COALESCE(u.email::text, '') "
        "FROM reviews r JOIN products p ON p.id = r.product_id "
        "LEFT JOIN users u ON u.id = r.user_id "
        "WHERE ($1::text IS NULL OR r.status = $1) "
        "AND ($2::text IS NULL OR p.slug = $2 OR p.id::text = $2) "
        "ORDER BY r.created_at DESC, r.id LIMIT $3::int OFFSET $4::int",
        4,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "admin review list", result, db);
        PQclear(result);
        return sent;
    }

    json_object *reviews = json_object_new_array();

    if (reviews == NULL) {
        PQclear(result);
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
        cc_api_add_pg_string(review, "status", result, row, 4);
        cc_api_add_pg_string(review, "admin_reply", result, row, 5);
        cc_api_add_pg_string(review, "created_at", result, row, 6);
        cc_api_add_pg_string(review, "product_id", result, row, 7);
        cc_api_add_pg_string(review, "product_slug", result, row, 8);
        cc_api_add_pg_string(review, "product_name", result, row, 9);
        cc_api_add_pg_string(review, "customer_name", result, row, 10);
        cc_api_add_pg_string(review, "customer_email", result, row, 11);
        json_object_array_add(reviews, review);
    }

    PQclear(result);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(reviews);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list reviews.");
    }

    json_object_object_add(root, "reviews", reviews);
    json_object_object_add(root, "page", json_object_new_int(page));
    json_object_object_add(root, "limit", json_object_new_int(limit));
    json_object_object_add(root, "total", json_object_new_int64(total));

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_review_update(
    struct mg_connection *conn,
    cc_db *db,
    const char *review_id
)
{
    if (!cc_validate_uuid(review_id)) {
        return cc_http_send_error(conn, 404, "REVIEW_NOT_FOUND", "The review was not found.");
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *status_value = NULL;
    const int status_kind = cc_api_json_field_string(body, "status", &status_value);

    if (status_kind != 1 || status_value == NULL
        || (strcmp(status_value, "approved") != 0
            && strcmp(status_value, "rejected") != 0)) {
        json_object_put(body);
        return send_validation_error(conn, "status must be approved or rejected.");
    }

    char status[32];
    (void)cc_strlcpy(status, status_value, sizeof status);

    const char *reply_value = NULL;
    const int reply_kind = cc_api_json_field_string(body, "admin_reply", &reply_value);
    const int has_reply = reply_kind == 1 || reply_kind == 2;
    char reply[8001];
    reply[0] = '\0';

    if (reply_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "admin_reply has an invalid type.");
    }
    if (reply_kind == 1 && reply_value != NULL) {
        if (cc_strlcpy(reply, reply_value, sizeof reply) >= sizeof reply) {
            json_object_put(body);
            return send_validation_error(conn, "admin_reply is too long.");
        }
        cc_trim_whitespace(reply);

        if (!cc_validate_text(reply, 0, 2000)) {
            json_object_put(body);
            return send_validation_error(conn, "admin_reply is too long.");
        }
    }

    json_object_put(body);

    if (transaction_begin(db) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[4] = {
        review_id,
        status,
        has_reply ? "true" : "false",
        reply[0] != '\0' ? reply : NULL
    };

    PGresult *update_result = cc_db_exec(
        db,
        "UPDATE reviews SET status = $2, "
        "admin_reply = CASE WHEN $3::boolean THEN $4 ELSE admin_reply END "
        "WHERE id = $1::uuid RETURNING product_id::text",
        4,
        params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result)) {
        if (update_result != NULL) {
            PQclear(update_result);
        }
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    if (PQntuples(update_result) != 1) {
        PQclear(update_result);
        transaction_rollback(db);
        return cc_http_send_error(conn, 404, "REVIEW_NOT_FOUND", "The review was not found.");
    }

    char product_id[40];
    (void)cc_strlcpy(product_id, PQgetvalue(update_result, 0, 0), sizeof product_id);
    PQclear(update_result);

    const char *product_params[1] = { product_id };
    PGresult *product_result = cc_db_exec(
        db,
        "UPDATE products SET "
        "avg_rating = COALESCE(("
        "SELECT ROUND(AVG(r.rating)::numeric, 2) FROM reviews r "
        "WHERE r.product_id = $1::uuid AND r.status = 'approved'"
        "), 0), "
        "review_count = ("
        "SELECT count(*) FROM reviews r "
        "WHERE r.product_id = $1::uuid AND r.status = 'approved'"
        ") "
        "WHERE id = $1::uuid RETURNING avg_rating::text, review_count",
        1,
        product_params
    );

    if (product_result == NULL || !cc_db_result_ok(product_result)
        || PQntuples(product_result) != 1) {
        if (product_result != NULL) {
            PQclear(product_result);
        }
        transaction_rollback(db);
        return send_db_unavailable(conn);
    }

    json_object *product = json_object_new_object();

    if (product != NULL) {
        json_object_object_add(
            product,
            "id",
            json_object_new_string(product_id)
        );
        json_object_object_add(
            product,
            "avg_rating",
            cc_api_pg_double(product_result, 0, 0)
        );
        cc_api_add_pg_int64(product, "review_count", product_result, 0, 1);
    }

    PQclear(product_result);

    if (transaction_commit(db) != 0) {
        transaction_rollback(db);
        json_object_put(product);
        return send_db_unavailable(conn);
    }

    const char *review_params[1] = { review_id };
    PGresult *review_result = cc_db_exec(
        db,
        "SELECT r.id::text, r.rating, r.title, r.body, r.status, r.admin_reply, "
        "to_char(r.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "p.id::text, p.slug, COALESCE(NULLIF(p.name_en, ''), p.name), "
        "COALESCE(u.full_name, 'Guest') "
        "FROM reviews r JOIN products p ON p.id = r.product_id "
        "LEFT JOIN users u ON u.id = r.user_id WHERE r.id = $1::uuid",
        1,
        review_params
    );

    if (review_result == NULL || !cc_db_result_ok(review_result)
        || PQntuples(review_result) != 1) {
        if (review_result != NULL) {
            PQclear(review_result);
        }
        json_object_put(product);
        return send_db_unavailable(conn);
    }

    json_object *review = json_object_new_object();

    if (review == NULL) {
        PQclear(review_result);
        json_object_put(product);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the review.");
    }

    cc_api_add_pg_string(review, "id", review_result, 0, 0);
    cc_api_add_pg_int64(review, "rating", review_result, 0, 1);
    cc_api_add_pg_string(review, "title", review_result, 0, 2);
    cc_api_add_pg_string(review, "body", review_result, 0, 3);
    cc_api_add_pg_string(review, "status", review_result, 0, 4);
    cc_api_add_pg_string(review, "admin_reply", review_result, 0, 5);
    cc_api_add_pg_string(review, "created_at", review_result, 0, 6);
    cc_api_add_pg_string(review, "product_id", review_result, 0, 7);
    cc_api_add_pg_string(review, "product_slug", review_result, 0, 8);
    cc_api_add_pg_string(review, "product_name", review_result, 0, 9);
    cc_api_add_pg_string(review, "customer_name", review_result, 0, 10);

    PQclear(review_result);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(review);
        json_object_put(product);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the review.");
    }

    json_object_object_add(root, "review", review);
    json_object_object_add(root, "product", product);

    const char *body_text = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body_text);
    json_object_put(root);
    return sent;
}

static json_object *coupon_json(const PGresult *result, int row)
{
    if (result == NULL || row < 0 || row >= PQntuples(result) || PQgetisnull(result, row, 0)) {
        return NULL;
    }

    json_object *coupon = json_object_new_object();

    if (coupon == NULL) {
        return NULL;
    }

    cc_api_add_pg_string(coupon, "id", result, row, 0);
    cc_api_add_pg_string(coupon, "code", result, row, 1);
    cc_api_add_pg_string(coupon, "description", result, row, 2);
    cc_api_add_pg_string(coupon, "type", result, row, 3);
    cc_api_add_pg_int64(coupon, "value", result, row, 4);
    cc_api_add_pg_int64(coupon, "min_order", result, row, 5);
    cc_api_add_pg_int64(coupon, "max_discount", result, row, 6);
    cc_api_add_pg_string(coupon, "starts_at", result, row, 7);
    cc_api_add_pg_string(coupon, "ends_at", result, row, 8);
    cc_api_add_pg_int64(coupon, "usage_limit", result, row, 9);
    cc_api_add_pg_int64(coupon, "per_user_limit", result, row, 10);
    cc_api_add_pg_bool(coupon, "first_order_only", result, row, 11);
    cc_api_add_pg_bool(coupon, "is_active", result, row, 12);
    cc_api_add_pg_string(coupon, "created_at", result, row, 13);

    return coupon;
}

static int handle_coupons_list(struct mg_connection *conn, cc_db *db)
{
    int page = 1;
    int limit = 20;

    if (cc_api_pagination(conn, 20, 100, &page, &limit) != 0) {
        return send_validation_error(conn, "page and limit must be positive integers.");
    }

    PGresult *count_result = cc_db_exec(
        db,
        "SELECT count(*)::bigint FROM coupons",
        0,
        NULL
    );

    if (count_result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(count_result)) {
        const int sent = cc_api_send_db_error(conn, "coupon count", count_result, db);
        PQclear(count_result);
        return sent;
    }

    long long total = PQgetisnull(count_result, 0, 0)
        ? 0
        : strtoll(PQgetvalue(count_result, 0, 0), NULL, 10);
    PQclear(count_result);

    char limit_text[32];
    char offset_text[32];
    (void)snprintf(limit_text, sizeof limit_text, "%d", limit);
    (void)snprintf(
        offset_text,
        sizeof offset_text,
        "%lld",
        (long long)(page - 1) * (long long)limit
    );

    const char *params[2] = { limit_text, offset_text };
    PGresult *result = cc_db_exec(
        db,
        "SELECT id::text, code::text, description, type, value, min_order, max_discount, "
        "to_char(starts_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(ends_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "usage_limit, per_user_limit, first_order_only, is_active, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "(SELECT count(*) FROM coupon_redemptions cr WHERE cr.coupon_id = coupons.id)::bigint "
        "FROM coupons ORDER BY created_at DESC, id LIMIT $1::int OFFSET $2::int",
        2,
        params
    );

    if (result == NULL) {
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "coupon list", result, db);
        PQclear(result);
        return sent;
    }

    json_object *coupons = json_object_new_array();

    if (coupons == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list coupons.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *coupon = coupon_json(result, row);

        if (coupon == NULL) {
            continue;
        }

        cc_api_add_pg_int64(coupon, "redemption_count", result, row, 14);
        json_object_array_add(coupons, coupon);
    }

    PQclear(result);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(coupons);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list coupons.");
    }

    json_object_object_add(root, "coupons", coupons);
    json_object_object_add(root, "page", json_object_new_int(page));
    json_object_object_add(root, "limit", json_object_new_int(limit));
    json_object_object_add(root, "total", json_object_new_int64(total));

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_coupon_create(struct mg_connection *conn, cc_db *db)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *code_value = NULL;
    const char *type_value = NULL;
    const char *description_value = NULL;

    if (cc_api_json_field_string(body, "code", &code_value) != 1
        || code_value == NULL
        || cc_api_json_field_string(body, "type", &type_value) != 1
        || type_value == NULL) {
        json_object_put(body);
        return send_validation_error(conn, "code and type are required.");
    }

    char code[41];
    char code_upper[41];

    if (cc_strlcpy(code, code_value, sizeof code) >= sizeof code) {
        json_object_put(body);
        return send_validation_error(conn, "code must be 2 to 40 characters.");
    }
    cc_trim_whitespace(code);

    if (!cc_validate_text(code, 2, 40)) {
        json_object_put(body);
        return send_validation_error(conn, "code must be 2 to 40 characters.");
    }

    for (size_t index = 0; code[index] != '\0'; ++index) {
        const unsigned char ch = (unsigned char)code[index];

        if (!isalnum(ch) && ch != '_' && ch != '-') {
            json_object_put(body);
            return send_validation_error(
                conn,
                "code may contain letters, digits, underscores and hyphens."
            );
        }
        code_upper[index] = (char)toupper(ch);
    }
    code_upper[strlen(code)] = '\0';

    char type[24];

    if (cc_strlcpy(type, type_value, sizeof type) >= sizeof type
        || (strcmp(type, "percent") != 0
            && strcmp(type, "fixed") != 0
            && strcmp(type, "free_shipping") != 0)) {
        json_object_put(body);
        return send_validation_error(conn, "type must be percent, fixed or free_shipping.");
    }

    char description[801];
    description[0] = '\0';
    const int description_kind = cc_api_json_field_string(body, "description", &description_value);

    if (description_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "description has an invalid type.");
    }
    if (description_kind == 1 && description_value != NULL
        && !cc_text_is_blank(description_value)) {
        if (cc_strlcpy(description, description_value, sizeof description) >= sizeof description) {
            json_object_put(body);
            return send_validation_error(conn, "description is too long.");
        }
        cc_trim_whitespace(description);

        if (!cc_validate_text(description, 1, 200)) {
            json_object_put(body);
            return send_validation_error(conn, "description must be at most 200 characters.");
        }
    }

    long long value = 0;
    const int value_kind = cc_api_json_field_int64(
        body,
        "value",
        0,
        1000000000000LL,
        &value
    );

    if (value_kind != 1) {
        json_object_put(body);
        return send_validation_error(conn, "value is required.");
    }

    if (strcmp(type, "percent") == 0 && (value < 1 || value > 100)) {
        json_object_put(body);
        return send_validation_error(conn, "percent value must be 1 to 100.");
    }

    long long min_order = 0;
    const int min_kind = cc_api_json_field_int64(
        body,
        "min_order",
        0,
        1000000000000LL,
        &min_order
    );

    if (min_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "min_order is out of range.");
    }

    json_object *max_value = NULL;
    int has_max = 0;
    int max_is_null = 0;
    long long max_discount = 0;

    if (json_object_object_get_ex(body, "max_discount", &max_value)) {
        has_max = 1;

        if (max_value == NULL || json_object_is_type(max_value, json_type_null)) {
            max_is_null = 1;
        } else if (!json_object_is_type(max_value, json_type_int)) {
            json_object_put(body);
            return send_validation_error(conn, "max_discount must be an integer or null.");
        } else {
            max_discount = (long long)json_object_get_int64(max_value);

            if (max_discount < 0 || max_discount > 1000000000000LL) {
                json_object_put(body);
                return send_validation_error(conn, "max_discount is out of range.");
            }
        }
    }

    long long usage_limit = 0;
    const int usage_kind = cc_api_json_field_int64(
        body,
        "usage_limit",
        1,
        1000000000LL,
        &usage_limit
    );

    if (usage_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "usage_limit must be a positive integer.");
    }

    long long per_user_limit = 0;
    const int per_user_kind = cc_api_json_field_int64(
        body,
        "per_user_limit",
        1,
        1000000000LL,
        &per_user_limit
    );

    if (per_user_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "per_user_limit must be a positive integer.");
    }

    int first_order_only = 0;
    const int first_kind = cc_api_json_field_bool(body, "first_order_only", &first_order_only);

    if (first_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "first_order_only must be a boolean.");
    }

    int is_active = 1;
    const int active_kind = cc_api_json_field_bool(body, "is_active", &is_active);

    if (active_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "is_active must be a boolean.");
    }

    const char *starts_value = NULL;
    const char *ends_value = NULL;

    const int starts_kind = cc_api_json_field_string(body, "starts_at", &starts_value);
    const int ends_kind = cc_api_json_field_string(body, "ends_at", &ends_value);

    if (starts_kind == -1 || ends_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "starts_at and ends_at must be timestamps.");
    }

    char starts_at[64];
    char ends_at[64];
    starts_at[0] = '\0';
    ends_at[0] = '\0';

    if (starts_kind == 1 && starts_value != NULL) {
        if (cc_strlcpy(starts_at, starts_value, sizeof starts_at) >= sizeof starts_at) {
            json_object_put(body);
            return send_validation_error(conn, "starts_at is too long.");
        }
    }
    if (ends_kind == 1 && ends_value != NULL) {
        if (cc_strlcpy(ends_at, ends_value, sizeof ends_at) >= sizeof ends_at) {
            json_object_put(body);
            return send_validation_error(conn, "ends_at is too long.");
        }
    }

    json_object_put(body);

    char value_text[32];
    char min_text[32];
    char max_text[32];
    char usage_text[32];
    char per_user_text[32];
    (void)snprintf(value_text, sizeof value_text, "%lld", value);
    (void)snprintf(min_text, sizeof min_text, "%lld", min_order);
    (void)snprintf(max_text, sizeof max_text, "%lld", max_discount);
    (void)snprintf(usage_text, sizeof usage_text, "%lld", usage_limit);
    (void)snprintf(per_user_text, sizeof per_user_text, "%lld", per_user_limit);

    const char *params[12] = {
        code_upper,
        description[0] != '\0' ? description : NULL,
        type,
        value_text,
        min_text,
        has_max && !max_is_null ? max_text : NULL,
        starts_at[0] != '\0' ? starts_at : NULL,
        ends_at[0] != '\0' ? ends_at : NULL,
        usage_kind == 1 ? usage_text : NULL,
        per_user_kind == 1 ? per_user_text : NULL,
        first_order_only ? "true" : "false",
        is_active ? "true" : "false"
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO coupons "
        "(code, description, type, value, min_order, max_discount, starts_at, ends_at, "
        "usage_limit, per_user_limit, first_order_only, is_active) "
        "VALUES ($1::citext, $2, $3, $4::bigint, $5::bigint, $6::bigint, "
        "COALESCE($7::timestamptz, now()), $8::timestamptz, "
        "$9::int, $10::int, $11::boolean, $12::boolean) "
        "RETURNING id::text, code::text, description, type, value, min_order, max_discount, "
        "to_char(starts_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(ends_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "usage_limit, per_user_limit, first_order_only, is_active, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')",
        12,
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

        if (sqlstate_copy[0] != '\0'
            && (strcmp(sqlstate_copy, "23505") == 0
                || strcmp(sqlstate_copy, "23514") == 0
                || strcmp(sqlstate_copy, "22007") == 0
                || strcmp(sqlstate_copy, "22008") == 0)) {
            if (strcmp(sqlstate_copy, "23505") == 0) {
                return cc_http_send_error(
                    conn,
                    409,
                    "COUPON_EXISTS",
                    "A coupon with this code already exists."
                );
            }
            return send_validation_error(conn, "The coupon values are invalid.");
        }

        return send_db_unavailable(conn);
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the coupon.");
    }

    json_object *coupon = coupon_json(result, 0);

    if (coupon == NULL) {
        PQclear(result);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the coupon.");
    }

    PQclear(result);
    return send_json_with_key(conn, 201, "coupon", coupon);
}

int cc_admin_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    cc_auth_context context;
    const int auth_status = cc_auth_authenticate(conn, &app->config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/admin", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, app->config.database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *role_params[1] = { context.user_id };
    PGresult *role_result = cc_db_exec(
        &db,
        "SELECT role, status FROM users "
        "WHERE id = $1::uuid AND deleted_at IS NULL",
        1,
        role_params
    );

    if (role_result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(role_result)) {
        const int sent = cc_api_send_db_error(conn, "admin role", role_result, &db);
        PQclear(role_result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(role_result) != 1) {
        PQclear(role_result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 401, "INVALID_TOKEN", "The account is not available.");
    }

    char role[32];
    char status[32];
    (void)cc_strlcpy(role, PQgetvalue(role_result, 0, 0), sizeof role);
    (void)cc_strlcpy(status, PQgetvalue(role_result, 0, 1), sizeof status);
    PQclear(role_result);

    if (strcmp(status, "active") != 0) {
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            403,
            "ACCOUNT_DISABLED",
            "This account has been disabled."
        );
    }

    if (!admin_role_allowed(role)) {
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            403,
            "FORBIDDEN",
            "This account does not have admin access."
        );
    }

    const int extra_status = cc_admin_extra_dispatch(
        conn,
        &db,
        &app->config,
        &context,
        role,
        suffix
    );

    if (extra_status != -2) {
        cc_db_close(&db);
        return extra_status;
    }

    int sent = 0;

    if (strcmp(suffix, "/dashboard") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            sent = cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        } else {
            sent = handle_dashboard(conn, &db);
        }
    } else if (strcmp(suffix, "/orders") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            sent = cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        } else {
            sent = handle_orders_list(conn, &db);
        }
    } else if (strncmp(suffix, "/orders/", 8) == 0) {
        const char *raw = suffix + 8;
        const char *slash = strchr(raw, '/');
        const int is_status = slash != NULL && strcmp(slash, "/status") == 0;
        const int is_shipping = slash != NULL && strcmp(slash, "/shipping") == 0;

        if ((!is_status && !is_shipping) || slash == raw) {
            sent = cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
        } else {
            const size_t id_length = (size_t)(slash - raw);
            char encoded[64];

            if (id_length >= sizeof encoded) {
                sent = cc_http_send_error(
                    conn,
                    404,
                    "ORDER_NOT_FOUND",
                    "The order was not found."
                );
            } else {
                memcpy(encoded, raw, id_length);
                encoded[id_length] = '\0';

                char decoded[64];

                if (cc_api_decode_path(encoded, decoded, sizeof decoded) != 0) {
                    sent = cc_http_send_error(
                        conn,
                        404,
                        "ORDER_NOT_FOUND",
                        "The order was not found."
                    );
                } else if (!cc_http_is_method(conn, "PATCH")) {
                    sent = cc_http_send_method_not_allowed(
                        conn,
                        "PATCH",
                        "Use PATCH for this endpoint."
                    );
                } else if (is_status) {
                    sent = handle_order_status(conn, &db, &context, decoded);
                } else {
                    sent = handle_order_shipping(conn, &db, &context, decoded);
                }
            }
        }
    } else if (strcmp(suffix, "/products") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            sent = cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        } else {
            sent = handle_products_list(conn, &db);
        }
    } else if (strncmp(suffix, "/products/", 10) == 0) {
        const char *raw = suffix + 10;

        if (raw[0] == '\0' || strchr(raw, '/') != NULL) {
            sent = cc_http_send_error(
                conn,
                404,
                "PRODUCT_NOT_FOUND",
                "The product was not found."
            );
        } else {
            char decoded[64];

            if (cc_api_decode_path(raw, decoded, sizeof decoded) != 0) {
                sent = cc_http_send_error(
                    conn,
                    404,
                    "PRODUCT_NOT_FOUND",
                    "The product was not found."
                );
            } else if (!cc_http_is_method(conn, "PATCH")) {
                sent = cc_http_send_method_not_allowed(
                    conn,
                    "PATCH",
                    "Use PATCH for this endpoint."
                );
            } else {
                sent = handle_product_update(conn, &db, decoded);
            }
        }
    } else if (strcmp(suffix, "/customers") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            sent = cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        } else {
            sent = handle_customers(conn, &db);
        }
    } else if (strcmp(suffix, "/inventory") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            sent = cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        } else {
            sent = handle_inventory(conn, &db);
        }
    } else if (strcmp(suffix, "/reviews") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            sent = cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        } else {
            sent = handle_reviews_list(conn, &db);
        }
    } else if (strncmp(suffix, "/reviews/", 9) == 0) {
        const char *raw = suffix + 9;

        if (raw[0] == '\0' || strchr(raw, '/') != NULL) {
            sent = cc_http_send_error(
                conn,
                404,
                "REVIEW_NOT_FOUND",
                "The review was not found."
            );
        } else {
            char decoded[64];

            if (cc_api_decode_path(raw, decoded, sizeof decoded) != 0) {
                sent = cc_http_send_error(
                    conn,
                    404,
                    "REVIEW_NOT_FOUND",
                    "The review was not found."
                );
            } else if (!cc_http_is_method(conn, "PATCH")) {
                sent = cc_http_send_method_not_allowed(
                    conn,
                    "PATCH",
                    "Use PATCH for this endpoint."
                );
            } else {
                sent = handle_review_update(conn, &db, decoded);
            }
        }
    } else if (strcmp(suffix, "/coupons") == 0) {
        if (cc_http_is_method(conn, "GET") || cc_http_is_method(conn, "HEAD")) {
            sent = handle_coupons_list(conn, &db);
        } else if (cc_http_is_method(conn, "POST")) {
            sent = handle_coupon_create(conn, &db);
        } else {
            sent = cc_http_send_method_not_allowed(
                conn,
                "GET, HEAD, POST",
                "Use GET or POST for this endpoint."
            );
        }
    } else {
        sent = cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    cc_db_close(&db);
    return sent;
}
