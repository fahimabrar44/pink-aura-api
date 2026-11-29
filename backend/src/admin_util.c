#include "admin_util.h"

#include "api_util.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <string.h>

int cc_admin_send_validation(struct mg_connection *conn, const char *message)
{
    return cc_http_send_error(
        conn,
        400,
        "VALIDATION_ERROR",
        message != NULL ? message : "The request is invalid."
    );
}

int cc_admin_send_db_unavailable(struct mg_connection *conn)
{
    return cc_http_send_error(
        conn,
        503,
        "SERVICE_UNAVAILABLE",
        "The database is temporarily unavailable."
    );
}

int cc_admin_transaction_begin(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "BEGIN", 0, NULL);

    if (result == NULL) {
        return -1;
    }

    const int ok = cc_db_result_ok(result);
    PQclear(result);
    return ok ? 0 : -1;
}

int cc_admin_transaction_commit(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "COMMIT", 0, NULL);

    if (result == NULL) {
        return -1;
    }

    const int ok = cc_db_result_ok(result);
    PQclear(result);
    return ok ? 0 : -1;
}

int cc_admin_transaction_rollback(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "ROLLBACK", 0, NULL);

    if (result == NULL) {
        return -1;
    }

    PQclear(result);
    return 0;
}

int cc_admin_send_json_key(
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

int cc_admin_copy_trimmed(
    const char *value,
    char *out,
    size_t out_size,
    size_t minimum,
    size_t maximum
)
{
    if (value == NULL || out == NULL || out_size == 0
        || cc_strlcpy(out, value, out_size) >= out_size) {
        return -1;
    }

    cc_trim_whitespace(out);

    if (!cc_validate_text(out, minimum, maximum)) {
        return -1;
    }

    return 0;
}

int cc_admin_json_string(
    json_object *object,
    const char *key,
    char *out,
    size_t out_size,
    int *present
)
{
    const char *value = NULL;
    const int kind = cc_api_json_field_string(object, key, &value);

    if (present != NULL) {
        *present = kind == 1;
    }

    if (kind == -1) {
        return -1;
    }

    if (kind != 1) {
        return 0;
    }

    if (out_size == 0) {
        return -1;
    }

    return cc_strlcpy(out, value != NULL ? value : "", out_size) >= out_size ? -1 : 0;
}

int cc_admin_json_bool(
    json_object *object,
    const char *key,
    int *out,
    int *present
)
{
    int value = 0;
    const int kind = cc_api_json_field_bool(object, key, &value);

    if (present != NULL) {
        *present = kind == 1;
    }

    if (kind == -1) {
        return -1;
    }

    if (kind == 1 && out != NULL) {
        *out = value;
    }

    return 0;
}

int cc_admin_json_int64(
    json_object *object,
    const char *key,
    long long minimum,
    long long maximum,
    long long *out,
    int *present
)
{
    long long value = 0;
    const int kind = cc_api_json_field_int64(object, key, minimum, maximum, &value);

    if (present != NULL) {
        *present = kind == 1;
    }

    if (kind == -1) {
        return -1;
    }

    if (kind == 1 && out != NULL) {
        *out = value;
    }

    return 0;
}

void cc_admin_audit(
    cc_db *db,
    const char *actor_id,
    const char *action,
    const char *entity_type,
    const char *entity_id,
    json_object *before,
    json_object *after
)
{
    if (db == NULL || actor_id == NULL || action == NULL || entity_type == NULL
        || entity_id == NULL) {
        return;
    }

    const char *before_text = before != NULL
        ? json_object_to_json_string_ext(before, JSON_C_TO_STRING_PLAIN)
        : NULL;
    const char *after_text = after != NULL
        ? json_object_to_json_string_ext(after, JSON_C_TO_STRING_PLAIN)
        : NULL;

    const char *params[6] = {
        actor_id,
        action,
        entity_type,
        entity_id,
        before_text,
        after_text
    };

    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO audit_logs (actor_id, action, entity_type, entity_id, before, after) "
        "VALUES ($1::uuid, $2, $3, $4, $5::jsonb, $6::jsonb)",
        6,
        params
    );

    if (result != NULL) {
        PQclear(result);
    }
}
