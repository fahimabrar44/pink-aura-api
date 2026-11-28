#ifndef CROSSCART_VALIDATE_H
#define CROSSCART_VALIDATE_H

#include <stddef.h>

/*
 * Count UTF-8 code points and reject malformed sequences.
 * Returns 0 on success, -1 for invalid UTF-8 or invalid arguments.
 */
int cc_utf8_length(const char *text, size_t *out_length);

/* Trim ASCII spaces/tabs/CR/LF from both ends in place. */
void cc_trim_whitespace(char *text);

/* 1 when the string is NULL, empty, or only ASCII whitespace. */
int cc_text_is_blank(const char *text);

/*
 * Validate a string by UTF-8 code point count (min <= count <= max).
 * Returns 1 when valid, 0 otherwise.
 */
int cc_validate_text(const char *text, size_t min_length, size_t max_length);

/* Validate and lowercase an email address. Returns 1 when valid. */
int cc_validate_email(const char *email);

/*
 * Trim and lowercase an email into out.
 * Returns 0 on success, -1 for an invalid address or a too-small buffer.
 */
int cc_normalize_email(const char *input, char *out, size_t out_size);

/*
 * Normalize a Bangladeshi mobile number to +8801XXXXXXXXX.
 * Accepts 01XXXXXXXXX, 8801XXXXXXXXX and +8801XXXXXXXXX, with optional
 * spaces, dashes, dots and parentheses. out_size should be at least 15.
 * Returns 0 on success, -1 when the number is invalid.
 */
int cc_normalize_phone(const char *input, char *out, size_t out_size);

/* 1 when phone is already in canonical +8801[3-9][0-9]{8} form. */
int cc_validate_phone(const char *phone);

/* Password policy: 8..128 UTF-8 code points and at most 512 bytes. */
int cc_validate_password(const char *password);

/* Canonical UUID text form (8-4-4-4-12 hex groups). */
int cc_validate_uuid(const char *value);

/* Lowercase ASCII slug: words separated by single hyphens. */
int cc_validate_slug(const char *value);

#endif /* CROSSCART_VALIDATE_H */
