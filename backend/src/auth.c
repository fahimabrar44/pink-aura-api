#include "auth.h"

#include "api_util.h"
#include "app.h"
#include "db.h"
#include "http.h"
#include "jwt.h"
#include "util/log.h"
#include "util/strings.h"
#include "validate.h"

#include <argon2.h>
#include <json-c/json.h>
#include <libpq-fe.h>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CC_AUTH_ARGON2_MEMORY_KIB 65536u
#define CC_AUTH_ARGON2_ITERATIONS 3u
#define CC_AUTH_ARGON2_PARALLELISM 1u
#define CC_AUTH_ARGON2_HASH_LENGTH 32u
#define CC_AUTH_ARGON2_SALT_LENGTH 16u
#define CC_AUTH_ENCODED_SIZE 256u
#define CC_AUTH_REFRESH_COOKIE "cc_refresh"
#define CC_AUTH_ACCESS_TOKEN_SIZE 2048u
#define CC_AUTH_REFRESH_TOKEN_SIZE 64u
#define CC_AUTH_REFRESH_HASH_SIZE 65u
#define CC_AUTH_COOKIE_SIZE 512u
#define CC_AUTH_USER_AGENT_SIZE 301u
#define CC_AUTH_IP_SIZE 64u

#define CC_AUTH_USER_COLUMNS(alias) \
    alias "id::text, " \
    alias "email::text, " \
    alias "phone, " \
    alias "full_name, " \
    alias "role, " \
    alias "status, " \
    "to_char(" alias "email_verified_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(" alias "phone_verified_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(" alias "last_login_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(" alias "created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(" alias "updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"

static int handle_register(struct mg_connection *conn, const cc_config *config);
static int handle_login(struct mg_connection *conn, const cc_config *config);
static int handle_refresh(struct mg_connection *conn, const cc_config *config);
static int handle_logout(struct mg_connection *conn, const cc_config *config);
static int handle_me(struct mg_connection *conn, const cc_config *config);
static int handle_change_password(struct mg_connection *conn, const cc_config *config);
static int handle_sessions(struct mg_connection *conn, const cc_config *config);
static int handle_delete_session(
    struct mg_connection *conn,
    const cc_config *config,
    const char *session_id
);

static int auth_is_ready(struct mg_connection *conn, const cc_config *config)
{
    if (config == NULL || config->jwt_secret[0] == '\0') {
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "Authentication is not configured."
        );
    }

    return 0;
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

static void request_ip(struct mg_connection *conn, char *out, size_t out_size)
{
    const struct mg_request_info *request = mg_get_request_info(conn);

    if (request == NULL || request->remote_addr[0] == '\0') {
        (void)cc_strlcpy(out, "", out_size);
        return;
    }

    (void)cc_strlcpy(out, request->remote_addr, out_size);
}

static void request_user_agent(struct mg_connection *conn, char *out, size_t out_size)
{
    const char *header = mg_get_header(conn, "User-Agent");

    if (header == NULL) {
        (void)cc_strlcpy(out, "", out_size);
        return;
    }

    (void)cc_strlcpy(out, header, out_size);
}

