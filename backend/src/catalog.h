#ifndef CROSSCART_CATALOG_H
#define CROSSCART_CATALOG_H

#include "civetweb.h"

/* CivetWeb request handler for /api/v1/categories and /api/v1/products. */
int cc_catalog_handle(struct mg_connection *conn, void *cbdata);

#endif /* CROSSCART_CATALOG_H */
