#ifndef CROSSCART_UTIL_STRINGS_H
#define CROSSCART_UTIL_STRINGS_H

#include <stddef.h>

/*
 * Copy src into dst with a guaranteed NUL terminator.
 * Returns the length of src (like strlcpy), so truncation can be detected.
 */
size_t cc_strlcpy(char *dst, const char *src, size_t size);

/* ASCII case-insensitive comparison. Returns 1 when equal, 0 otherwise. */
int cc_str_ieq(const char *a, const char *b);

/*
 * Escape a UTF-8 string for embedding in a JSON string literal.
 * Returns 0 on success, -1 if dst is too small (dst is set to "").
 */
int cc_json_escape(const char *src, char *dst, size_t dst_size);

#endif /* CROSSCART_UTIL_STRINGS_H */
