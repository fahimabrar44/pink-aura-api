#include "app.h"

#include "account.h"
#include "admin.h"
#include "auth.h"
#include "auth_recovery.h"
#include "cart.h"
#include "catalog.h"
#include "commerce.h"
#include "content.h"
#include "db.h"
#include "engagement.h"
#include "http.h"
#include "public_api.h"
#include "util/log.h"
#include "util/strings.h"

#include "civetweb.h"

#include <argon2.h>
#include <curl/curl.h>
#include <json-c/json.h>
#include <libpq-fe.h>
#include <openssl/crypto.h>
#include <openssl/opensslv.h>

#include <stdio.h>
#include <string.h>

#define CROSSCART_API_VERSION "0.1.0"

static int handle_health(struct mg_connection *conn, void *cbdata);
static int handle_ready(struct mg_connection *conn, void *cbdata);
static int handle_meta(struct mg_connection *conn, void *cbdata);
static int handle_api_not_found(struct mg_connection *conn, void *cbdata);

static int handle_health(struct mg_connection *conn, void *cbdata)
{
    (void)cbdata;

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }
    if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
        return cc_http_send_error(conn, 405, "METHOD_NOT_ALLOWED", "Use GET for this endpoint.");
    }

    return cc_http_send_json(
        conn,
        200,
        "{\"status\":\"ok\",\"service\":\"crosscart-api\",\"version\":\"" CROSSCART_API_VERSION "\"}"
    );
}

static int handle_ready(struct mg_connection *conn, void *cbdata)
{
    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }
    if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
        return cc_http_send_error(conn, 405, "METHOD_NOT_ALLOWED", "Use GET for this endpoint.");
    }

    const cc_app *app = cbdata;
    const cc_db_status db = cc_db_ping(app != NULL ? app->config.database_url : NULL);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        return cc_http_send_error(conn, 503, "SERVICE_UNAVAILABLE", "Readiness check failed.");
    }

    json_object_object_add(root, "status", json_object_new_string(db.ok ? "ready" : "not_ready"));
    json_object_object_add(root, "database", json_object_new_string(db.ok ? "up" : "down"));

    if (!db.ok && app != NULL && strcmp(app->config.environment, "production") != 0) {
        json_object_object_add(root, "detail", json_object_new_string(db.detail));
    }

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int result = cc_http_send_json(conn, db.ok ? 200 : 503, body);

    json_object_put(root);
    return result;
}

static int handle_meta(struct mg_connection *conn, void *cbdata)
{
    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }
    if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
        return cc_http_send_error(conn, 405, "METHOD_NOT_ALLOWED", "Use GET for this endpoint.");
    }

    const cc_app *app = cbdata;

    char postgres_version[32];
    const int pg_version = PQlibVersion();
    (void)snprintf(
        postgres_version,
        sizeof postgres_version,
        "%d.%d",
        pg_version / 10000,
        pg_version % 10000
    );

    char argon2_version[16];
    (void)snprintf(argon2_version, sizeof argon2_version, "%u", (unsigned)ARGON2_VERSION_NUMBER);

    json_object *root = json_object_new_object();
    json_object *locales = json_object_new_array();
    json_object *supported_payments = json_object_new_array();
    json_object *enabled_payments = json_object_new_array();
    json_object *dependencies = json_object_new_object();

    if (root == NULL || locales == NULL || supported_payments == NULL || enabled_payments == NULL
        || dependencies == NULL) {
        json_object_put(root);
        json_object_put(locales);
        json_object_put(supported_payments);
        json_object_put(enabled_payments);
        json_object_put(dependencies);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not build metadata response.");
    }

    json_object_object_add(root, "name", json_object_new_string("Cross Cart API"));
    json_object_object_add(root, "version", json_object_new_string(CROSSCART_API_VERSION));
    json_object_object_add(
        root,
        "environment",
        json_object_new_string(app != NULL ? app->config.environment : "unknown")
    );
    json_object_object_add(root, "default_locale", json_object_new_string("bn"));
    json_object_object_add(root, "currency", json_object_new_string("BDT"));

    json_object_array_add(locales, json_object_new_string("bn"));
    json_object_array_add(locales, json_object_new_string("en"));
    json_object_object_add(root, "locales", locales);

    json_object_array_add(supported_payments, json_object_new_string("cod"));
    json_object_array_add(supported_payments, json_object_new_string("bkash"));
    json_object_array_add(supported_payments, json_object_new_string("nagad"));
    json_object_array_add(supported_payments, json_object_new_string("sslcommerz"));
    json_object_object_add(root, "supported_payment_methods", supported_payments);

    json_object_array_add(enabled_payments, json_object_new_string("cod"));
    json_object_object_add(root, "enabled_payment_methods", enabled_payments);

    json_object_object_add(
        dependencies,
        "civetweb",
        json_object_new_string(mg_version())
    );
    json_object_object_add(
        dependencies,
        "json-c",
        json_object_new_string(json_c_version())
    );
    json_object_object_add(
        dependencies,
        "postgresql",
        json_object_new_string(postgres_version)
    );
    json_object_object_add(
        dependencies,
        "openssl",
        json_object_new_string(OpenSSL_version(OPENSSL_VERSION))
    );
    json_object_object_add(
        dependencies,
        "libcurl",
        json_object_new_string(curl_version())
    );
    json_object_object_add(
        dependencies,
        "argon2",
        json_object_new_string(argon2_version)
    );
    json_object_object_add(root, "dependencies", dependencies);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int result = cc_http_send_json(conn, 200, body);

    json_object_put(root);
    return result;
}