static int build_refresh_cookie(
    const cc_config *config,
    const char *token,
    char *out,
    size_t out_size
)
{
    if (config == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    const char *secure = config->cookie_secure ? "; Secure" : "";
    int written = 0;

    if (token != NULL) {
        written = snprintf(
            out,
            out_size,
            "%s=%s; Path=/api/v1/auth; HttpOnly; SameSite=Lax; Max-Age=%d%s",
            CC_AUTH_REFRESH_COOKIE,
            token,
            config->refresh_token_ttl_seconds,
            secure
        );
    } else {
        written = snprintf(
            out,
            out_size,
            "%s=; Path=/api/v1/auth; HttpOnly; SameSite=Lax; Max-Age=0%s",
            CC_AUTH_REFRESH_COOKIE,
            secure
        );
    }

    if (written < 0 || (size_t)written >= out_size) {
        return -1;
    }

    return 0;
}

static void clear_refresh_cookie(const cc_config *config, char *out, size_t out_size)
{
    if (build_refresh_cookie(config, NULL, out, out_size) != 0) {
        out[0] = '\0';
    }
}

static int build_session_hint_cookie(const cc_config *config, char *out, size_t out_size)
{
    if (config == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    const int written = snprintf(
        out,
        out_size,
        "cc_session=1; Path=/; Max-Age=%d; SameSite=Lax",
        config->refresh_token_ttl_seconds
    );

    return written >= 0 && (size_t)written < out_size ? 0 : -1;
}

static int build_cleared_session_hint_cookie(
    const cc_config *config,
    char *out,
    size_t out_size
)
{
    if (config == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    const int written = snprintf(
        out,
        out_size,
        "cc_session=; Path=/; Max-Age=0; SameSite=Lax"
    );

    return written >= 0 && (size_t)written < out_size ? 0 : -1;
}

static int send_with_cleared_cookie(
    struct mg_connection *conn,
    const cc_config *config,
    int status,
    const char *code,
    const char *message
)
{
    char refresh_cookie[CC_AUTH_COOKIE_SIZE] = "";
    char hint_cookie[CC_AUTH_COOKIE_SIZE] = "";
    clear_refresh_cookie(config, refresh_cookie, sizeof refresh_cookie);
    (void)build_cleared_session_hint_cookie(config, hint_cookie, sizeof hint_cookie);

    const cc_http_header headers[2] = {
        { .name = "Set-Cookie", .value = refresh_cookie },
        { .name = "Set-Cookie", .value = hint_cookie }
    };
    size_t header_count = 0;

    if (refresh_cookie[0] != '\0') {
        header_count += 1;
    }
    if (hint_cookie[0] != '\0') {
        header_count += 1;
    }

    return cc_http_send_error_ex(
        conn,
        status,
        code,
        message,
        header_count > 0 ? headers : NULL,
        header_count
    );
}

int cc_auth_hash_password(const char *password, char *out, size_t out_size)
{
    if (password == NULL || out == NULL || out_size == 0) {
        return -1;
    }

    unsigned char salt[CC_AUTH_ARGON2_SALT_LENGTH];

    if (RAND_bytes(salt, (int)sizeof salt) != 1) {
        return -1;
    }

    const int result = argon2id_hash_encoded(
        CC_AUTH_ARGON2_ITERATIONS,
        CC_AUTH_ARGON2_MEMORY_KIB,
        CC_AUTH_ARGON2_PARALLELISM,
        password,
        strlen(password),
        salt,
        sizeof salt,
        CC_AUTH_ARGON2_HASH_LENGTH,
        out,
        out_size
    );

    OPENSSL_cleanse(salt, sizeof salt);
    return result == ARGON2_OK ? 0 : -1;
}

int cc_auth_verify_password(const char *encoded_hash, const char *password)
{
    if (encoded_hash == NULL || password == NULL) {
        return 0;
    }

    const int result = argon2id_verify(encoded_hash, password, strlen(password));
    return result == ARGON2_OK ? 1 : 0;
}

static int generate_refresh_token(
    char *token,
    size_t token_size,
    char *hash,
    size_t hash_size
)
{
    if (token == NULL || hash == NULL || token_size < CC_AUTH_REFRESH_TOKEN_SIZE
        || hash_size < CC_AUTH_REFRESH_HASH_SIZE) {
        return -1;
    }

    unsigned char random_bytes[32];

    if (RAND_bytes(random_bytes, (int)sizeof random_bytes) != 1) {
        return -1;
    }

    if (cc_jwt_base64url_encode(
            random_bytes,
            sizeof random_bytes,
            token,
            token_size
        )
        != 0) {
        OPENSSL_cleanse(random_bytes, sizeof random_bytes);
        return -1;
    }

    unsigned char digest[SHA256_DIGEST_LENGTH];

    if (SHA256((const unsigned char *)token, strlen(token), digest) == NULL) {
        OPENSSL_cleanse(random_bytes, sizeof random_bytes);
        return -1;
    }

    static const char hex[] = "0123456789abcdef";

    for (size_t index = 0; index < sizeof digest; ++index) {
        hash[index * 2] = hex[(digest[index] >> 4) & 0x0fu];
        hash[index * 2 + 1] = hex[digest[index] & 0x0fu];
    }
    hash[sizeof digest * 2] = '\0';

    OPENSSL_cleanse(random_bytes, sizeof random_bytes);
    OPENSSL_cleanse(digest, sizeof digest);
    return 0;
}

static int run_transaction_command(cc_db *db, const char *sql)
{
    PGresult *result = cc_db_exec(db, sql, 0, NULL);

    if (result == NULL) {
        return -1;
    }

    const int ok = cc_db_result_ok(result);
    PQclear(result);
    return ok ? 0 : -1;
}

static int create_session(
    cc_db *db,
    const char *user_id,
    const char *token_hash,
    const char *user_agent,
    const char *ip,
    int ttl_seconds,
    char *session_id,
    size_t session_id_size
)
{
    char ttl[32];
    const int ttl_length = snprintf(ttl, sizeof ttl, "%d", ttl_seconds);

    if (ttl_length < 0 || (size_t)ttl_length >= sizeof ttl) {
        return -1;
    }

    const char *params[5] = { user_id, token_hash, user_agent, ip, ttl };
    PGresult *result = cc_db_exec(
        db,
        "INSERT INTO user_sessions "
        "(user_id, refresh_token_hash, user_agent, ip, expires_at) "
        "VALUES ($1::uuid, $2, NULLIF($3, ''), NULLIF($4, '')::inet, "
        "now() + ($5::int * interval '1 second')) "
        "RETURNING id::text",
        5,
        params
    );

    if (result == NULL) {
        return -1;
    }

    if (!cc_db_result_ok(result) || PQntuples(result) != 1) {
        PQclear(result);
        return -1;
    }

    const char *id = PQgetvalue(result, 0, 0);

    if (cc_strlcpy(session_id, id, session_id_size) >= session_id_size) {
        PQclear(result);
        return -1;
    }

    PQclear(result);
    return 0;
}

static int issue_access_token(
    const cc_config *config,
    const char *user_id,
    const char *role,
    const char *session_id,
    char *out,
    size_t out_size
)
{
    return cc_jwt_encode_hs256(
        config->jwt_secret,
        user_id,
        role,
        session_id,
        (long long)config->access_token_ttl_seconds,
        out,
        out_size
    );
}

json_object *cc_auth_user_json(const PGresult *result, int row)
{
    if (result == NULL || row < 0 || row >= PQntuples(result)
        || PQgetisnull(result, row, 0)) {
        return NULL;
    }

    json_object *user = json_object_new_object();

    if (user == NULL) {
        return NULL;
    }

    cc_api_add_pg_string(user, "id", result, row, 0);
    cc_api_add_pg_string(user, "full_name", result, row, 3);
    cc_api_add_pg_string(user, "email", result, row, 1);
    cc_api_add_pg_string(user, "phone", result, row, 2);
    cc_api_add_pg_string(user, "role", result, row, 4);
    cc_api_add_pg_string(user, "status", result, row, 5);
    cc_api_add_pg_string(user, "email_verified_at", result, row, 6);
    cc_api_add_pg_string(user, "phone_verified_at", result, row, 7);
    cc_api_add_pg_string(user, "created_at", result, row, 9);

    return user;
}

static int send_auth_response(
    struct mg_connection *conn,
    const cc_config *config,
    json_object *user,
    const char *access_token,
    int status,
    const char *cookie
)
{
    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(user);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not build the response.");
    }

    json_object_object_add(root, "access_token", json_object_new_string(access_token));
    json_object_object_add(
        root,
        "expires_in",
        json_object_new_int(config->access_token_ttl_seconds)
    );
    json_object_object_add(root, "user", user);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);

    char hint_cookie[CC_AUTH_COOKIE_SIZE];
    hint_cookie[0] = '\0';
    (void)build_session_hint_cookie(config, hint_cookie, sizeof hint_cookie);

    const cc_http_header headers[2] = {
        { .name = "Set-Cookie", .value = cookie != NULL ? cookie : hint_cookie },
        { .name = "Set-Cookie", .value = hint_cookie }
    };
    size_t header_count = 0;

    if (cookie != NULL) {
        header_count += 1;
    }
    if (hint_cookie[0] != '\0') {
        header_count += 1;
    }

    const int sent = cc_http_send_json_ex(
        conn,
        status,
        body,
        header_count > 0 ? headers : NULL,
        header_count
    );

    json_object_put(root);
    return sent;
}

int cc_auth_authenticate(
    struct mg_connection *conn,
    const cc_config *config,
    cc_auth_context *context
)
{
    if (conn == NULL || config == NULL || context == NULL) {
        return 500;
    }

    memset(context, 0, sizeof *context);

    if (config->jwt_secret[0] == '\0') {
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "Authentication is not configured."
        );
    }

    const char *authorization = mg_get_header(conn, "Authorization");

    if (authorization == NULL || strncmp(authorization, "Bearer ", 7) != 0) {
        return cc_http_send_error(
            conn,
            401,
            "UNAUTHORIZED",
            "Provide a Bearer access token."
        );
    }

    const char *token = authorization + 7;

    if (token[0] == '\0') {
        return cc_http_send_error(conn, 401, "UNAUTHORIZED", "Provide a Bearer access token.");
    }

    cc_jwt_claims claims;
    const cc_jwt_result verification = cc_jwt_verify_hs256(config->jwt_secret, token, &claims);

    if (verification == CC_JWT_EXPIRED) {
        return cc_http_send_error(
            conn,
            401,
            "TOKEN_EXPIRED",
            "The access token has expired."
        );
    }

    if (verification != CC_JWT_OK || !cc_validate_uuid(claims.sub)) {
        return cc_http_send_error(conn, 401, "INVALID_TOKEN", "The access token is invalid.");
    }

    if (claims.sid[0] != '\0' && !cc_validate_uuid(claims.sid)) {
        return cc_http_send_error(conn, 401, "INVALID_TOKEN", "The access token is invalid.");
    }

    (void)cc_strlcpy(context->user_id, claims.sub, sizeof context->user_id);
    (void)cc_strlcpy(context->role, claims.role, sizeof context->role);
    (void)cc_strlcpy(context->session_id, claims.sid, sizeof context->session_id);

    return 0;
}

