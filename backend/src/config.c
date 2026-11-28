#include "config.h"

#include "util/strings.h"

#include <errno.h>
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

    return 0;
}
