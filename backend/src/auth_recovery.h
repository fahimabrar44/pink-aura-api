#ifndef CROSSCART_AUTH_RECOVERY_H
#define CROSSCART_AUTH_RECOVERY_H

#include "civetweb.h"

int cc_auth_recovery_forgot_handle(struct mg_connection *conn, void *cbdata);
int cc_auth_recovery_reset_handle(struct mg_connection *conn, void *cbdata);
int cc_auth_recovery_verify_handle(struct mg_connection *conn, void *cbdata);
int cc_auth_recovery_resend_handle(struct mg_connection *conn, void *cbdata);

#endif /* CROSSCART_AUTH_RECOVERY_H */