static int read_refresh_cookie(struct mg_connection *conn, char *out, size_t out_size)
{
    const char *cookie_header = mg_get_header(conn, "Cookie");

    if (cookie_header == NULL) {
        return 0;
    }

    const int length = mg_get_cookie(
        cookie_header,
        CC_AUTH_REFRESH_COOKIE,
        out,
        out_size
    );

    if (length <= 0 || out[0] == '\0') {
        return 0;
    }

    return 1;
}

static int handle_register(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *name_value = NULL;
    const char *email_value = NULL;
    const char *phone_value = NULL;
    const char *password_value = NULL;

    if (cc_api_json_field_string(body, "full_name", &name_value) != 1
        || name_value == NULL) {
        json_object_put(body);
        return send_validation_error(conn, "full_name is required.");
    }

    const int email_kind = cc_api_json_field_string(body, "email", &email_value);
    const int phone_kind = cc_api_json_field_string(body, "phone", &phone_value);
    const int password_kind = cc_api_json_field_string(body, "password", &password_value);

    if (email_kind < 0 || phone_kind < 0 || password_kind != 1 || password_value == NULL) {
        json_object_put(body);
        return send_validation_error(conn, "The request fields have invalid types.");
    }

    char full_name[512];
    char email[256];
    char phone[32];
    int has_email = 0;
    int has_phone = 0;

    if (cc_strlcpy(full_name, name_value, sizeof full_name) >= sizeof full_name) {
        json_object_put(body);
        return send_validation_error(conn, "full_name is too long.");
    }

    cc_trim_whitespace(full_name);

    if (!cc_validate_text(full_name, 1, 120)) {
        json_object_put(body);
        return send_validation_error(conn, "full_name must be 1 to 120 characters.");
    }

    if (email_kind == 1 && email_value != NULL && !cc_text_is_blank(email_value)) {
        if (cc_normalize_email(email_value, email, sizeof email) != 0) {
            json_object_put(body);
            return send_validation_error(conn, "email is not a valid address.");
        }
        has_email = 1;
    }

    if (phone_kind == 1 && phone_value != NULL && !cc_text_is_blank(phone_value)) {
        if (cc_normalize_phone(phone_value, phone, sizeof phone) != 0) {
            json_object_put(body);
            return send_validation_error(
                conn,
                "phone must be a valid Indian mobile number."
            );
        }
        has_phone = 1;
    }

    if (!has_email && !has_phone) {
        json_object_put(body);
        return send_validation_error(conn, "Provide an email address or a phone number.");
    }

    if (!cc_validate_password(password_value)) {
        json_object_put(body);
        return send_validation_error(conn, "password must be 8 to 128 characters.");
    }

    char password_hash[CC_AUTH_ENCODED_SIZE];

    if (cc_auth_hash_password(password_value, password_hash, sizeof password_hash) != 0) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not secure the password."
        );
    }

    json_object_put(body);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (run_transaction_command(&db, "BEGIN") != 0) {
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *insert_params[4] = {
        has_email ? email : NULL,
        has_phone ? phone : NULL,
        password_hash,
        full_name
    };

    PGresult *insert_result = cc_db_exec(
        &db,
        "INSERT INTO users (email, phone, password_hash, full_name) "
        "VALUES ($1::citext, $2::text, $3, $4) RETURNING "
        CC_AUTH_USER_COLUMNS(""),
        4,
        insert_params
    );

    if (insert_result == NULL) {
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (!cc_db_result_ok(insert_result) || PQntuples(insert_result) != 1) {
        const char *sqlstate = cc_db_sqlstate(insert_result);
        const char *constraint = cc_db_constraint(insert_result);
        int error_status = 503;
        const char *error_code = "SERVICE_UNAVAILABLE";
        const char *error_message = "The database is temporarily unavailable.";

        if (sqlstate != NULL && strcmp(sqlstate, "23505") == 0) {
            error_status = 409;
            if (constraint != NULL && strstr(constraint, "email") != NULL) {
                error_code = "EMAIL_TAKEN";
                error_message = "An account with this email already exists.";
            } else if (constraint != NULL && strstr(constraint, "phone") != NULL) {
                error_code = "PHONE_TAKEN";
                error_message = "An account with this phone number already exists.";
            } else {
                error_code = "CONFLICT";
                error_message = "The account could not be created.";
            }
        } else if (sqlstate != NULL && strcmp(sqlstate, "23514") == 0) {
            error_status = 400;
            error_code = "CONTACT_REQUIRED";
            error_message = "Provide an email address or a phone number.";
        }

        PQclear(insert_result);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        return cc_http_send_error(conn, error_status, error_code, error_message);
    }

    char user_id[40];
    char role[32];

    if (cc_strlcpy(user_id, PQgetvalue(insert_result, 0, 0), sizeof user_id) >= sizeof user_id
        || cc_strlcpy(role, PQgetvalue(insert_result, 0, 4), sizeof role) >= sizeof role) {
        PQclear(insert_result);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the account.");
    }

    json_object *user = cc_auth_user_json(insert_result, 0);

    if (user == NULL) {
        PQclear(insert_result);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the account.");
    }

    PQclear(insert_result);

    char refresh_token[CC_AUTH_REFRESH_TOKEN_SIZE];
    char refresh_hash[CC_AUTH_REFRESH_HASH_SIZE];
    char session_id[40];
    char user_agent[CC_AUTH_USER_AGENT_SIZE];
    char ip[CC_AUTH_IP_SIZE];

    request_user_agent(conn, user_agent, sizeof user_agent);
    request_ip(conn, ip, sizeof ip);

    if (generate_refresh_token(
            refresh_token,
            sizeof refresh_token,
            refresh_hash,
            sizeof refresh_hash
        )
            != 0
        || create_session(
               &db,
               user_id,
               refresh_hash,
               user_agent,
               ip,
               config->refresh_token_ttl_seconds,
               session_id,
               sizeof session_id
           )
               != 0) {
        json_object_put(user);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the session.");
    }

    if (run_transaction_command(&db, "COMMIT") != 0) {
        (void)run_transaction_command(&db, "ROLLBACK");
        json_object_put(user);
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    cc_db_close(&db);
    OPENSSL_cleanse(password_hash, sizeof password_hash);

    char access_token[CC_AUTH_ACCESS_TOKEN_SIZE];

    if (issue_access_token(
            config,
            user_id,
            role,
            session_id,
            access_token,
            sizeof access_token
        )
        != 0) {
        json_object_put(user);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not issue the access token.");
    }

    char cookie[CC_AUTH_COOKIE_SIZE];

    if (build_refresh_cookie(config, refresh_token, cookie, sizeof cookie) != 0) {
        json_object_put(user);
        OPENSSL_cleanse(access_token, sizeof access_token);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not issue the session.");
    }

    const int sent = send_auth_response(conn, config, user, access_token, 201, cookie);
    OPENSSL_cleanse(access_token, sizeof access_token);
    OPENSSL_cleanse(refresh_token, sizeof refresh_token);
    return sent;
}

static int handle_login(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *identifier_value = NULL;
    const char *password_value = NULL;

    if (cc_api_json_field_string(body, "identifier", &identifier_value) != 1
        || identifier_value == NULL
        || cc_api_json_field_string(body, "password", &password_value) != 1
        || password_value == NULL) {
        json_object_put(body);
        return send_validation_error(conn, "identifier and password are required.");
    }

    if (password_value[0] == '\0' || strlen(password_value) > 512) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            401,
            "INVALID_CREDENTIALS",
            "The email/phone or password is incorrect."
        );
    }

    char identifier[256];

    if (cc_strlcpy(identifier, identifier_value, sizeof identifier) >= sizeof identifier) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            401,
            "INVALID_CREDENTIALS",
            "The email/phone or password is incorrect."
        );
    }

    cc_trim_whitespace(identifier);

    const int is_email = strchr(identifier, '@') != NULL;

    if (is_email) {
        char normalized[256];

        if (cc_normalize_email(identifier, normalized, sizeof normalized) != 0) {
            json_object_put(body);
            return cc_http_send_error(
                conn,
                401,
                "INVALID_CREDENTIALS",
                "The email/phone or password is incorrect."
            );
        }
        (void)cc_strlcpy(identifier, normalized, sizeof identifier);
    } else {
        char normalized[32];

        if (cc_normalize_phone(identifier, normalized, sizeof normalized) != 0) {
            json_object_put(body);
            return cc_http_send_error(
                conn,
                401,
                "INVALID_CREDENTIALS",
                "The email/phone or password is incorrect."
            );
        }
        (void)cc_strlcpy(identifier, normalized, sizeof identifier);
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *lookup_params[1] = { identifier };
    const char *lookup_sql = is_email
        ? "SELECT " CC_AUTH_USER_COLUMNS("") ", password_hash FROM users "
          "WHERE email = $1::citext AND deleted_at IS NULL"
        : "SELECT " CC_AUTH_USER_COLUMNS("") ", password_hash FROM users "
          "WHERE phone = $1::text AND deleted_at IS NULL";

    PGresult *lookup_result = cc_db_exec(&db, lookup_sql, 1, lookup_params);

    if (lookup_result == NULL) {
        json_object_put(body);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (!cc_db_result_ok(lookup_result)) {
        const int sent = cc_api_send_db_error(conn, "login lookup", lookup_result, &db);
        PQclear(lookup_result);
        json_object_put(body);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(lookup_result) != 1) {
        char dummy_hash[CC_AUTH_ENCODED_SIZE];
        if (cc_auth_hash_password(password_value, dummy_hash, sizeof dummy_hash) == 0) {
            OPENSSL_cleanse(dummy_hash, sizeof dummy_hash);
        }
        PQclear(lookup_result);
        json_object_put(body);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            401,
            "INVALID_CREDENTIALS",
            "The email/phone or password is incorrect."
        );
    }

    const char *password_hash = PQgetvalue(lookup_result, 0, 11);
    const char *status = PQgetvalue(lookup_result, 0, 5);

    if (!cc_auth_verify_password(password_hash, password_value)) {
        PQclear(lookup_result);
        json_object_put(body);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            401,
            "INVALID_CREDENTIALS",
            "The email/phone or password is incorrect."
        );
    }

    json_object_put(body);

    if (strcmp(status, "active") != 0) {
        PQclear(lookup_result);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            403,
            "ACCOUNT_DISABLED",
            "This account has been disabled."
        );
    }

    char user_id[40];
    char role[32];

    if (cc_strlcpy(user_id, PQgetvalue(lookup_result, 0, 0), sizeof user_id) >= sizeof user_id
        || cc_strlcpy(role, PQgetvalue(lookup_result, 0, 4), sizeof role) >= sizeof role) {
        PQclear(lookup_result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not sign in.");
    }

    PQclear(lookup_result);

    if (run_transaction_command(&db, "BEGIN") != 0) {
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *update_params[1] = { user_id };
    PGresult *update_result = cc_db_exec(
        &db,
        "UPDATE users SET last_login_at = now() "
        "WHERE id = $1::uuid AND deleted_at IS NULL RETURNING "
        CC_AUTH_USER_COLUMNS(""),
        1,
        update_params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result) || PQntuples(update_result) != 1) {
        if (update_result != NULL) {
            PQclear(update_result);
        }
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    json_object *user = cc_auth_user_json(update_result, 0);

    if (user == NULL) {
        PQclear(update_result);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not sign in.");
    }

    PQclear(update_result);

    char refresh_token[CC_AUTH_REFRESH_TOKEN_SIZE];
    char refresh_hash[CC_AUTH_REFRESH_HASH_SIZE];
    char session_id[40];
    char user_agent[CC_AUTH_USER_AGENT_SIZE];
    char ip[CC_AUTH_IP_SIZE];

    request_user_agent(conn, user_agent, sizeof user_agent);
    request_ip(conn, ip, sizeof ip);

    if (generate_refresh_token(
            refresh_token,
            sizeof refresh_token,
            refresh_hash,
            sizeof refresh_hash
        )
            != 0
        || create_session(
               &db,
               user_id,
               refresh_hash,
               user_agent,
               ip,
               config->refresh_token_ttl_seconds,
               session_id,
               sizeof session_id
           )
               != 0) {
        json_object_put(user);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the session.");
    }

    if (run_transaction_command(&db, "COMMIT") != 0) {
        (void)run_transaction_command(&db, "ROLLBACK");
        json_object_put(user);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    cc_db_close(&db);

    char access_token[CC_AUTH_ACCESS_TOKEN_SIZE];

    if (issue_access_token(
            config,
            user_id,
            role,
            session_id,
            access_token,
            sizeof access_token
        )
        != 0) {
        json_object_put(user);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not issue the access token.");
    }

    char cookie[CC_AUTH_COOKIE_SIZE];

    if (build_refresh_cookie(config, refresh_token, cookie, sizeof cookie) != 0) {
        json_object_put(user);
        OPENSSL_cleanse(access_token, sizeof access_token);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not issue the session.");
    }

    const int sent = send_auth_response(conn, config, user, access_token, 200, cookie);
    OPENSSL_cleanse(access_token, sizeof access_token);
    OPENSSL_cleanse(refresh_token, sizeof refresh_token);
    return sent;
}

static int revoke_all_user_sessions(cc_db *db, const char *user_id)
{
    const char *params[1] = { user_id };

    PGresult *result = cc_db_exec(
        db,
        "UPDATE user_sessions SET revoked_at = now() "
        "WHERE user_id = $1::uuid AND revoked_at IS NULL",
        1,
        params
    );

    if (result == NULL) {
        return -1;
    }

    const int ok = cc_db_result_ok(result);
    PQclear(result);
    return ok ? 0 : -1;
}

static int handle_refresh(struct mg_connection *conn, const cc_config *config)
{
    char refresh_token[256];

    if (!read_refresh_cookie(conn, refresh_token, sizeof refresh_token)) {
        return send_with_cleared_cookie(
            conn,
            config,
            401,
            "INVALID_REFRESH_TOKEN",
            "The refresh session is invalid or has expired."
        );
    }

    char token_hash[CC_AUTH_REFRESH_HASH_SIZE];
    unsigned char digest[SHA256_DIGEST_LENGTH];

    if (SHA256(
            (const unsigned char *)refresh_token,
            strlen(refresh_token),
            digest
        )
        == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not refresh the session.");
    }

    static const char hex[] = "0123456789abcdef";

    for (size_t index = 0; index < sizeof digest; ++index) {
        token_hash[index * 2] = hex[(digest[index] >> 4) & 0x0fu];
        token_hash[index * 2 + 1] = hex[digest[index] & 0x0fu];
    }
    token_hash[sizeof digest * 2] = '\0';
    OPENSSL_cleanse(digest, sizeof digest);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (run_transaction_command(&db, "BEGIN") != 0) {
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *lookup_params[1] = { token_hash };
    PGresult *lookup_result = cc_db_exec(
        &db,
        "SELECT " CC_AUTH_USER_COLUMNS("u.") ", s.id::text, "
        "(s.revoked_at IS NOT NULL)::boolean, (s.expires_at <= now())::boolean "
        "FROM user_sessions s JOIN users u ON u.id = s.user_id "
        "WHERE s.refresh_token_hash = $1 AND u.deleted_at IS NULL "
        "FOR UPDATE OF s",
        1,
        lookup_params
    );

    if (lookup_result == NULL) {
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (!cc_db_result_ok(lookup_result)) {
        const int sent = cc_api_send_db_error(conn, "refresh lookup", lookup_result, &db);
        PQclear(lookup_result);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        return sent;
    }

    if (PQntuples(lookup_result) != 1) {
        PQclear(lookup_result);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_with_cleared_cookie(
            conn,
            config,
            401,
            "INVALID_REFRESH_TOKEN",
            "The refresh session is invalid or has expired."
        );
    }

    char user_id[40];
    char role[32];
    char old_session_id[40];

    (void)cc_strlcpy(user_id, PQgetvalue(lookup_result, 0, 0), sizeof user_id);
    (void)cc_strlcpy(role, PQgetvalue(lookup_result, 0, 4), sizeof role);
    (void)cc_strlcpy(old_session_id, PQgetvalue(lookup_result, 0, 11), sizeof old_session_id);

    const int revoked = cc_api_pg_bool(lookup_result, 0, 12);
    const int expired = cc_api_pg_bool(lookup_result, 0, 13);
    const char *status = PQgetvalue(lookup_result, 0, 5);

    if (revoked) {
        if (revoke_all_user_sessions(&db, user_id) != 0
            || run_transaction_command(&db, "COMMIT") != 0) {
            PQclear(lookup_result);
            (void)run_transaction_command(&db, "ROLLBACK");
            cc_db_close(&db);
            OPENSSL_cleanse(refresh_token, sizeof refresh_token);
            OPENSSL_cleanse(token_hash, sizeof token_hash);
            return cc_http_send_error(
                conn,
                503,
                "SERVICE_UNAVAILABLE",
                "The database is temporarily unavailable."
            );
        }

        PQclear(lookup_result);
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_with_cleared_cookie(
            conn,
            config,
            401,
            "INVALID_REFRESH_TOKEN",
            "Refresh token reuse was detected; all sessions have been revoked."
        );
    }

    if (expired) {
        PQclear(lookup_result);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_with_cleared_cookie(
            conn,
            config,
            401,
            "INVALID_REFRESH_TOKEN",
            "The refresh session is invalid or has expired."
        );
    }

    if (strcmp(status, "active") != 0) {
        if (revoke_all_user_sessions(&db, user_id) != 0
            || run_transaction_command(&db, "COMMIT") != 0) {
            PQclear(lookup_result);
            (void)run_transaction_command(&db, "ROLLBACK");
            cc_db_close(&db);
            OPENSSL_cleanse(refresh_token, sizeof refresh_token);
            OPENSSL_cleanse(token_hash, sizeof token_hash);
            return cc_http_send_error(
                conn,
                503,
                "SERVICE_UNAVAILABLE",
                "The database is temporarily unavailable."
            );
        }

        PQclear(lookup_result);
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_with_cleared_cookie(
            conn,
            config,
            403,
            "ACCOUNT_DISABLED",
            "This account has been disabled."
        );
    }

    json_object *user = cc_auth_user_json(lookup_result, 0);

    if (user == NULL) {
        PQclear(lookup_result);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not refresh the session.");
    }

    PQclear(lookup_result);

    char new_token[CC_AUTH_REFRESH_TOKEN_SIZE];
    char new_hash[CC_AUTH_REFRESH_HASH_SIZE];
    char new_session_id[40];
    char user_agent[CC_AUTH_USER_AGENT_SIZE];
    char ip[CC_AUTH_IP_SIZE];

    request_user_agent(conn, user_agent, sizeof user_agent);
    request_ip(conn, ip, sizeof ip);

    if (generate_refresh_token(new_token, sizeof new_token, new_hash, sizeof new_hash) != 0
        || create_session(
               &db,
               user_id,
               new_hash,
               user_agent,
               ip,
               config->refresh_token_ttl_seconds,
               new_session_id,
               sizeof new_session_id
           )
               != 0) {
        json_object_put(user);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not refresh the session.");
    }

    const char *rotate_params[2] = { old_session_id, new_session_id };
    PGresult *rotate_result = cc_db_exec(
        &db,
        "UPDATE user_sessions "
        "SET revoked_at = now(), last_used_at = now(), replaced_by = $2::uuid "
        "WHERE id = $1::uuid AND revoked_at IS NULL",
        2,
        rotate_params
    );

    if (rotate_result == NULL || !cc_db_result_ok(rotate_result)
        || strcmp(PQcmdTuples(rotate_result), "1") != 0) {
        if (rotate_result != NULL) {
            PQclear(rotate_result);
        }
        json_object_put(user);
        (void)run_transaction_command(&db, "ROLLBACK");
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not refresh the session.");
    }

    PQclear(rotate_result);

    if (run_transaction_command(&db, "COMMIT") != 0) {
        (void)run_transaction_command(&db, "ROLLBACK");
        json_object_put(user);
        cc_db_close(&db);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    cc_db_close(&db);
    OPENSSL_cleanse(refresh_token, sizeof refresh_token);
    OPENSSL_cleanse(token_hash, sizeof token_hash);

    char access_token[CC_AUTH_ACCESS_TOKEN_SIZE];

    if (issue_access_token(
            config,
            user_id,
            role,
            new_session_id,
            access_token,
            sizeof access_token
        )
        != 0) {
        json_object_put(user);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not issue the access token.");
    }

    char cookie[CC_AUTH_COOKIE_SIZE];

    if (build_refresh_cookie(config, new_token, cookie, sizeof cookie) != 0) {
        json_object_put(user);
        OPENSSL_cleanse(access_token, sizeof access_token);
        OPENSSL_cleanse(new_token, sizeof new_token);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not issue the session.");
    }

    const int sent = send_auth_response(conn, config, user, access_token, 200, cookie);
    OPENSSL_cleanse(access_token, sizeof access_token);
    OPENSSL_cleanse(new_token, sizeof new_token);
    return sent;
}

static int handle_logout(struct mg_connection *conn, const cc_config *config)
{
    char refresh_token[256];
    int has_token = read_refresh_cookie(conn, refresh_token, sizeof refresh_token);

    if (has_token) {
        unsigned char digest[SHA256_DIGEST_LENGTH];

        if (SHA256(
                (const unsigned char *)refresh_token,
                strlen(refresh_token),
                digest
            )
            != NULL) {
            static const char hex[] = "0123456789abcdef";
            char token_hash[CC_AUTH_REFRESH_HASH_SIZE];

            for (size_t index = 0; index < sizeof digest; ++index) {
                token_hash[index * 2] = hex[(digest[index] >> 4) & 0x0fu];
                token_hash[index * 2 + 1] = hex[digest[index] & 0x0fu];
            }
            token_hash[sizeof digest * 2] = '\0';

            cc_db db;
            memset(&db, 0, sizeof db);

            if (cc_db_open(&db, config->database_url) == 0) {
                const char *params[1] = { token_hash };
                PGresult *result = cc_db_exec(
                    &db,
                    "UPDATE user_sessions SET revoked_at = now() "
                    "WHERE refresh_token_hash = $1 AND revoked_at IS NULL",
                    1,
                    params
                );

                if (result == NULL || !cc_db_result_ok(result)) {
                    cc_log_warn("logout could not revoke the refresh session");
                }
                if (result != NULL) {
                    PQclear(result);
                }
                cc_db_close(&db);
            } else {
                cc_log_warn("logout could not reach the database");
            }

            OPENSSL_cleanse(token_hash, sizeof token_hash);
        }

        OPENSSL_cleanse(digest, sizeof digest);
        OPENSSL_cleanse(refresh_token, sizeof refresh_token);
    }

    char refresh_cookie[CC_AUTH_COOKIE_SIZE] = "";
    char hint_cookie[CC_AUTH_COOKIE_SIZE] = "";
    clear_refresh_cookie(config, refresh_cookie, sizeof refresh_cookie);
    (void)build_cleared_session_hint_cookie(config, hint_cookie, sizeof hint_cookie);

    const cc_http_header headers[2] = {
        { .name = "Set-Cookie", .value = refresh_cookie },
        { .name = "Set-Cookie", .value = hint_cookie }
    };
    size_t header_count = 0;

    if (refresh_cookie[0] != '\0') {
        header_count += 1;
    }
    if (hint_cookie[0] != '\0') {
        header_count += 1;
    }

    return cc_http_send_empty_ex(
        conn,
        204,
        header_count > 0 ? headers : NULL,
        header_count
    );
}

static int handle_me(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;

    const int auth_status = cc_auth_authenticate(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *params[1] = { context.user_id };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT " CC_AUTH_USER_COLUMNS("") " FROM users "
        "WHERE id = $1::uuid AND deleted_at IS NULL",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "auth me", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 401, "INVALID_TOKEN", "The account is not available.");
    }

    if (strcmp(PQgetvalue(result, 0, 5), "active") != 0) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            403,
            "ACCOUNT_DISABLED",
            "This account has been disabled."
        );
    }

    json_object *user = cc_auth_user_json(result, 0);

    if (user == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the account.");
    }

    PQclear(result);
    cc_db_close(&db);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(user);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not build the response.");
    }

    json_object_object_add(root, "user", user);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_change_password(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;

    const int auth_status = cc_auth_authenticate(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *current_value = NULL;
    const char *new_value = NULL;

    if (cc_api_json_field_string(body, "current_password", &current_value) != 1
        || current_value == NULL
        || cc_api_json_field_string(body, "new_password", &new_value) != 1
        || new_value == NULL) {
        json_object_put(body);
        return send_validation_error(conn, "current_password and new_password are required.");
    }

    if (current_value[0] == '\0' || strlen(current_value) > 512) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            401,
            "INVALID_CREDENTIALS",
            "The current password is incorrect."
        );
    }

    if (!cc_validate_password(new_value)) {
        json_object_put(body);
        return send_validation_error(conn, "new_password must be 8 to 128 characters.");
    }

    char new_password[513];

    if (cc_strlcpy(new_password, new_value, sizeof new_password) >= sizeof new_password) {
        json_object_put(body);
        return send_validation_error(conn, "new_password must be 8 to 128 characters.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *lookup_params[1] = { context.user_id };
    PGresult *lookup_result = cc_db_exec(
        &db,
        "SELECT password_hash, status FROM users "
        "WHERE id = $1::uuid AND deleted_at IS NULL",
        1,
        lookup_params
    );

    if (lookup_result == NULL) {
        json_object_put(body);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (!cc_db_result_ok(lookup_result)) {
        const int sent = cc_api_send_db_error(conn, "change password lookup", lookup_result, &db);
        PQclear(lookup_result);
        json_object_put(body);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(lookup_result) != 1) {
        PQclear(lookup_result);
        json_object_put(body);
        cc_db_close(&db);
        return cc_http_send_error(conn, 401, "INVALID_TOKEN", "The account is not available.");
    }

    if (strcmp(PQgetvalue(lookup_result, 0, 1), "active") != 0) {
        PQclear(lookup_result);
        json_object_put(body);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            403,
            "ACCOUNT_DISABLED",
            "This account has been disabled."
        );
    }

    if (!cc_auth_verify_password(PQgetvalue(lookup_result, 0, 0), current_value)) {
        PQclear(lookup_result);
        json_object_put(body);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            401,
            "INVALID_CREDENTIALS",
            "The current password is incorrect."
        );
    }

    PQclear(lookup_result);
    json_object_put(body);

    char new_hash[CC_AUTH_ENCODED_SIZE];

    if (cc_auth_hash_password(new_password, new_hash, sizeof new_hash) != 0) {
        OPENSSL_cleanse(new_password, sizeof new_password);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not secure the password."
        );
    }

    OPENSSL_cleanse(new_password, sizeof new_password);

    if (run_transaction_command(&db, "BEGIN") != 0) {
        OPENSSL_cleanse(new_hash, sizeof new_hash);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *update_params[2] = { context.user_id, new_hash };
    PGresult *update_result = cc_db_exec(
        &db,
        "UPDATE users SET password_hash = $2 WHERE id = $1::uuid AND deleted_at IS NULL",
        2,
        update_params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result)
        || strcmp(PQcmdTuples(update_result), "1") != 0) {
        if (update_result != NULL) {
            PQclear(update_result);
        }
        (void)run_transaction_command(&db, "ROLLBACK");
        OPENSSL_cleanse(new_hash, sizeof new_hash);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the password.");
    }

    PQclear(update_result);

    PGresult *revoke_result = NULL;

    if (context.session_id[0] != '\0') {
        const char *revoke_params[2] = { context.user_id, context.session_id };
        revoke_result = cc_db_exec(
            &db,
            "UPDATE user_sessions SET revoked_at = now() "
            "WHERE user_id = $1::uuid AND id <> $2::uuid AND revoked_at IS NULL",
            2,
            revoke_params
        );
    } else {
        const char *revoke_params[1] = { context.user_id };
        revoke_result = cc_db_exec(
            &db,
            "UPDATE user_sessions SET revoked_at = now() "
            "WHERE user_id = $1::uuid AND revoked_at IS NULL",
            1,
            revoke_params
        );
    }

    if (revoke_result == NULL || !cc_db_result_ok(revoke_result)) {
        if (revoke_result != NULL) {
            PQclear(revoke_result);
        }
        (void)run_transaction_command(&db, "ROLLBACK");
        OPENSSL_cleanse(new_hash, sizeof new_hash);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the password.");
    }

    PQclear(revoke_result);

    if (run_transaction_command(&db, "COMMIT") != 0) {
        (void)run_transaction_command(&db, "ROLLBACK");
        OPENSSL_cleanse(new_hash, sizeof new_hash);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    cc_db_close(&db);
    OPENSSL_cleanse(new_hash, sizeof new_hash);

    return cc_http_send_json(
        conn,
        200,
        "{\"message\":\"Password updated. Other sessions have been signed out.\"}"
    );
}

static int handle_sessions(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;

    const int auth_status = cc_auth_authenticate(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *params[2] = {
        context.user_id,
        context.session_id[0] != '\0' ? context.session_id : NULL
    };

    PGresult *result = cc_db_exec(
        &db,
        "SELECT id::text, user_agent, host(ip), "
        "to_char(last_used_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(expires_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "(id = $2::uuid) "
        "FROM user_sessions WHERE user_id = $1::uuid "
        "AND revoked_at IS NULL AND expires_at > now() "
        "ORDER BY created_at DESC",
        2,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "session list", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    json_object *sessions = json_object_new_array();

    if (sessions == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list sessions.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *session = json_object_new_object();

        if (session == NULL) {
            continue;
        }

        cc_api_add_pg_string(session, "id", result, row, 0);
        cc_api_add_pg_string(session, "user_agent", result, row, 1);
        cc_api_add_pg_string(session, "ip", result, row, 2);
        cc_api_add_pg_string(session, "last_used_at", result, row, 3);
        cc_api_add_pg_string(session, "created_at", result, row, 4);
        cc_api_add_pg_string(session, "expires_at", result, row, 5);
        cc_api_add_pg_bool(session, "current", result, row, 6);

        json_object_array_add(sessions, session);
    }

    PQclear(result);
    cc_db_close(&db);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(sessions);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list sessions.");
    }

    json_object_object_add(root, "sessions", sessions);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_delete_session(
    struct mg_connection *conn,
    const cc_config *config,
    const char *session_id
)
{
    if (!cc_validate_uuid(session_id)) {
        return cc_http_send_error(conn, 404, "SESSION_NOT_FOUND", "The session was not found.");
    }

    cc_auth_context context;

    const int auth_status = cc_auth_authenticate(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    const char *params[2] = { session_id, context.user_id };
    PGresult *result = cc_db_exec(
        &db,
        "UPDATE user_sessions SET revoked_at = now() "
        "WHERE id = $1::uuid AND user_id = $2::uuid AND revoked_at IS NULL",
        2,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            503,
            "SERVICE_UNAVAILABLE",
            "The database is temporarily unavailable."
        );
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "session revoke", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    const int changed = strcmp(PQcmdTuples(result), "1") == 0;
    PQclear(result);
    cc_db_close(&db);

    if (!changed) {
        return cc_http_send_error(conn, 404, "SESSION_NOT_FOUND", "The session was not found.");
    }

    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

int cc_auth_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/auth", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    const int root = suffix[0] == '\0' || strcmp(suffix, "/") == 0;

    if (root) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (strcmp(suffix, "/register") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        const int ready = auth_is_ready(conn, &app->config);
        return ready != 0 ? ready : handle_register(conn, &app->config);
    }

    if (strcmp(suffix, "/login") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        const int ready = auth_is_ready(conn, &app->config);
        return ready != 0 ? ready : handle_login(conn, &app->config);
    }

    if (strcmp(suffix, "/refresh") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        const int ready = auth_is_ready(conn, &app->config);
        return ready != 0 ? ready : handle_refresh(conn, &app->config);
    }

    if (strcmp(suffix, "/logout") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        return handle_logout(conn, &app->config);
    }

    if (strcmp(suffix, "/me") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        }
        const int ready = auth_is_ready(conn, &app->config);
        return ready != 0 ? ready : handle_me(conn, &app->config);
    }

    if (strcmp(suffix, "/change-password") == 0) {
        if (!cc_http_is_method(conn, "POST")) {
            return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
        }
        const int ready = auth_is_ready(conn, &app->config);
        return ready != 0 ? ready : handle_change_password(conn, &app->config);
    }

    if (strcmp(suffix, "/sessions") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        }
        const int ready = auth_is_ready(conn, &app->config);
        return ready != 0 ? ready : handle_sessions(conn, &app->config);
    }

    if (strncmp(suffix, "/sessions/", 10) == 0) {
        if (!cc_http_is_method(conn, "DELETE")) {
            return cc_http_send_method_not_allowed(conn, "DELETE", "Use DELETE for this endpoint.");
        }

        const char *raw_id = suffix + 10;

        if (raw_id[0] == '\0' || strchr(raw_id, '/') != NULL) {
            return cc_http_send_error(
                conn,
                404,
                "SESSION_NOT_FOUND",
                "The session was not found."
            );
        }

        char decoded[64];

        if (cc_api_decode_path(raw_id, decoded, sizeof decoded) != 0) {
            return cc_http_send_error(
                conn,
                404,
                "SESSION_NOT_FOUND",
                "The session was not found."
            );
        }

        const int ready = auth_is_ready(conn, &app->config);
        return ready != 0 ? ready : handle_delete_session(conn, &app->config, decoded);
    }

    return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
}
