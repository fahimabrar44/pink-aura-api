#include "validate.h"

#include <ctype.h>
#include <stdint.h>
#include <string.h>

int cc_utf8_length(const char *text, size_t *out_length)
{
    if (text == NULL || out_length == NULL) {
        return -1;
    }

    const size_t byte_length = strlen(text);
    size_t position = 0;
    size_t count = 0;

    while (position < byte_length) {
        const unsigned char lead = (unsigned char)text[position];
        size_t continuation_count = 0;
        uint32_t code_point = 0;
        uint32_t minimum = 0;

        if (lead < 0x80u) {
            position += 1;
            count += 1;
            continue;
        }
        if ((lead & 0xe0u) == 0xc0u) {
            continuation_count = 1;
            code_point = lead & 0x1fu;
            minimum = 0x80u;
        } else if ((lead & 0xf0u) == 0xe0u) {
            continuation_count = 2;
            code_point = lead & 0x0fu;
            minimum = 0x800u;
        } else if ((lead & 0xf8u) == 0xf0u) {
            continuation_count = 3;
            code_point = lead & 0x07u;
            minimum = 0x10000u;
        } else {
            return -1;
        }

        if (position + continuation_count >= byte_length) {
            return -1;
        }

        for (size_t offset = 1; offset <= continuation_count; ++offset) {
            const unsigned char next = (unsigned char)text[position + offset];
            if ((next & 0xc0u) != 0x80u) {
                return -1;
            }
            code_point = (code_point << 6) | (uint32_t)(next & 0x3fu);
        }

        if (code_point < minimum || code_point > 0x10ffffu) {
            return -1;
        }
        if (code_point >= 0xd800u && code_point <= 0xdfffu) {
            return -1;
        }

        position += continuation_count + 1;
        count += 1;
    }

    *out_length = count;
    return 0;
}

static int is_ascii_space(unsigned char value)
{
    return value == ' ' || value == '\t' || value == '\r' || value == '\n'
        || value == '\f' || value == '\v';
}

static size_t skip_leading_space(const char *text)
{
    size_t position = 0;

    while (text[position] != '\0' && is_ascii_space((unsigned char)text[position])) {
        ++position;
    }

    return position;
}

static size_t skip_trailing_space(const char *text, size_t start, size_t end)
{
    while (end > start && is_ascii_space((unsigned char)text[end - 1])) {
        --end;
    }

    return end;
}

void cc_trim_whitespace(char *text)
{
    if (text == NULL) {
        return;
    }

    const size_t length = strlen(text);
    const size_t start = skip_leading_space(text);
    const size_t end = skip_trailing_space(text, start, length);

    if (start > 0) {
        memmove(text, text + start, end - start);
    }

    text[end - start] = '\0';
}

int cc_text_is_blank(const char *text)
{
    if (text == NULL) {
        return 1;
    }

    return skip_leading_space(text) == strlen(text);
}

int cc_validate_text(const char *text, size_t min_length, size_t max_length)
{
    size_t length = 0;

    if (text == NULL || cc_utf8_length(text, &length) != 0) {
        return 0;
    }

    return length >= min_length && length <= max_length;
}

int cc_normalize_email(const char *input, char *out, size_t out_size)
{
    if (input == NULL || out == NULL || out_size < 2) {
        return -1;
    }

    const size_t input_length = strlen(input);
    const size_t start = skip_leading_space(input);
    const size_t end = skip_trailing_space(input, start, input_length);
    const size_t length = end - start;

    if (length == 0 || length > 254 || length + 1 > out_size) {
        return -1;
    }

    size_t at_position = 0;
    size_t at_count = 0;

    for (size_t offset = 0; offset < length; ++offset) {
        const unsigned char value = (unsigned char)input[start + offset];

        if (value <= 0x20u || value >= 0x7fu) {
            return -1;
        }

        if (value == '@') {
            at_position = offset;
            at_count += 1;
        }
    }

    if (at_count != 1 || at_position == 0 || at_position + 1 >= length) {
        return -1;
    }

    if (at_position > 64) {
        return -1;
    }

    const char *local = input + start;
    const char *domain = input + start + at_position + 1;
    const size_t local_length = at_position;
    const size_t domain_length = length - at_position - 1;

    if (local[0] == '.' || local[local_length - 1] == '.') {
        return -1;
    }

    int previous_dot = 0;

    for (size_t offset = 0; offset < local_length; ++offset) {
        const unsigned char value = (unsigned char)local[offset];

        if (value == '.') {
            if (previous_dot) {
                return -1;
            }
            previous_dot = 1;
            continue;
        }

        previous_dot = 0;

        if (!(isalnum(value) != 0
              || strchr("!#$%&'*+-/=?^_`{|}~", (int)value) != NULL)) {
            return -1;
        }
    }

    if (domain_length > 253 || domain[0] == '.' || domain[domain_length - 1] == '.') {
        return -1;
    }

    size_t label_length = 0;
    size_t label_count = 0;

    for (size_t offset = 0; offset < domain_length; ++offset) {
        const unsigned char value = (unsigned char)domain[offset];

        if (value == '.') {
            if (label_length == 0 || label_length > 63) {
                return -1;
            }
            if (domain[offset - 1] == '-') {
                return -1;
            }
            label_length = 0;
            label_count += 1;
            continue;
        }

        if (!(isalnum(value) != 0 || value == '-')) {
            return -1;
        }
        if (label_length == 0 && value == '-') {
            return -1;
        }

        label_length += 1;
    }

    if (label_length == 0 || label_length > 63 || label_count == 0) {
        return -1;
    }

    const char *last_label = domain;

    for (size_t offset = 0; offset < domain_length; ++offset) {
        if (domain[offset] == '.') {
            last_label = domain + offset + 1;
        }
    }

    const size_t tld_length = domain_length - (size_t)(last_label - domain);

    if (tld_length < 2) {
        return -1;
    }

    for (size_t offset = 0; offset < tld_length; ++offset) {
        if (isalpha((unsigned char)last_label[offset]) == 0) {
            return -1;
        }
    }

    for (size_t offset = 0; offset < length; ++offset) {
        out[offset] = (char)tolower((unsigned char)input[start + offset]);
    }
    out[length] = '\0';

    return 0;
}

