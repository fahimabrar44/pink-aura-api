#ifndef CROSSCART_APP_H
#define CROSSCART_APP_H

#include "config.h"

struct mg_context;

typedef struct cc_app {
    cc_config config;
    struct mg_context *ctx;
} cc_app;

/* Start CivetWeb and register routes. Returns 0 on success, -1 on failure. */
int cc_app_start(cc_app *app);

/* Gracefully stop the HTTP server and release CivetWeb resources. */
void cc_app_stop(cc_app *app);

#endif /* CROSSCART_APP_H */
