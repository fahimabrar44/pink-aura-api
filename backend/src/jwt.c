#include "jwt.h"

#include <json-c/json.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CC_JWT_MAX_TOKEN_LENGTH 4096u

static const char base64url_alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static int base64url_value(unsigned char character)
{
    if (character >= 'A' && character <= 'Z') {
        return (int)(character - 'A');
    }
    if (character >= 'a' && character <= 'z') {
        return (int)(character - 'a') + 26;
    }
    if (character >= '0' && character <= '9') {
        return (int)(character - '0') + 52;
    }
    if (character == '-') {
        return 62;
    }
    if (character == '_') {
        return 63;
    }

    return -1;
}

int cc_jwt_base64url_encode(
    const unsigned char *data,
    size_t data_length,
    char *out,
    size_t out_size
)
{
    if (out == NULL || out_size == 0 || (data == NULL && data_length > 0)) {
        return -1;
    }

    const size_t encoded_length = ((data_length + 2) / 3) * 4;

    if (encoded_length + 1 > out_size) {
        return -1;
    }

    size_t input_position = 0;
    size_t output_position = 0;

    while (input_position + 3 <= data_length) {
        const uint32_t block = ((uint32_t)data[input_position] << 16)
            | ((uint32_t)data[input_position + 1] << 8)
            | (uint32_t)data[input_position + 2];

        out[output_position + 0] = base64url_alphabet[(block >> 18) & 0x3fu];
        out[output_position + 1] = base64url_alphabet[(block >> 12) & 0x3fu];
        out[output_position + 2] = base64url_alphabet[(block >> 6) & 0x3fu];
        out[output_position + 3] = base64url_alphabet[block & 0x3fu];

        input_position += 3;
        output_position += 4;
    }

    const size_t remaining = data_length - input_position;

    if (remaining == 1) {
        const uint32_t block = (uint32_t)data[input_position] << 16;
        out[output_position + 0] = base64url_alphabet[(block >> 18) & 0x3fu];
        out[output_position + 1] = base64url_alphabet[(block >> 12) & 0x3fu];
        output_position += 2;
    } else if (remaining == 2) {
        const uint32_t block = ((uint32_t)data[input_position] << 16)
            | ((uint32_t)data[input_position + 1] << 8);
        out[output_position + 0] = base64url_alphabet[(block >> 18) & 0x3fu];
        out[output_position + 1] = base64url_alphabet[(block >> 12) & 0x3fu];
        out[output_position + 2] = base64url_alphabet[(block >> 6) & 0x3fu];
        output_position += 3;
    }

    out[output_position] = '\0';
    return 0;
}

int cc_jwt_base64url_decode(
    const char *input,
    unsigned char *out,
    size_t out_size,
    size_t *out_length
)
{
    if (input == NULL || out_length == NULL || out == NULL) {
        return -1;
    }

    const size_t input_length = strlen(input);
    uint32_t accumulator = 0;
    unsigned int bits = 0;
    size_t output_position = 0;

    for (size_t input_position = 0; input_position < input_length; ++input_position) {
        const int value = base64url_value((unsigned char)input[input_position]);

        if (value < 0) {
            return -1;
        }

        accumulator = (accumulator << 6) | (uint32_t)value;
        bits += 6;

        while (bits >= 8) {
            bits -= 8;

            if (output_position >= out_size) {
                return -1;
            }

            out[output_position] = (unsigned char)((accumulator >> bits) & 0xffu);
            output_position += 1;
        }

        if (bits > 0) {
            accumulator &= (1u << bits) - 1u;
        } else {
            accumulator = 0;
        }
    }

    if (bits == 6) {
        return -1;
    }

    if (bits > 0 && accumulator != 0) {
        return -1;
    }

    *out_length = output_position;
    return 0;
}

