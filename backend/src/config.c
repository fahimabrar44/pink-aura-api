#include "config.h"

#include "util/strings.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_env_string(const char *name, char *dst, size_t dst_size, const char *fallback)
{
    const char *value = getenv(name);

    if (value == NULL || value[0] == '\0') {
        value = fallback;
    }

    if (value == NULL) {
        dst[0] = '\0';
        return 0;
    }

    return cc_strlcpy(dst, value, dst_size) >= dst_size ? -1 : 0;
}

static int read_env_int_alias(
    const char *name,
    const char *alias,
    int fallback,
    int min,
    int max,
    int *out
)
{
    const char *value = getenv(name);

    if ((value == NULL || value[0] == '\0') && alias != NULL) {
        value = getenv(alias);
    }

    if (value == NULL || value[0] == '\0') {
        *out = fallback;
        return 0;
    }

    errno = 0;

    char *end = NULL;
    const long parsed = strtol(value, &end, 10);

    if (errno != 0 || end == value || *end != '\0' || parsed < min || parsed > max) {
        return -1;
    }

    *out = (int)parsed;
    return 0;
}

static int read_env_int(const char *name, int fallback, int min, int max, int *out)
{
    return read_env_int_alias(name, NULL, fallback, min, max, out);
}

static void load_smtp_config(cc_config *config)
{
    char host[256];

    if (read_env_string("SMTP_URL", config->smtp_url, sizeof config->smtp_url, "") != 0) {
        config->smtp_url[0] = '\0';
    }

    if (read_env_string("SMTP_USER", config->smtp_username, sizeof config->smtp_username, "") != 0) {
        config->smtp_username[0] = '\0';
    }

    if (read_env_string("SMTP_PASS", config->smtp_password, sizeof config->smtp_password, "") != 0) {
        config->smtp_password[0] = '\0';
    }

    if (read_env_string(
            "MAIL_FROM",
            config->mail_from,
            sizeof config->mail_from,
            "Pink Aura Wellness <no-reply@pinkaurawellness.in>"
        )
        != 0) {
        (void)cc_strlcpy(config->mail_from, "Pink Aura Wellness <no-reply@pinkaurawellness.in>", sizeof config->mail_from);
    }

    if (config->smtp_url[0] != '\0') {
        return;
    }

    if (read_env_string("SMTP_HOST", host, sizeof host, "") != 0) {
        host[0] = '\0';
    }

    if (host[0] == '\0') {
        return;
    }

    if (strncmp(host, "smtp://", 7) == 0 || strncmp(host, "smtps://", 8) == 0) {
        (void)cc_strlcpy(config->smtp_url, host, sizeof config->smtp_url);
        return;
    }

    char port[32];
    (void)read_env_string("SMTP_PORT", port, sizeof port, "587");
    const char *scheme = strcmp(port, "465") == 0 ? "smtps" : "smtp";
    (void)snprintf(
        config->smtp_url,
        sizeof config->smtp_url,
        "%s://%s:%s",
        scheme,
        host,
        port
    );
}

int cc_config_load(cc_config *config)
{
    if (config == NULL) {
        return -1;
    }

    memset(config, 0, sizeof *config);

    if (read_env_string("APP_ENV", config->environment, sizeof config->environment, "development") != 0
        || read_env_string("BIND_ADDR", config->bind_addr, sizeof config->bind_addr, "0.0.0.0") != 0
        || read_env_string("DATABASE_URL", config->database_url, sizeof config->database_url, "") != 0
        || read_env_string(
               "CORS_ORIGINS",
               config->cors_origins,
               sizeof config->cors_origins,
               "http://localhost:3000"
           )
               != 0
        || read_env_string("JWT_SECRET", config->jwt_secret, sizeof config->jwt_secret, "") != 0
        || read_env_int("API_PORT", 8080, 1, 65535, &config->port) != 0
        || read_env_int("NUM_THREADS", 8, 1, 128, &config->num_threads) != 0
        || read_env_int_alias(
               "ACCESS_TOKEN_TTL_SECONDS",
               "ACCESS_TOKEN_TTL",
               900,
               60,
               86400,
               &config->access_token_ttl_seconds
           )
               != 0
        || read_env_int_alias(
               "REFRESH_TOKEN_TTL_SECONDS",
               "REFRESH_TOKEN_TTL",
               2592000,
               300,
               31536000,
               &config->refresh_token_ttl_seconds
           )
               != 0) {
        return -1;
    }

    config->cookie_secure = strcmp(config->environment, "production") == 0 ? 1 : 0;
    load_smtp_config(config);

    return 0;
}
