#include "auth_recovery.h"

#include "api_util.h"
#include "app.h"
#include "auth.h"
#include "db.h"
#include "http.h"
#include "jwt.h"
#include "util/log.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

#include <stdio.h>
#include <string.h>

#define CC_RECOVERY_TOKEN_SIZE 64u
#define CC_RECOVERY_HASH_SIZE 65u
#define CC_RECOVERY_PASSWORD_SIZE 513u
#define CC_RECOVERY_ENCODED_SIZE 256u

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

static int transaction_begin(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "BEGIN", 0, NULL);

    if (result == NULL) {
        return -1;
    }

    const int ok = cc_db_result_ok(result);
    PQclear(result);
    return ok ? 0 : -1;
}

static void transaction_rollback(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "ROLLBACK", 0, NULL);

    if (result != NULL) {
        PQclear(result);
    }
}

static int transaction_commit(cc_db *db)
{
    PGresult *result = cc_db_exec(db, "COMMIT", 0, NULL);

    if (result == NULL) {
        return -1;
    }

    const int ok = cc_db_result_ok(result);
    PQclear(result);
    return ok ? 0 : -1;
}

static int recovery_hash_token(const char *token, char *out, size_t out_size)
{
    if (token == NULL || token[0] == '\0' || out == NULL
        || out_size < CC_RECOVERY_HASH_SIZE) {
        return -1;
    }

    unsigned char digest[SHA256_DIGEST_LENGTH];

    if (SHA256((const unsigned char *)token, strlen(token), digest) == NULL) {
        return -1;
    }

    static const char hex[] = "0123456789abcdef";

    for (size_t index = 0; index < sizeof digest; ++index) {
        out[index * 2] = hex[(digest[index] >> 4) & 0x0fu];
        out[index * 2 + 1] = hex[digest[index] & 0x0fu];
    }
    out[sizeof digest * 2] = '\0';

    OPENSSL_cleanse(digest, sizeof digest);
    return 0;
}

static int generate_recovery_token(
    char *token,
    size_t token_size,
    char *hash,
    size_t hash_size
)
{
    if (token == NULL || hash == NULL || token_size < CC_RECOVERY_TOKEN_SIZE
        || hash_size < CC_RECOVERY_HASH_SIZE) {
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
        != 0
        || recovery_hash_token(token, hash, hash_size) != 0) {
        OPENSSL_cleanse(random_bytes, sizeof random_bytes);
        return -1;
    }

    OPENSSL_cleanse(random_bytes, sizeof random_bytes);
    return 0;
}