static int hmac_sha256(
    const char *secret,
    const char *message,
    unsigned char *digest,
    unsigned int *digest_length
)
{
    if (secret == NULL || message == NULL || digest == NULL || digest_length == NULL) {
        return -1;
    }

    const size_t secret_length = strlen(secret);
    const size_t message_length = strlen(message);

    if (secret_length == 0 || secret_length > (size_t)INT_MAX
        || message_length > (size_t)INT_MAX) {
        return -1;
    }

    unsigned int length = 0;
    const unsigned char *result = HMAC(
        EVP_sha256(),
        secret,
        (int)secret_length,
        (const unsigned char *)message,
        message_length,
        digest,
        &length
    );

    if (result == NULL || length == 0) {
        return -1;
    }

    *digest_length = length;
    return 0;
}

int cc_jwt_encode_hs256(
    const char *secret,
    const char *sub,
    const char *role,
    const char *sid,
    long long ttl_seconds,
    char *out,
    size_t out_size
)
{
    if (secret == NULL || secret[0] == '\0' || sub == NULL || sub[0] == '\0'
        || role == NULL || role[0] == '\0' || out == NULL || out_size == 0) {
        return -1;
    }

    char header_base64[128];
    char payload_base64[1024];
    char signature_base64[64];
    char signing_input[1800];

    const unsigned char header_bytes[] = { '{', '"', 'a', 'l', 'g', '"', ':', '"', 'H', 'S',
                                           '2', '5', '6', '"', ',', '"', 't', 'y', 'p', '"',
                                           ':', '"', 'J', 'W', 'T', '"', '}' };

    if (cc_jwt_base64url_encode(
            header_bytes,
            sizeof header_bytes,
            header_base64,
            sizeof header_base64
        )
        != 0) {
        return -1;
    }

    const time_t now_time = time(NULL);

    if (now_time == (time_t)-1) {
        return -1;
    }

    const long long issued_at = (long long)now_time;
    const long long expires_at = issued_at + ttl_seconds;

    json_object *payload = json_object_new_object();

    if (payload == NULL) {
        return -1;
    }

    json_object_object_add(payload, "sub", json_object_new_string(sub));
    json_object_object_add(payload, "role", json_object_new_string(role));

    if (sid != NULL && sid[0] != '\0') {
        json_object_object_add(payload, "sid", json_object_new_string(sid));
    }

    json_object_object_add(payload, "iat", json_object_new_int64(issued_at));
    json_object_object_add(payload, "exp", json_object_new_int64(expires_at));
    json_object_object_add(payload, "type", json_object_new_string("access"));

    const char *payload_json = json_object_to_json_string_ext(payload, JSON_C_TO_STRING_PLAIN);
    const size_t payload_json_length = payload_json != NULL ? strlen(payload_json) : 0;

    if (payload_json == NULL
        || cc_jwt_base64url_encode(
               (const unsigned char *)payload_json,
               payload_json_length,
               payload_base64,
               sizeof payload_base64
           )
               != 0) {
        json_object_put(payload);
        return -1;
    }

    const int signing_length = snprintf(
        signing_input,
        sizeof signing_input,
        "%s.%s",
        header_base64,
        payload_base64
    );

    json_object_put(payload);

    if (signing_length < 0 || (size_t)signing_length >= sizeof signing_input) {
        return -1;
    }

    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_length = 0;

    if (hmac_sha256(secret, signing_input, digest, &digest_length) != 0
        || cc_jwt_base64url_encode(
               digest,
               digest_length,
               signature_base64,
               sizeof signature_base64
           )
               != 0) {
        OPENSSL_cleanse(digest, sizeof digest);
        return -1;
    }

    const int token_length = snprintf(
        out,
        out_size,
        "%s.%s",
        signing_input,
        signature_base64
    );

    OPENSSL_cleanse(digest, sizeof digest);

    if (token_length < 0 || (size_t)token_length >= out_size) {
        return -1;
    }

    return 0;
}

