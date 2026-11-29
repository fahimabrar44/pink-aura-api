#ifndef CROSSCART_ADMIN_UTIL_H
#define CROSSCART_ADMIN_UTIL_H

#include "civetweb.h"
#include "db.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stddef.h>

int cc_admin_send_validation(struct mg_connection *conn, const char *message);
int cc_admin_send_db_unavailable(struct mg_connection *conn);
int cc_admin_transaction_begin(cc_db *db);
int cc_admin_transaction_commit(cc_db *db);
int cc_admin_transaction_rollback(cc_db *db);
int cc_admin_send_json_key(
    struct mg_connection *conn,
    int status,
    const char *key,
    json_object *value
);
int cc_admin_copy_trimmed(
    const char *value,
    char *out,
    size_t out_size,
    size_t minimum,
    size_t maximum
);
int cc_admin_json_string(
    json_object *object,
    const char *key,
    char *out,
    size_t out_size,
    int *present
);
int cc_admin_json_bool(
    json_object *object,
    const char *key,
    int *out,
    int *present
);
int cc_admin_json_int64(
    json_object *object,
    const char *key,
    long long minimum,
    long long maximum,
    long long *out,
    int *present
);
void cc_admin_audit(
    cc_db *db,
    const char *actor_id,
    const char *action,
    const char *entity_type,
    const char *entity_id,
    json_object *before,
    json_object *after
);

#endif /* CROSSCART_ADMIN_UTIL_H */
