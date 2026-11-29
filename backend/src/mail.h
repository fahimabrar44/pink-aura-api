#ifndef CROSSCART_MAIL_H
#define CROSSCART_MAIL_H

#include "config.h"

#include <stddef.h>

/*
 * Send a plain-text UTF-8 email through the configured SMTP server.
 *
 * Returns:
 *   0  sent successfully
 *  -1  SMTP configured but sending failed
 *  -2  SMTP is not configured (caller should queue the message)
 *  -3  invalid recipient/subject/body
 */
int cc_mail_send(
    const cc_config *config,
    const char *to,
    const char *subject,
    const char *body,
    char *error,
    size_t error_size
);

int cc_mail_configured(const cc_config *config);

#endif /* CROSSCART_MAIL_H */