cc_jwt_result cc_jwt_verify_hs256(
    const char *secret,
    const char *token,
    cc_jwt_claims *claims
)
{
    if (secret == NULL || secret[0] == '\0' || token == NULL) {
        return CC_JWT_INVALID;
    }

    const size_t token_length = strlen(token);

    if (token_length == 0 || token_length > CC_JWT_MAX_TOKEN_LENGTH) {
        return CC_JWT_INVALID;
    }

    const char *first_dot = strchr(token, '.');
    const char *second_dot = first_dot != NULL ? strchr(first_dot + 1, '.') : NULL;

    if (first_dot == NULL || second_dot == NULL || strchr(second_dot + 1, '.') != NULL) {
        return CC_JWT_INVALID;
    }

    const size_t header_length = (size_t)(first_dot - token);
    const size_t payload_length = (size_t)(second_dot - first_dot - 1);
    const size_t signature_length = token_length - (size_t)(second_dot - token) - 1;

    if (header_length == 0 || payload_length == 0 || signature_length == 0
        || header_length > 512 || payload_length > 2048 || signature_length > 128) {
        return CC_JWT_INVALID;
    }

    char header_segment[513];
    char payload_segment[2049];

    memcpy(header_segment, token, header_length);
    header_segment[header_length] = '\0';
    memcpy(payload_segment, first_dot + 1, payload_length);
    payload_segment[payload_length] = '\0';

    unsigned char decoded_header[512];
    size_t decoded_header_length = 0;

    if (cc_jwt_base64url_decode(
            header_segment,
            decoded_header,
            sizeof decoded_header,
            &decoded_header_length
        )
        != 0
        || decoded_header_length == 0) {
        return CC_JWT_INVALID;
    }

    char header_json[513];

    if (decoded_header_length >= sizeof header_json) {
        return CC_JWT_INVALID;
    }

    memcpy(header_json, decoded_header, decoded_header_length);
    header_json[decoded_header_length] = '\0';

    json_object *header = json_tokener_parse(header_json);

    if (header == NULL) {
        return CC_JWT_INVALID;
    }

    json_object *alg_value = NULL;
    const int alg_ok = json_object_object_get_ex(header, "alg", &alg_value)
        && alg_value != NULL
        && json_object_is_type(alg_value, json_type_string)
        && strcmp(json_object_get_string(alg_value), "HS256") == 0;

    json_object_put(header);

    if (!alg_ok) {
        return CC_JWT_INVALID;
    }

    char signing_input[2562];
    const int signing_length = snprintf(
        signing_input,
        sizeof signing_input,
        "%s.%s",
        header_segment,
        payload_segment
    );

    if (signing_length < 0 || (size_t)signing_length >= sizeof signing_input) {
        return CC_JWT_INVALID;
    }

    unsigned char expected_digest[EVP_MAX_MD_SIZE];
    unsigned int expected_length = 0;

    if (hmac_sha256(secret, signing_input, expected_digest, &expected_length) != 0) {
        return CC_JWT_INVALID;
    }

    char signature_segment[129];
    memcpy(signature_segment, second_dot + 1, signature_length);
    signature_segment[signature_length] = '\0';

    unsigned char actual_digest[EVP_MAX_MD_SIZE];
    size_t actual_length = 0;

    if (cc_jwt_base64url_decode(
            signature_segment,
            actual_digest,
            sizeof actual_digest,
            &actual_length
        )
        != 0) {
        OPENSSL_cleanse(expected_digest, sizeof expected_digest);
        return CC_JWT_INVALID;
    }

    const int signature_matches = actual_length == (size_t)expected_length
        && CRYPTO_memcmp(expected_digest, actual_digest, expected_length) == 0;

    OPENSSL_cleanse(expected_digest, sizeof expected_digest);
    OPENSSL_cleanse(actual_digest, sizeof actual_digest);

    if (!signature_matches) {
        return CC_JWT_INVALID;
    }

    unsigned char decoded_payload[2048];
    size_t decoded_payload_length = 0;

    if (cc_jwt_base64url_decode(
            payload_segment,
            decoded_payload,
            sizeof decoded_payload,
            &decoded_payload_length
        )
        != 0
        || decoded_payload_length == 0
        || decoded_payload_length >= sizeof decoded_payload) {
        return CC_JWT_INVALID;
    }

    char payload_json[2049];
    memcpy(payload_json, decoded_payload, decoded_payload_length);
    payload_json[decoded_payload_length] = '\0';

    json_object *payload = json_tokener_parse(payload_json);

    if (payload == NULL || !json_object_is_type(payload, json_type_object)) {
        json_object_put(payload);
        return CC_JWT_INVALID;
    }

    cc_jwt_claims parsed;
    memset(&parsed, 0, sizeof parsed);

    json_object *sub_value = NULL;
    json_object *role_value = NULL;
    json_object *type_value = NULL;
    json_object *exp_value = NULL;
    json_object *iat_value = NULL;

    const int sub_ok = json_object_object_get_ex(payload, "sub", &sub_value)
        && sub_value != NULL
        && json_object_is_type(sub_value, json_type_string)
        && json_object_get_string(sub_value) != NULL
        && strlen(json_object_get_string(sub_value)) + 1 <= sizeof parsed.sub;
    const int role_ok = json_object_object_get_ex(payload, "role", &role_value)
        && role_value != NULL
        && json_object_is_type(role_value, json_type_string)
        && json_object_get_string(role_value) != NULL
        && strlen(json_object_get_string(role_value)) + 1 <= sizeof parsed.role;
    const int type_ok = json_object_object_get_ex(payload, "type", &type_value)
        && type_value != NULL
        && json_object_is_type(type_value, json_type_string)
        && json_object_get_string(type_value) != NULL
        && strcmp(json_object_get_string(type_value), "access") == 0;
    const int exp_ok = json_object_object_get_ex(payload, "exp", &exp_value)
        && exp_value != NULL
        && json_object_is_type(exp_value, json_type_int);

    if (!sub_ok || !role_ok || !type_ok || !exp_ok) {
        json_object_put(payload);
        return CC_JWT_INVALID;
    }

    memcpy(parsed.sub, json_object_get_string(sub_value), strlen(json_object_get_string(sub_value)) + 1);
    memcpy(
        parsed.role,
        json_object_get_string(role_value),
        strlen(json_object_get_string(role_value)) + 1
    );
    parsed.exp = (long long)json_object_get_int64(exp_value);

    if (json_object_object_get_ex(payload, "iat", &iat_value)
        && iat_value != NULL
        && json_object_is_type(iat_value, json_type_int)) {
        parsed.iat = (long long)json_object_get_int64(iat_value);
    }

    json_object *sid_value = NULL;

    if (json_object_object_get_ex(payload, "sid", &sid_value)) {
        if (sid_value == NULL || !json_object_is_type(sid_value, json_type_string)) {
            json_object_put(payload);
            return CC_JWT_INVALID;
        }

        const char *sid_text = json_object_get_string(sid_value);

        if (sid_text == NULL || strlen(sid_text) + 1 > sizeof parsed.sid) {
            json_object_put(payload);
            return CC_JWT_INVALID;
        }

        memcpy(parsed.sid, sid_text, strlen(sid_text) + 1);
    }

    json_object_put(payload);

    const time_t now_time = time(NULL);

    if (now_time == (time_t)-1) {
        return CC_JWT_INVALID;
    }

    if (parsed.exp <= (long long)now_time) {
        OPENSSL_cleanse(&parsed, sizeof parsed);
        return CC_JWT_EXPIRED;
    }

    if (claims != NULL) {
        *claims = parsed;
    }

    OPENSSL_cleanse(&parsed, sizeof parsed);
    return CC_JWT_OK;
}
