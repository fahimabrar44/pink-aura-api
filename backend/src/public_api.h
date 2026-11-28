#ifndef CROSSCART_PUBLIC_API_H
#define CROSSCART_PUBLIC_API_H

#include "civetweb.h"

/* CivetWeb request handlers for public content endpoints. */
int cc_public_newsletter_handle(struct mg_connection *conn, void *cbdata);
int cc_public_contact_handle(struct mg_connection *conn, void *cbdata);

#endif /* CROSSCART_PUBLIC_API_H */
