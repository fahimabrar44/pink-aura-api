#include "mail.h"

#include "util/strings.h"

#include <curl/curl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct cc_mail_source {
    const char *data;
    size_t length;
    size_t offset;
} cc_mail_source;

static int contains_header_break(const char *value)
{
    if (value == NULL) {
        return 1;
    }

    return strchr(value, '\r') != NULL || strchr(value, '\n') != NULL;
}

static size_t mail_read_callback(
    char *buffer,
    size_t size,
    size_t nitems,
    void *userdata
)
{
    cc_mail_source *source = userdata;
    size_t capacity = size * nitems;

    if (source == NULL || capacity == 0 || source->offset >= source->length) {
        return 0;
    }

    size_t remaining = source->length - source->offset;
    size_t copied = remaining < capacity ? remaining : capacity;
    memcpy(buffer, source->data + source->offset, copied);
    source->offset += copied;
    return copied;
}

static int extract_address(const char *from, char *out, size_t out_size)
{
    if (from == NULL) {
        return -1;
    }

    const char *start = strchr(from, '<');
    const char *end = strrchr(from, '>');

    if (start != NULL && end != NULL && end > start + 1) {
        return cc_strlcpy(out, start + 1, out_size) >= out_size ? -1 : 0;
    }

    return cc_strlcpy(out, from, out_size) >= out_size ? -1 : 0;
}

int cc_mail_configured(const cc_config *config)
{
    return config != NULL && config->smtp_url[0] != '\0';
}

int cc_mail_send(
    const cc_config *config,
    const char *to,
    const char *subject,
    const char *body,
    char *error,
    size_t error_size
)
{
    if (error != NULL && error_size > 0) {
        error[0] = '\0';
    }

    if (!cc_mail_configured(config)) {
        return -2;
    }

    if (to == NULL || to[0] == '\0' || subject == NULL || body == NULL
        || contains_header_break(to) || contains_header_break(subject)) {
        if (error != NULL && error_size > 0) {
            (void)cc_strlcpy(error, "The email message is invalid.", error_size);
        }
        return -3;
    }

    char from_address[256];
    (void)cc_strlcpy(from_address, config->mail_from, sizeof from_address);

    if (extract_address(config->mail_from, from_address, sizeof from_address) != 0) {
        if (error != NULL && error_size > 0) {
            (void)cc_strlcpy(error, "MAIL_FROM is invalid.", error_size);
        }
        return -3;
    }

    const size_t message_size = strlen(body) + strlen(subject) + strlen(to)
        + strlen(config->mail_from) + 512;
    char *message = malloc(message_size);

    if (message == NULL) {
        if (error != NULL && error_size > 0) {
            (void)cc_strlcpy(error, "Could not allocate the email message.", error_size);
        }
        return -1;
    }

    const int written = snprintf(
        message,
        message_size,
        "From: %s\r\n"
        "To: %s\r\n"
        "Subject: %s\r\n"
        "MIME-Version: 1.0\r\n"
        "Content-Type: text/plain; charset=UTF-8\r\n"
        "Content-Transfer-Encoding: 8bit\r\n"
        "\r\n"
        "%s",
        config->mail_from,
        to,
        subject,
        body
    );

    if (written < 0 || (size_t)written >= message_size) {
        free(message);
        if (error != NULL && error_size > 0) {
            (void)cc_strlcpy(error, "The email message is too large.", error_size);
        }
        return -3;
    }

    CURL *curl = curl_easy_init();
    struct curl_slist *recipients = NULL;
    char curl_error[CURL_ERROR_SIZE];
    curl_error[0] = '\0';

    if (curl == NULL) {
        free(message);
        if (error != NULL && error_size > 0) {
            (void)cc_strlcpy(error, "Could not initialise the mail client.", error_size);
        }
        return -1;
    }

    recipients = curl_slist_append(recipients, to);
    cc_mail_source source = {
        .data = message,
        .length = (size_t)written,
        .offset = 0
    };

    curl_easy_setopt(curl, CURLOPT_URL, config->smtp_url);
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, from_address);
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, recipients);
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, mail_read_callback);
    curl_easy_setopt(curl, CURLOPT_READDATA, &source);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, curl_error);

    if (config->smtp_username[0] != '\0') {
        curl_easy_setopt(curl, CURLOPT_USERNAME, config->smtp_username);
        curl_easy_setopt(curl, CURLOPT_PASSWORD, config->smtp_password);
    }

    if (strncmp(config->smtp_url, "smtp://", 7) == 0) {
        curl_easy_setopt(curl, CURLOPT_USE_SSL, (long)CURLUSESSL_TRY);
    }

    const CURLcode result = curl_easy_perform(curl);

    curl_slist_free_all(recipients);
    curl_easy_cleanup(curl);
    free(message);

    if (result != CURLE_OK) {
        if (error != NULL && error_size > 0) {
            (void)cc_strlcpy(
                error,
                curl_error[0] != '\0' ? curl_error : curl_easy_strerror(result),
                error_size
            );
        }
        return -1;
    }

    return 0;
}
