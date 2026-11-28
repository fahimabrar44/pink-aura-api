#include "util/strings.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

size_t cc_strlcpy(char *dst, const char *src, size_t size)
{
    if (dst == NULL || src == NULL) {
        return 0;
    }

    const size_t src_len = strlen(src);

    if (size > 0) {
        const size_t copy_len = src_len < (size - 1) ? src_len : (size - 1);
        memcpy(dst, src, copy_len);
        dst[copy_len] = '\0';
    }

    return src_len;
}

int cc_str_ieq(const char *a, const char *b)
{
    if (a == NULL || b == NULL) {
        return 0;
    }

    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        ++a;
        ++b;
    }

    return *a == '\0' && *b == '\0';
}

int cc_json_escape(const char *src, char *dst, size_t dst_size)
{
    if (src == NULL || dst == NULL || dst_size == 0) {
        return -1;
    }

    size_t out = 0;

    for (const unsigned char *p = (const unsigned char *)src; *p != '\0'; ++p) {
        const char *escaped = NULL;
        char unicode_escape[7];

        switch (*p) {
        case '"':
            escaped = "\\\"";
            break;
        case '\\':
            escaped = "\\\\";
            break;
        case '\b':
            escaped = "\\b";
            break;
        case '\f':
            escaped = "\\f";
            break;
        case '\n':
            escaped = "\\n";
            break;
        case '\r':
            escaped = "\\r";
            break;
        case '\t':
            escaped = "\\t";
            break;
        default:
            if (*p < 0x20) {
                (void)snprintf(unicode_escape, sizeof unicode_escape, "\\u%04x", (unsigned)*p);
                escaped = unicode_escape;
            }
            break;
        }

        const char *chunk = escaped != NULL ? escaped : (const char *)p;
        const size_t chunk_len = escaped != NULL ? strlen(escaped) : 1;

        if (out + chunk_len >= dst_size) {
            dst[0] = '\0';
            return -1;
        }

        memcpy(dst + out, chunk, chunk_len);
        out += chunk_len;
    }

    dst[out] = '\0';
    return 0;
}
