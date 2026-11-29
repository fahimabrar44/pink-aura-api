#ifndef CROSSCART_ADMIN_CATEGORY_EXTRA_H
#define CROSSCART_ADMIN_CATEGORY_EXTRA_H

#include "auth.h"
#include "civetweb.h"
#include "db.h"

int cc_admin_category_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_auth_context *context,
    const char *suffix
);

#endif /* CROSSCART_ADMIN_CATEGORY_EXTRA_H */
