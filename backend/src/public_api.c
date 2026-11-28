#include "public_api.h"

#include "api_util.h"
#include "app.h"
#include "db.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stdlib.h>
#include <string.h>

static int send_db_unavailable(struct mg_connection *conn)
{
    return cc_http_send_error(
        conn,
        503,
        "SERVICE_UNAVAILABLE",
        "The database is temporarily unavailable."
    );
}

static int send_validation_error(struct mg_connection *conn, const char *message)
{
    return cc_http_send_error(
        conn,
        400,
        "VALIDATION_ERROR",
        message != NULL ? message : "The request fields are invalid."
    );
}

static int check_root_path(
    struct mg_connection *conn,
    const char *prefix
)
{
    char suffix[16];

    if (cc_api_path_suffix(conn, prefix, suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (suffix[0] != '\0' && strcmp(suffix, "/") != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    return 0;
}

static void contact_request_meta(
    struct mg_connection *conn,
    char *ip,
    size_t ip_size,
    char *user_agent,
    size_t user_agent_size
)
{
    const struct mg_request_info *request = mg_get_request_info(conn);

    if (request == NULL || request->remote_addr[0] == '\0') {
        (void)cc_strlcpy(ip, "", ip_size);
    } else {
        (void)cc_strlcpy(ip, request->remote_addr, ip_size);
    }

    const char *header = mg_get_header(conn, "User-Agent");

    if (header == NULL) {
        (void)cc_strlcpy(user_agent, "", user_agent_size);
    } else {
        (void)cc_strlcpy(user_agent, header, user_agent_size);
    }
}

static int handle_newsletter(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *email_value = NULL;
    const char *locale_value = NULL;

    const int email_kind = cc_api_json_field_string(body, "email", &email_value);
    const int locale_kind = cc_api_json_field_string(body, "locale", &locale_value);

    if (email_kind != 1 || email_value == NULL || locale_kind < 0) {
        json_object_put(body);
        return send_validation_error(conn, "email is required.");
    }

    char email[256];

    if (cc_normalize_email(email_value, email, sizeof email) != 0) {
        json_object_put(body);
        return send_validation_error(conn, "email is not a valid address.");
    }

    const char *locale = "bn";

    if (locale_kind == 1) {
        if (locale_value == NULL
            || (strcmp(locale_value, "bn") != 0 && strcmp(locale_value, "en") != 0)) {
            json_object_put(body);
            return send_validation_error(conn, "locale must be bn or en.");
        }
        locale = locale_value;
    }

    char locale_copy[3];
    (void)cc_strlcpy(locale_copy, locale, sizeof locale_copy);

    json_object_put(body);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[2] = { email, locale_copy };
    PGresult *result = cc_db_exec(
        &db,
        "INSERT INTO newsletter_subscribers (email, locale) "
        "VALUES ($1::citext, $2) ON CONFLICT (email) DO NOTHING "
        "RETURNING id::text",
        2,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "newsletter subscribe", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    const int inserted = PQntuples(result) == 1;
    PQclear(result);
    cc_db_close(&db);

    const char *response =
        inserted
        ? "{\"subscribed\":true,\"message\":\"Subscribed.\"}"
        : "{\"subscribed\":true,\"message\":\"You are already subscribed.\"}";

    return cc_http_send_json(conn, inserted ? 201 : 200, response);
}

static int handle_contact(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *name_value = NULL;
    const char *email_value = NULL;
    const char *phone_value = NULL;
    const char *subject_value = NULL;
    const char *message_value = NULL;

    const int name_kind = cc_api_json_field_string(body, "name", &name_value);
    const int email_kind = cc_api_json_field_string(body, "email", &email_value);
    const int phone_kind = cc_api_json_field_string(body, "phone", &phone_value);
    const int subject_kind = cc_api_json_field_string(body, "subject", &subject_value);
    const int message_kind = cc_api_json_field_string(body, "message", &message_value);

    if (name_kind != 1 || name_value == NULL
        || email_kind != 1 || email_value == NULL
        || phone_kind < 0
        || subject_kind != 1 || subject_value == NULL
        || message_kind != 1 || message_value == NULL) {
        json_object_put(body);
        return send_validation_error(conn, "name, email, subject and message are required.");
    }

    char name[512];
    char email[256];
    char phone[16];
    char subject[801];
    char message[20001];
    int has_phone = 0;

    if (cc_strlcpy(name, name_value, sizeof name) >= sizeof name) {
        json_object_put(body);
        return send_validation_error(conn, "name must be 1 to 120 characters.");
    }
    cc_trim_whitespace(name);

    if (!cc_validate_text(name, 1, 120)) {
        json_object_put(body);
        return send_validation_error(conn, "name must be 1 to 120 characters.");
    }

    if (cc_normalize_email(email_value, email, sizeof email) != 0) {
        json_object_put(body);
        return send_validation_error(conn, "email is not a valid address.");
    }

    if (phone_kind == 1 && phone_value != NULL && !cc_text_is_blank(phone_value)) {
        if (cc_normalize_phone(phone_value, phone, sizeof phone) != 0) {
            json_object_put(body);
            return send_validation_error(
                conn,
                "phone must be a valid Bangladeshi mobile number."
            );
        }
        has_phone = 1;
    }

    if (cc_strlcpy(subject, subject_value, sizeof subject) >= sizeof subject) {
        json_object_put(body);
        return send_validation_error(conn, "subject must be 1 to 200 characters.");
    }
    cc_trim_whitespace(subject);

    if (!cc_validate_text(subject, 1, 200)) {
        json_object_put(body);
        return send_validation_error(conn, "subject must be 1 to 200 characters.");
    }

    if (cc_strlcpy(message, message_value, sizeof message) >= sizeof message) {
        json_object_put(body);
        return send_validation_error(conn, "message must be 10 to 5000 characters.");
    }
    cc_trim_whitespace(message);

    if (!cc_validate_text(message, 10, 5000)) {
        json_object_put(body);
        return send_validation_error(conn, "message must be 10 to 5000 characters.");
    }

    json_object_put(body);

    char ip[64];
    char user_agent[301];
    contact_request_meta(conn, ip, sizeof ip, user_agent, sizeof user_agent);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[7] = {
        name,
        email,
        has_phone ? phone : NULL,
        subject,
        message,
        ip[0] != '\0' ? ip : NULL,
        user_agent[0] != '\0' ? user_agent : NULL
    };

    PGresult *result = cc_db_exec(
        &db,
        "INSERT INTO contact_submissions "
        "(name, email, phone, subject, message, ip, user_agent) "
        "VALUES ($1, $2::citext, $3, $4, $5, NULLIF($6, '')::inet, $7)",
        7,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "contact submission", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    PQclear(result);
    cc_db_close(&db);

    return cc_http_send_json(
        conn,
        201,
        "{\"message\":\"Thanks. We will get back to you soon.\"}"
    );
}

int cc_public_newsletter_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    if (!cc_http_is_method(conn, "POST")) {
        return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
    }

    const int path_status = check_root_path(conn, "/api/v1/newsletter");

    if (path_status != 0) {
        return path_status;
    }

    return handle_newsletter(conn, &app->config);
}

int cc_public_contact_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    if (!cc_http_is_method(conn, "POST")) {
        return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
    }

    const int path_status = check_root_path(conn, "/api/v1/contact");

    if (path_status != 0) {
        return path_status;
    }

    return handle_contact(conn, &app->config);
}
