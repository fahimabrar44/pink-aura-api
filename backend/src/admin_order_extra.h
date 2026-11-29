#ifndef CROSSCART_ADMIN_ORDER_EXTRA_H
#define CROSSCART_ADMIN_ORDER_EXTRA_H

#include "civetweb.h"
#include "db.h"

int cc_admin_order_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const char *suffix
);

#endif /* CROSSCART_ADMIN_ORDER_EXTRA_H */
