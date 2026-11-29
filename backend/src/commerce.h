#ifndef CROSSCART_COMMERCE_H
#define CROSSCART_COMMERCE_H

#include "civetweb.h"
#include "db.h"

#include <json-c/json.h>
#include <libpq-fe.h>

/* CivetWeb request handlers. */
int cc_commerce_checkout_handle(struct mg_connection *conn, void *cbdata);
int cc_commerce_orders_handle(struct mg_connection *conn, void *cbdata);
int cc_commerce_payments_handle(struct mg_connection *conn, void *cbdata);

/*
 * Load the public order detail object (items, allocations, history, payments).
 * Returns NULL on failure; out_found reports existence and out_error receives
 * a failed PGresult owned by the caller.
 */
json_object *cc_commerce_order_json(
    cc_db *db,
    const char *order_id,
    int *out_found,
    PGresult **out_error
);

/* Restore allocated batches for an order. Returns 0 on success, -1 on error. */
int cc_commerce_restock_order(
    cc_db *db,
    const char *order_id,
    const char *reason,
    const char *actor_id
);

#endif /* CROSSCART_COMMERCE_H */
