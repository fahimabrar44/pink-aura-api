#ifndef CROSSCART_ADMIN_EXTRA_H
#define CROSSCART_ADMIN_EXTRA_H

#include "auth.h"
#include "config.h"
#include "civetweb.h"
#include "db.h"

/*
 * Handle the extended admin surface. Returns the HTTP status already sent,
 * or -2 when the suffix is not handled here and the caller should continue
 * with the original admin dispatcher.
 */
int cc_admin_extra_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_config *config,
    const cc_auth_context *context,
    const char *role,
    const char *suffix
);

#endif /* CROSSCART_ADMIN_EXTRA_H */
