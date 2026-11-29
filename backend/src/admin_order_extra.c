#include "admin_order_extra.h"

#include "api_util.h"
#include "commerce.h"
#include "http.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <string.h>

int cc_admin_order_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const char *suffix
)
{
    if (strncmp(suffix, "/orders/", 8) != 0) {
        return -2;
    }

    const char *rest = suffix + 8;

    if (rest[0] == '\0' || strchr(rest, '/') != NULL) {
        return -2;
    }

    char order_id[64];

    if (cc_api_decode_path(rest, order_id, sizeof order_id) != 0) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    if (!cc_validate_uuid(order_id)) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
        return -2;
    }

    int found = 0;
    PGresult *error_result = NULL;
    json_object *order = cc_commerce_order_json(db, order_id, &found, &error_result);

    if (error_result != NULL) {
        const int sent = cc_api_send_db_error(conn, "admin order detail", error_result, db);
        PQclear(error_result);
        return sent;
    }

    if (order == NULL || !found) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(order);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the order.");
    }

    json_object_object_add(root, "order", order);
    const char *rendered = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, rendered);
    json_object_put(root);
    return sent;
}
