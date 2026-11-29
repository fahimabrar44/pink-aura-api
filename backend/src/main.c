#include "app.h"
#include "util/log.h"

#include <curl/curl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#endif

static volatile sig_atomic_t g_should_stop = 0;

static void on_signal(int signo)
{
    (void)signo;
    g_should_stop = 1;
}

static void wait_for_shutdown(void)
{
#ifdef _WIN32
    Sleep(200);
#else
    const struct timespec delay = { .tv_sec = 0, .tv_nsec = 200 * 1000 * 1000 };
    (void)nanosleep(&delay, NULL);
#endif
}

int main(void)
{
    cc_config config;

    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        (void)fprintf(stderr, "crosscart-api: could not initialise libcurl\n");
        return 1;
    }

    if (cc_config_load(&config) != 0) {
        (void)fprintf(stderr, "crosscart-api: invalid environment configuration\n");
        return 1;
    }

    if (config.database_url[0] == '\0') {
        cc_log_warn("DATABASE_URL is not set; /ready will report not_ready");
    }

    if (config.jwt_secret[0] == '\0' || (strcmp(config.environment, "production") == 0
                                        && strlen(config.jwt_secret) < 32)) {
        if (strcmp(config.environment, "production") == 0) {
            cc_log_error("JWT_SECRET must be set to at least 32 characters when APP_ENV=production");
            return 1;
        }
        cc_log_warn("JWT_SECRET is not set; authentication endpoints will return 503");
    }

    cc_app app;
    memset(&app, 0, sizeof app);
    app.config = config;

    (void)signal(SIGINT, on_signal);
#ifdef SIGTERM
    (void)signal(SIGTERM, on_signal);
#endif

    if (cc_app_start(&app) != 0) {
        return 1;
    }

    cc_log_info(
        "crosscart-api listening on %s:%d (threads=%d, env=%s)",
        config.bind_addr,
        config.port,
        config.num_threads,
        config.environment
    );

    while (!g_should_stop) {
        wait_for_shutdown();
    }

    cc_log_info("shutdown requested");
    cc_app_stop(&app);
    cc_log_info("crosscart-api stopped");
    curl_global_cleanup();

    return 0;
}