static int send_generic_message(
    struct mg_connection *conn,
    const char *message,
    const char *debug_token
)
{
    json_object *root = json_object_new_object();

    if (root == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not build the response.");
    }

    json_object_object_add(
        root,
        "message",
        json_object_new_string(message != NULL ? message : "Request received.")
    );

    if (debug_token != NULL && debug_token[0] != '\0') {
        json_object_object_add(root, "debug_token", json_object_new_string(debug_token));
    }

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static void log_development_token(const cc_config *config, const char *kind, const char *token)
{
    if (config != NULL && strcmp(config->environment, "production") != 0) {
        cc_log_info("%s token issued: %s", kind, token);
    }
}

static int handle_forgot_password(struct mg_connection *conn, const cc_config *config)
{
    const char *generic =
        "If an account matches, password reset instructions are on the way.";

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *identifier_value = NULL;
    const int identifier_kind = cc_api_json_field_string(body, "identifier", &identifier_value);

    if (identifier_kind != 1 || identifier_value == NULL
        || identifier_value[0] == '\0' || strlen(identifier_value) > 512) {
        json_object_put(body);
        return send_generic_message(conn, generic, NULL);
    }

    char identifier[256];

    if (cc_strlcpy(identifier, identifier_value, sizeof identifier) >= sizeof identifier) {
        json_object_put(body);
        return send_generic_message(conn, generic, NULL);
    }

    json_object_put(body);
    cc_trim_whitespace(identifier);

    const int is_email = strchr(identifier, '@') != NULL;
    char normalized[256];

    if (is_email) {
        if (cc_normalize_email(identifier, normalized, sizeof normalized) != 0) {
            return send_generic_message(conn, generic, NULL);
        }
    } else {
        if (cc_normalize_phone(identifier, normalized, sizeof normalized) != 0) {
            return send_generic_message(conn, generic, NULL);
        }
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *lookup_params[1] = { normalized };
    PGresult *lookup_result = NULL;

    if (is_email) {
        lookup_result = cc_db_exec(
            &db,
            "SELECT id::text FROM users WHERE email = $1::citext "
            "AND status = 'active' AND deleted_at IS NULL",
            1,
            lookup_params
        );
    } else {
        lookup_result = cc_db_exec(
            &db,
            "SELECT id::text FROM users WHERE phone = $1 AND status = 'active' "
            "AND deleted_at IS NULL",
            1,
            lookup_params
        );
    }

    if (lookup_result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(lookup_result)) {
        const int sent = cc_api_send_db_error(conn, "forgot password lookup", lookup_result, &db);
        PQclear(lookup_result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(lookup_result) != 1) {
        PQclear(lookup_result);
        cc_db_close(&db);
        return send_generic_message(conn, generic, NULL);
    }

    char user_id[40];
    (void)cc_strlcpy(user_id, PQgetvalue(lookup_result, 0, 0), sizeof user_id);
    PQclear(lookup_result);

    char token[CC_RECOVERY_TOKEN_SIZE];
    char token_hash[CC_RECOVERY_HASH_SIZE];

    if (generate_recovery_token(
            token,
            sizeof token,
            token_hash,
            sizeof token_hash
        )
        != 0) {
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not start password recovery."
        );
    }

    if (transaction_begin(&db) != 0) {
        OPENSSL_cleanse(token, sizeof token);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const char *invalidate_params[1] = { user_id };
    PGresult *invalidate_result = cc_db_exec(
        &db,
        "UPDATE password_reset_tokens SET used_at = now() "
        "WHERE user_id = $1::uuid AND used_at IS NULL",
        1,
        invalidate_params
    );

    if (invalidate_result == NULL || !cc_db_result_ok(invalidate_result)) {
        if (invalidate_result != NULL) {
            PQclear(invalidate_result);
        }
        transaction_rollback(&db);
        OPENSSL_cleanse(token, sizeof token);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(invalidate_result);

    const char *insert_params[2] = { user_id, token_hash };
    PGresult *insert_result = cc_db_exec(
        &db,
        "INSERT INTO password_reset_tokens (user_id, token_hash, expires_at) "
        "VALUES ($1::uuid, $2, now() + interval '30 minutes')",
        2,
        insert_params
    );

    if (insert_result == NULL || !cc_db_result_ok(insert_result)) {
        if (insert_result != NULL) {
            PQclear(insert_result);
        }
        transaction_rollback(&db);
        OPENSSL_cleanse(token, sizeof token);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(insert_result);

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        OPENSSL_cleanse(token, sizeof token);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    cc_db_close(&db);

    log_development_token(config, "password reset", token);
    const int sent = send_generic_message(
        conn,
        generic,
        strcmp(config->environment, "development") == 0 ? token : NULL
    );
    OPENSSL_cleanse(token, sizeof token);
    return sent;
}

static int handle_reset_password(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *token_value = NULL;
    const char *password_value = NULL;

    if (cc_api_json_field_string(body, "token", &token_value) != 1
        || token_value == NULL
        || cc_api_json_field_string(body, "new_password", &password_value) != 1
        || password_value == NULL) {
        json_object_put(body);
        return send_validation_error(conn, "token and new_password are required.");
    }

    char token[128];
    char new_password[CC_RECOVERY_PASSWORD_SIZE];

    if (cc_strlcpy(token, token_value, sizeof token) >= sizeof token) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            400,
            "INVALID_RESET_TOKEN",
            "The reset token is invalid or has expired."
        );
    }
    if (cc_strlcpy(new_password, password_value, sizeof new_password) >= sizeof new_password
        || !cc_validate_password(new_password)) {
        json_object_put(body);
        OPENSSL_cleanse(new_password, sizeof new_password);
        return send_validation_error(conn, "new_password must be 8 to 128 characters.");
    }

    json_object_put(body);

    char token_hash[CC_RECOVERY_HASH_SIZE];

    if (recovery_hash_token(token, token_hash, sizeof token_hash) != 0) {
        OPENSSL_cleanse(new_password, sizeof new_password);
        OPENSSL_cleanse(token, sizeof token);
        return cc_http_send_error(
            conn,
            400,
            "INVALID_RESET_TOKEN",
            "The reset token is invalid or has expired."
        );
    }

    char password_hash[CC_RECOVERY_ENCODED_SIZE];

    if (cc_auth_hash_password(new_password, password_hash, sizeof password_hash) != 0) {
        OPENSSL_cleanse(new_password, sizeof new_password);
        OPENSSL_cleanse(token, sizeof token);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not secure the password."
        );
    }

    OPENSSL_cleanse(new_password, sizeof new_password);
    OPENSSL_cleanse(token, sizeof token);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    if (transaction_begin(&db) != 0) {
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    const char *params[1] = { token_hash };
    PGresult *lookup_result = cc_db_exec(
        &db,
        "SELECT t.id::text, t.user_id::text, (t.expires_at <= now()), "
        "(t.used_at IS NOT NULL), u.status "
        "FROM password_reset_tokens t JOIN users u ON u.id = t.user_id "
        "WHERE t.token_hash = $1 FOR UPDATE OF t",
        1,
        params
    );

    if (lookup_result == NULL || !cc_db_result_ok(lookup_result)) {
        if (lookup_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "reset token lookup", lookup_result, &db);
            PQclear(lookup_result);
            transaction_rollback(&db);
            cc_db_close(&db);
            OPENSSL_cleanse(password_hash, sizeof password_hash);
            OPENSSL_cleanse(token_hash, sizeof token_hash);
            return sent;
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    if (PQntuples(lookup_result) != 1) {
        PQclear(lookup_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(
            conn,
            400,
            "INVALID_RESET_TOKEN",
            "The reset token is invalid or has expired."
        );
    }

    const int expired = cc_api_pg_bool(lookup_result, 0, 2);
    const int used = cc_api_pg_bool(lookup_result, 0, 3);

    if (expired || used || strcmp(PQgetvalue(lookup_result, 0, 4), "active") != 0) {
        PQclear(lookup_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(
            conn,
            400,
            "INVALID_RESET_TOKEN",
            "The reset token is invalid or has expired."
        );
    }

    char token_id[40];
    char user_id[40];
    (void)cc_strlcpy(token_id, PQgetvalue(lookup_result, 0, 0), sizeof token_id);
    (void)cc_strlcpy(user_id, PQgetvalue(lookup_result, 0, 1), sizeof user_id);
    PQclear(lookup_result);

    const char *update_params[2] = { user_id, password_hash };
    PGresult *update_result = cc_db_exec(
        &db,
        "UPDATE users SET password_hash = $2 WHERE id = $1::uuid AND deleted_at IS NULL",
        2,
        update_params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result)) {
        if (update_result != NULL) {
            PQclear(update_result);
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    PQclear(update_result);

    const char *used_params[1] = { token_id };
    PGresult *used_result = cc_db_exec(
        &db,
        "UPDATE password_reset_tokens SET used_at = now() "
        "WHERE id = $1::uuid AND used_at IS NULL",
        1,
        used_params
    );

    if (used_result == NULL || !cc_db_result_ok(used_result)) {
        if (used_result != NULL) {
            PQclear(used_result);
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    PQclear(used_result);

    const char *revoke_params[1] = { user_id };
    PGresult *revoke_result = cc_db_exec(
        &db,
        "UPDATE user_sessions SET revoked_at = now() "
        "WHERE user_id = $1::uuid AND revoked_at IS NULL",
        1,
        revoke_params
    );

    if (revoke_result == NULL || !cc_db_result_ok(revoke_result)) {
        if (revoke_result != NULL) {
            PQclear(revoke_result);
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    PQclear(revoke_result);

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(password_hash, sizeof password_hash);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    cc_db_close(&db);
    OPENSSL_cleanse(password_hash, sizeof password_hash);
    OPENSSL_cleanse(token_hash, sizeof token_hash);

    return send_generic_message(
        conn,
        "Password reset. Sign in with your new password.",
        NULL
    );
}

static int handle_verify_email(struct mg_connection *conn, const cc_config *config)
{
    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *token_value = NULL;

    if (cc_api_json_field_string(body, "token", &token_value) != 1
        || token_value == NULL || token_value[0] == '\0') {
        json_object_put(body);
        return send_validation_error(conn, "token is required.");
    }

    char token[128];

    if (cc_strlcpy(token, token_value, sizeof token) >= sizeof token) {
        json_object_put(body);
        return cc_http_send_error(
            conn,
            400,
            "INVALID_VERIFICATION_TOKEN",
            "The verification token is invalid or has expired."
        );
    }

    json_object_put(body);

    char token_hash[CC_RECOVERY_HASH_SIZE];

    if (recovery_hash_token(token, token_hash, sizeof token_hash) != 0) {
        OPENSSL_cleanse(token, sizeof token);
        return cc_http_send_error(
            conn,
            400,
            "INVALID_VERIFICATION_TOKEN",
            "The verification token is invalid or has expired."
        );
    }

    OPENSSL_cleanse(token, sizeof token);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    if (transaction_begin(&db) != 0) {
        cc_db_close(&db);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    const char *params[1] = { token_hash };
    PGresult *lookup_result = cc_db_exec(
        &db,
        "SELECT t.id::text, t.user_id::text, (t.expires_at <= now()), "
        "(t.used_at IS NOT NULL), u.status "
        "FROM email_verification_tokens t JOIN users u ON u.id = t.user_id "
        "WHERE t.token_hash = $1 FOR UPDATE OF t",
        1,
        params
    );

    if (lookup_result == NULL || !cc_db_result_ok(lookup_result)) {
        if (lookup_result != NULL) {
            const int sent = cc_api_send_db_error(conn, "verification lookup", lookup_result, &db);
            PQclear(lookup_result);
            transaction_rollback(&db);
            cc_db_close(&db);
            OPENSSL_cleanse(token_hash, sizeof token_hash);
            return sent;
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    if (PQntuples(lookup_result) != 1) {
        PQclear(lookup_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(
            conn,
            400,
            "INVALID_VERIFICATION_TOKEN",
            "The verification token is invalid or has expired."
        );
    }

    const int expired = cc_api_pg_bool(lookup_result, 0, 2);
    const int used = cc_api_pg_bool(lookup_result, 0, 3);

    if (expired || used || strcmp(PQgetvalue(lookup_result, 0, 4), "active") != 0) {
        PQclear(lookup_result);
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return cc_http_send_error(
            conn,
            400,
            "INVALID_VERIFICATION_TOKEN",
            "The verification token is invalid or has expired."
        );
    }

    char token_id[40];
    char user_id[40];
    (void)cc_strlcpy(token_id, PQgetvalue(lookup_result, 0, 0), sizeof token_id);
    (void)cc_strlcpy(user_id, PQgetvalue(lookup_result, 0, 1), sizeof user_id);
    PQclear(lookup_result);

    const char *update_params[1] = { user_id };
    PGresult *update_result = cc_db_exec(
        &db,
        "UPDATE users SET email_verified_at = COALESCE(email_verified_at, now()) "
        "WHERE id = $1::uuid",
        1,
        update_params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result)) {
        if (update_result != NULL) {
            PQclear(update_result);
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    PQclear(update_result);

    const char *used_params[2] = { user_id, token_id };
    PGresult *used_result = cc_db_exec(
        &db,
        "UPDATE email_verification_tokens SET used_at = now() "
        "WHERE user_id = $1::uuid AND (used_at IS NULL OR id = $2::uuid)",
        2,
        used_params
    );

    if (used_result == NULL || !cc_db_result_ok(used_result)) {
        if (used_result != NULL) {
            PQclear(used_result);
        }
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    PQclear(used_result);

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        cc_db_close(&db);
        OPENSSL_cleanse(token_hash, sizeof token_hash);
        return send_db_unavailable(conn);
    }

    cc_db_close(&db);
    OPENSSL_cleanse(token_hash, sizeof token_hash);

    return send_generic_message(conn, "Email verified.", NULL);
}

static int handle_resend_verification(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;
    const int auth_status = cc_auth_authenticate(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    const char *generic =
        "If this account has an unverified email, a verification message is on the way.";

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { context.user_id };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT email::text, (email_verified_at IS NOT NULL), status "
        "FROM users WHERE id = $1::uuid AND deleted_at IS NULL",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "resend verification", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 401, "INVALID_TOKEN", "The account is not available.");
    }

    const int has_email = !PQgetisnull(result, 0, 0);
    const int verified = cc_api_pg_bool(result, 0, 1);
    const char *status = PQgetvalue(result, 0, 2);

    if (strcmp(status, "active") != 0) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            403,
            "ACCOUNT_DISABLED",
            "This account has been disabled."
        );
    }

    PQclear(result);

    if (!has_email || verified) {
        cc_db_close(&db);
        return send_generic_message(conn, generic, NULL);
    }

    char token[CC_RECOVERY_TOKEN_SIZE];
    char token_hash[CC_RECOVERY_HASH_SIZE];

    if (generate_recovery_token(
            token,
            sizeof token,
            token_hash,
            sizeof token_hash
        )
        != 0) {
        cc_db_close(&db);
        return cc_http_send_error(
            conn,
            500,
            "INTERNAL_ERROR",
            "Could not start email verification."
        );
    }

    if (transaction_begin(&db) != 0) {
        OPENSSL_cleanse(token, sizeof token);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    const char *invalidate_params[1] = { context.user_id };
    PGresult *invalidate_result = cc_db_exec(
        &db,
        "UPDATE email_verification_tokens SET used_at = now() "
        "WHERE user_id = $1::uuid AND used_at IS NULL",
        1,
        invalidate_params
    );

    if (invalidate_result == NULL || !cc_db_result_ok(invalidate_result)) {
        if (invalidate_result != NULL) {
            PQclear(invalidate_result);
        }
        transaction_rollback(&db);
        OPENSSL_cleanse(token, sizeof token);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(invalidate_result);

    const char *insert_params[2] = { context.user_id, token_hash };
    PGresult *insert_result = cc_db_exec(
        &db,
        "INSERT INTO email_verification_tokens (user_id, token_hash, expires_at) "
        "VALUES ($1::uuid, $2, now() + interval '24 hours')",
        2,
        insert_params
    );

    if (insert_result == NULL || !cc_db_result_ok(insert_result)) {
        if (insert_result != NULL) {
            PQclear(insert_result);
        }
        transaction_rollback(&db);
        OPENSSL_cleanse(token, sizeof token);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(insert_result);

    if (transaction_commit(&db) != 0) {
        transaction_rollback(&db);
        OPENSSL_cleanse(token, sizeof token);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    cc_db_close(&db);

    log_development_token(config, "email verification", token);
    const int sent = send_generic_message(
        conn,
        generic,
        strcmp(config->environment, "development") == 0 ? token : NULL
    );
    OPENSSL_cleanse(token, sizeof token);
    return sent;
}

static int recovery_endpoint(
    struct mg_connection *conn,
    void *cbdata,
    const char *prefix,
    int (*handler)(struct mg_connection *, const cc_config *)
)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[32];

    if (cc_api_path_suffix(conn, prefix, suffix, sizeof suffix) != 0
        || (suffix[0] != '\0' && strcmp(suffix, "/") != 0)) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (!cc_http_is_method(conn, "POST")) {
        return cc_http_send_method_not_allowed(conn, "POST", "Use POST for this endpoint.");
    }

    return handler(conn, &app->config);
}

int cc_auth_recovery_forgot_handle(struct mg_connection *conn, void *cbdata)
{
    return recovery_endpoint(
        conn,
        cbdata,
        "/api/v1/auth/forgot-password",
        handle_forgot_password
    );
}

int cc_auth_recovery_reset_handle(struct mg_connection *conn, void *cbdata)
{
    return recovery_endpoint(
        conn,
        cbdata,
        "/api/v1/auth/reset-password",
        handle_reset_password
    );
}

int cc_auth_recovery_verify_handle(struct mg_connection *conn, void *cbdata)
{
    return recovery_endpoint(
        conn,
        cbdata,
        "/api/v1/auth/verify-email",
        handle_verify_email
    );
}

int cc_auth_recovery_resend_handle(struct mg_connection *conn, void *cbdata)
{
    return recovery_endpoint(
        conn,
        cbdata,
        "/api/v1/auth/resend-verification",
        handle_resend_verification
    );
}