int cc_validate_email(const char *email)
{
    char normalized[256];
    return cc_normalize_email(email, normalized, sizeof normalized) == 0;
}

int cc_normalize_phone(const char *input, char *out, size_t out_size)
{
    if (input == NULL || out == NULL || out_size < 15) {
        return -1;
    }

    const size_t input_length = strlen(input);

    if (input_length == 0 || input_length > 32) {
        return -1;
    }

    char digits[32];
    size_t digit_count = 0;
    int has_plus = 0;
    int seen_digit = 0;

    for (size_t offset = 0; offset < input_length; ++offset) {
        const unsigned char value = (unsigned char)input[offset];

        if (value == ' ' || value == '\t' || value == '-' || value == '.' || value == '('
            || value == ')') {
            continue;
        }

        if (value == '+') {
            if (has_plus || seen_digit || digit_count != 0) {
                return -1;
            }
            has_plus = 1;
            continue;
        }

        if (!isdigit(value)) {
            return -1;
        }

        if (digit_count >= sizeof digits) {
            return -1;
        }

        digits[digit_count] = (char)value;
        digit_count += 1;
        seen_digit = 1;
    }

    const char *local_digits = NULL;
    size_t local_length = 0;

    if (has_plus) {
        if (digit_count != 12 || strncmp(digits, "91", 2) != 0) {
            return -1;
        }
        local_digits = digits + 2;
        local_length = 10;
    } else if (digit_count == 12 && strncmp(digits, "91", 2) == 0) {
        local_digits = digits + 2;
        local_length = 10;
    } else if (digit_count == 11 && digits[0] == '0') {
        local_digits = digits + 1;
        local_length = 10;
    } else if (digit_count == 10) {
        local_digits = digits;
        local_length = 10;
    } else {
        return -1;
    }

    if (local_length != 10 || local_digits[0] < '6' || local_digits[0] > '9') {
        return -1;
    }

    out[0] = '+';
    out[1] = '9';
    out[2] = '1';
    memcpy(out + 3, local_digits, 10);
    out[13] = '\0';

    return 0;
}

int cc_validate_phone(const char *phone)
{
    if (phone == NULL || strlen(phone) != 13 || strncmp(phone, "+91", 3) != 0) {
        return 0;
    }

    if (phone[3] < '6' || phone[3] > '9') {
        return 0;
    }

    for (size_t offset = 4; offset < 13; ++offset) {
        if (!isdigit((unsigned char)phone[offset])) {
            return 0;
        }
    }

    return 1;
}

int cc_validate_password(const char *password)
{
    if (password == NULL) {
        return 0;
    }

    const size_t byte_length = strlen(password);

    if (byte_length == 0 || byte_length > 512) {
        return 0;
    }

    return cc_validate_text(password, 8, 128);
}

int cc_validate_uuid(const char *value)
{
    if (value == NULL || strlen(value) != 36) {
        return 0;
    }

    for (size_t offset = 0; offset < 36; ++offset) {
        const char character = value[offset];

        if (offset == 8 || offset == 13 || offset == 18 || offset == 23) {
            if (character != '-') {
                return 0;
            }
            continue;
        }

        if (!isxdigit((unsigned char)character)) {
            return 0;
        }
    }

    return 1;
}

int cc_validate_slug(const char *value)
{
    if (value == NULL) {
        return 0;
    }

    const size_t length = strlen(value);

    if (length == 0 || length > 120) {
        return 0;
    }

    int previous_hyphen = 0;

    for (size_t offset = 0; offset < length; ++offset) {
        const unsigned char character = (unsigned char)value[offset];

        if (character == '-') {
            if (offset == 0 || offset + 1 == length || previous_hyphen) {
                return 0;
            }
            previous_hyphen = 1;
            continue;
        }

        if (!(character >= 'a' && character <= 'z')
            && !(character >= '0' && character <= '9')) {
            return 0;
        }

        previous_hyphen = 0;
    }

    return 1;
}
