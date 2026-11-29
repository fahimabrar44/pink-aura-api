#ifndef CROSSCART_CONTENT_H
#define CROSSCART_CONTENT_H

#include "civetweb.h"

/* CivetWeb request handler for /api/v1/content. */
int cc_content_handle(struct mg_connection *conn, void *cbdata);

#endif /* CROSSCART_CONTENT_H */
