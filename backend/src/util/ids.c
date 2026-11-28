#include "util/ids.h"

#include <openssl/rand.h>

int cc_request_id(char out[33])
{
    static const char hex[] = "0123456789abcdef";
    unsigned char random_bytes[16];

    if (RAND_bytes(random_bytes, (int)sizeof random_bytes) != 1) {
        return -1;
    }

    for (size_t i = 0; i < sizeof random_bytes; ++i) {
        out[i * 2] = hex[(random_bytes[i] >> 4) & 0x0f];
        out[i * 2 + 1] = hex[random_bytes[i] & 0x0f];
    }
    out[32] = '\0';

    return 0;
}
