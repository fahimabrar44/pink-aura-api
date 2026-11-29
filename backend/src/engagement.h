#ifndef CROSSCART_ENGAGEMENT_H
#define CROSSCART_ENGAGEMENT_H

#include "civetweb.h"

/* CivetWeb request handler for /api/v1/wishlist. */
int cc_engagement_wishlist_handle(struct mg_connection *conn, void *cbdata);

/*
 * Handle /api/v1/products/{slug}/reviews.
 * Returns -1 when the suffix is not a reviews path (no response sent).
 */
int cc_engagement_product_suffix(
    struct mg_connection *conn,
    void *cbdata,
    const char *suffix
);

#endif /* CROSSCART_ENGAGEMENT_H */
