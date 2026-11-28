#ifndef CROSSCART_ACCOUNT_H
#define CROSSCART_ACCOUNT_H

#include "civetweb.h"

/* CivetWeb request handler for /api/v1/account. */
int cc_account_handle(struct mg_connection *conn, void *cbdata);

#endif /* CROSSCART_ACCOUNT_H */
