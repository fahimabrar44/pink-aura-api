#ifndef CROSSCART_JWT_H
#define CROSSCART_JWT_H

#include <stddef.h>

typedef enum cc_jwt_result {
    CC_JWT_OK = 0,
    CC_JWT_INVALID = 1,
    CC_JWT_EXPIRED = 2
} cc_jwt_result;

typedef struct cc_jwt_claims {
    char sub[40];
    char role[32];
    char sid[40];
    long long iat;
    long long exp;
} cc_jwt_claims;

/* Base64url without padding. Returns 0 on success, -1 on invalid arguments. */
int cc_jwt_base64url_encode(
    const unsigned char *data,
    size_t data_length,
    char *out,
    size_t out_size
);

/* Strict base64url decoder (padding is rejected). */
int cc_jwt_base64url_decode(
    const char *input,
    unsigned char *out,
    size_t out_size,
    size_t *out_length
);

/*
 * Build an HS256 access token with sub, role, sid, iat, exp and type=access.
 * Returns 0 on success, -1 on failure or a too-small output buffer.
 */
int cc_jwt_encode_hs256(
    const char *secret,
    const char *sub,
    const char *role,
    const char *sid,
    long long ttl_seconds,
    char *out,
    size_t out_size
);

/*
 * Verify an access token. Signature, alg, exp and type are checked.
 * claims may be NULL when only validity is needed.
 */
cc_jwt_result cc_jwt_verify_hs256(
    const char *secret,
    const char *token,
    cc_jwt_claims *claims
);

#endif /* CROSSCART_JWT_H */
