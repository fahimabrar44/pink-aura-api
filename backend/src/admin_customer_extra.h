#ifndef CROSSCART_ADMIN_CUSTOMER_EXTRA_H
#define CROSSCART_ADMIN_CUSTOMER_EXTRA_H

#include "auth.h"
#include "config.h"
#include "civetweb.h"
#include "db.h"

int cc_admin_customer_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_config *config,
    const cc_auth_context *context,
    const char *role,
    const char *suffix
);

#endif /* CROSSCART_ADMIN_CUSTOMER_EXTRA_H */
