#ifndef CROSSCART_ADMIN_H
#define CROSSCART_ADMIN_H

#include "civetweb.h"

/* CivetWeb request handler for /api/v1/admin. */
int cc_admin_handle(struct mg_connection *conn, void *cbdata);

#endif /* CROSSCART_ADMIN_H */