static int handle_api_not_found(struct mg_connection *conn, void *cbdata)
{
    (void)cbdata;

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    return cc_http_send_error(
        conn,
        404,
        "NOT_FOUND",
        "The requested API endpoint does not exist."
    );
}

static int handle_http_error(struct mg_connection *conn, int status, const char *message)
{
    (void)message;

    const struct mg_request_info *request = mg_get_request_info(conn);
    const char *uri = request != NULL ? request->local_uri : NULL;

    if (uri == NULL || strncmp(uri, "/api/", 5) != 0) {
        return 1; /* Let CivetWeb render its default error page. */
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        (void)cc_http_send_preflight(conn);
        return 0;
    }

    if (status == 404) {
        (void)cc_http_send_error(
            conn,
            404,
            "NOT_FOUND",
            "The requested API endpoint does not exist."
        );
    } else {
        (void)cc_http_send_error(conn, status, "HTTP_ERROR", "The request could not be processed.");
    }

    return 0;
}

static void register_routes(struct mg_context *ctx, cc_app *app)
{
    mg_set_request_handler(ctx, "/health", handle_health, app);
    mg_set_request_handler(ctx, "/api/v1/health", handle_health, app);
    mg_set_request_handler(ctx, "/ready", handle_ready, app);
    mg_set_request_handler(ctx, "/api/v1/ready", handle_ready, app);
    mg_set_request_handler(ctx, "/api/v1/meta", handle_meta, app);

    /*
     * CivetWeb matches the longest registered prefix. Prefix handlers are
     * registered before the catch-all /api/v1 fallback below.
     */
    mg_set_request_handler(ctx, "/api/v1/auth", cc_auth_handle, app);
    mg_set_request_handler(
        ctx,
        "/api/v1/auth/forgot-password",
        cc_auth_recovery_forgot_handle,
        app
    );
    mg_set_request_handler(
        ctx,
        "/api/v1/auth/reset-password",
        cc_auth_recovery_reset_handle,
        app
    );
    mg_set_request_handler(
        ctx,
        "/api/v1/auth/verify-email",
        cc_auth_recovery_verify_handle,
        app
    );
    mg_set_request_handler(
        ctx,
        "/api/v1/auth/resend-verification",
        cc_auth_recovery_resend_handle,
        app
    );
    mg_set_request_handler(ctx, "/api/v1/account", cc_account_handle, app);
    mg_set_request_handler(ctx, "/api/v1/cart", cc_cart_handle, app);
    mg_set_request_handler(ctx, "/api/v1/checkout", cc_commerce_checkout_handle, app);
    mg_set_request_handler(ctx, "/api/v1/orders", cc_commerce_orders_handle, app);
    mg_set_request_handler(ctx, "/api/v1/payments", cc_commerce_payments_handle, app);
    mg_set_request_handler(ctx, "/api/v1/wishlist", cc_engagement_wishlist_handle, app);
    mg_set_request_handler(ctx, "/api/v1/content", cc_content_handle, app);
    mg_set_request_handler(ctx, "/api/v1/admin", cc_admin_handle, app);
    mg_set_request_handler(ctx, "/api/v1/categories", cc_catalog_handle, app);
    mg_set_request_handler(ctx, "/api/v1/products", cc_catalog_handle, app);
    mg_set_request_handler(ctx, "/api/v1/newsletter", cc_public_newsletter_handle, app);
    mg_set_request_handler(ctx, "/api/v1/contact", cc_public_contact_handle, app);

    /* Prefix handler: unmatched /api/v1/... requests get a JSON 404. */
    mg_set_request_handler(ctx, "/api/v1", handle_api_not_found, app);
}

static void on_init_context(const struct mg_context *ctx)
{
    cc_app *app = mg_get_user_data(ctx);
    register_routes((struct mg_context *)ctx, app);
}

int cc_app_start(cc_app *app)
{
    if (app == NULL) {
        return -1;
    }

    cc_http_set_cors(app->config.cors_origins);

    char listening_ports[96];
    char num_threads[16];

    (void)snprintf(
        listening_ports,
        sizeof listening_ports,
        "%s:%d",
        app->config.bind_addr,
        app->config.port
    );
    (void)snprintf(num_threads, sizeof num_threads, "%d", app->config.num_threads);

    const char *options[] = {
        "listening_ports", listening_ports,
        "num_threads", num_threads,
        "enable_keep_alive", "yes",
        "request_timeout_ms", "30000",
        "enable_directory_listing", "no",
        NULL
    };

    struct mg_callbacks callbacks;
    memset(&callbacks, 0, sizeof callbacks);
    callbacks.http_error = handle_http_error;
    callbacks.init_context = on_init_context;

    app->ctx = mg_start(&callbacks, app, options);

    if (app->ctx == NULL) {
        cc_log_error("failed to start CivetWeb on %s", listening_ports);
        return -1;
    }

    return 0;
}

void cc_app_stop(cc_app *app)
{
    if (app == NULL || app->ctx == NULL) {
        return;
    }

    mg_stop(app->ctx);
    app->ctx = NULL;
    (void)mg_exit_library();
}
