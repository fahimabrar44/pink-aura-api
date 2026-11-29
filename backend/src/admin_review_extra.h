#ifndef CROSSCART_ADMIN_REVIEW_EXTRA_H
#define CROSSCART_ADMIN_REVIEW_EXTRA_H

#include "civetweb.h"
#include "db.h"

int cc_admin_review_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const char *suffix
);

#endif /* CROSSCART_ADMIN_REVIEW_EXTRA_H */
