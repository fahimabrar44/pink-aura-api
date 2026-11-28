#ifndef CROSSCART_UTIL_IDS_H
#define CROSSCART_UTIL_IDS_H

/*
 * Fill out with 32 lowercase hex characters + NUL (16 random bytes).
 * Returns 0 on success, -1 if the CSPRNG failed.
 */
int cc_request_id(char out[33]);

#endif /* CROSSCART_UTIL_IDS_H */
