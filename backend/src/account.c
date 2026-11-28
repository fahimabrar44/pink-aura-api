#include "account.h"

#include "api_util.h"
#include "app.h"
#include "auth.h"
#include "db.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <json-c/json.h>
#include <libpq-fe.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CC_ACCOUNT_USER_COLUMNS \
    "id::text, email::text, phone, full_name, role, status, " \
    "to_char(email_verified_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(phone_verified_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(last_login_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"

#define CC_ADDRESS_COLUMNS \
    "id::text, label, recipient, phone, division, district, thana, address_line, postcode, " \
    "is_default, " \
    "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), " \
    "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"')"

/* Sized for the worst-case UTF-8 expansion of each code-point limit. */
#define CC_ADDRESS_LABEL_SIZE 241u
#define CC_ADDRESS_NAME_SIZE 481u
#define CC_ADDRESS_LINE_SIZE 2001u
#define CC_ADDRESS_POSTCODE_SIZE 81u
#define CC_ADDRESS_PHONE_SIZE 16u

typedef struct cc_address_values {
    char label[CC_ADDRESS_LABEL_SIZE];
    char recipient[CC_ADDRESS_NAME_SIZE];
    char phone[CC_ADDRESS_PHONE_SIZE];
    char division[CC_ADDRESS_NAME_SIZE];
    char district[CC_ADDRESS_NAME_SIZE];
    char thana[CC_ADDRESS_NAME_SIZE];
    char address_line[CC_ADDRESS_LINE_SIZE];
    char postcode[CC_ADDRESS_POSTCODE_SIZE];
    int is_default;
} cc_address_values;

static int handle_profile(struct mg_connection *conn, const cc_config *config);
static int handle_addresses(struct mg_connection *conn, const cc_config *config);
static int handle_create_address(struct mg_connection *conn, const cc_config *config);
static int handle_update_address(
    struct mg_connection *conn,
    const cc_config *config,
    const char *address_id
);
static int handle_delete_address(
    struct mg_connection *conn,
    const cc_config *config,
    const char *address_id
);
static int handle_orders(struct mg_connection *conn, const cc_config *config);
static int handle_order(
    struct mg_connection *conn,
    const cc_config *config,
    const char *order_id
);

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

static int send_json_with_key(
    struct mg_connection *conn,
    int status,
    const char *key,
    json_object *value
)
{
    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(value);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not build the response.");
    }

    json_object_object_add(root, key, value);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, status, body);
    json_object_put(root);
    return sent;
}

static int authenticate_or_error(struct mg_connection *conn, const cc_config *config,
                                 cc_auth_context *context)
{
    return cc_auth_authenticate(conn, config, context);
}

static int copy_trimmed(
    const char *input,
    char *output,
    size_t output_size,
    size_t minimum,
    size_t maximum
)
{
    if (input == NULL || cc_strlcpy(output, input, output_size) >= output_size) {
        return -1;
    }

    cc_trim_whitespace(output);

    if (!cc_validate_text(output, minimum, maximum)) {
        return -1;
    }

    return 0;
}

static int parse_address_values(
    struct mg_connection *conn,
    json_object *body,
    cc_address_values *values,
    int is_patch
)
{
    const char *field = NULL;
    int kind = 0;

    if (!is_patch) {
        (void)cc_strlcpy(values->label, "Home", sizeof values->label);
        values->is_default = 0;
    }

    kind = cc_api_json_field_string(body, "label", &field);

    if (kind == -1) {
        return send_validation_error(conn, "label has an invalid type.");
    }
    if (kind == 1) {
        if (copy_trimmed(field, values->label, sizeof values->label, 1, 60) != 0) {
            return send_validation_error(conn, "label must be 1 to 60 characters.");
        }
    } else if (!is_patch) {
        (void)cc_strlcpy(values->label, "Home", sizeof values->label);
    }

    kind = cc_api_json_field_string(body, "recipient", &field);

    if (kind == -1) {
        return send_validation_error(conn, "recipient has an invalid type.");
    }
    if (kind == 1 || !is_patch) {
        if (kind != 1
            || copy_trimmed(field, values->recipient, sizeof values->recipient, 1, 120) != 0) {
            return send_validation_error(conn, "recipient must be 1 to 120 characters.");
        }
    }

    kind = cc_api_json_field_string(body, "phone", &field);

    if (kind == -1) {
        return send_validation_error(conn, "phone has an invalid type.");
    }
    if (kind == 1 || !is_patch) {
        if (kind != 1 || cc_normalize_phone(field, values->phone, sizeof values->phone) != 0) {
            return send_validation_error(
                conn,
                "phone must be a valid Bangladeshi mobile number."
            );
        }
    }

    kind = cc_api_json_field_string(body, "division", &field);

    if (kind == -1) {
        return send_validation_error(conn, "division has an invalid type.");
    }
    if (kind == 1 || !is_patch) {
        if (kind != 1
            || copy_trimmed(field, values->division, sizeof values->division, 1, 120) != 0) {
            return send_validation_error(conn, "division must be 1 to 120 characters.");
        }
    }

    kind = cc_api_json_field_string(body, "district", &field);

    if (kind == -1) {
        return send_validation_error(conn, "district has an invalid type.");
    }
    if (kind == 1 || !is_patch) {
        if (kind != 1
            || copy_trimmed(field, values->district, sizeof values->district, 1, 120) != 0) {
            return send_validation_error(conn, "district must be 1 to 120 characters.");
        }
    }

    kind = cc_api_json_field_string(body, "thana", &field);

    if (kind == -1) {
        return send_validation_error(conn, "thana has an invalid type.");
    }
    if (kind == 1 || !is_patch) {
        if (kind != 1
            || copy_trimmed(field, values->thana, sizeof values->thana, 1, 120) != 0) {
            return send_validation_error(conn, "thana must be 1 to 120 characters.");
        }
    }

    kind = cc_api_json_field_string(body, "address_line", &field);

    if (kind == -1) {
        return send_validation_error(conn, "address_line has an invalid type.");
    }
    if (kind == 1 || !is_patch) {
        if (kind != 1
            || copy_trimmed(
                   field,
                   values->address_line,
                   sizeof values->address_line,
                   3,
                   500
               )
                != 0) {
            return send_validation_error(conn, "address_line must be 3 to 500 characters.");
        }
    }

    const char *postcode = NULL;
    kind = cc_api_json_field_string(body, "postcode", &postcode);

    if (kind == -1) {
        return send_validation_error(conn, "postcode has an invalid type.");
    }
    if (kind == 1) {
        if (cc_text_is_blank(postcode)) {
            values->postcode[0] = '\0';
        } else if (copy_trimmed(
                       postcode,
                       values->postcode,
                       sizeof values->postcode,
                       1,
                       20
                   )
                   != 0) {
            return send_validation_error(conn, "postcode must be at most 20 characters.");
        }
    } else if (kind == 2) {
        values->postcode[0] = '\0';
    } else if (!is_patch) {
        values->postcode[0] = '\0';
    }

    int bool_value = 0;
    const int bool_kind = cc_api_json_field_bool(body, "is_default", &bool_value);

    if (bool_kind == -1) {
        return send_validation_error(conn, "is_default must be a boolean.");
    }
    if (bool_kind == 1) {
        values->is_default = bool_value;
    } else if (!is_patch) {
        values->is_default = 0;
    }

    return 0;
}

static json_object *address_json(const PGresult *result, int row)
{
    if (result == NULL || row < 0 || row >= PQntuples(result) || PQgetisnull(result, row, 0)) {
        return NULL;
    }

    json_object *address = json_object_new_object();

    if (address == NULL) {
        return NULL;
    }

    cc_api_add_pg_string(address, "id", result, row, 0);
    cc_api_add_pg_string(address, "label", result, row, 1);
    cc_api_add_pg_string(address, "recipient", result, row, 2);
    cc_api_add_pg_string(address, "phone", result, row, 3);
    cc_api_add_pg_string(address, "division", result, row, 4);
    cc_api_add_pg_string(address, "district", result, row, 5);
    cc_api_add_pg_string(address, "thana", result, row, 6);
    cc_api_add_pg_string(address, "address_line", result, row, 7);
    cc_api_add_pg_string(address, "postcode", result, row, 8);
    cc_api_add_pg_bool(address, "is_default", result, row, 9);
    cc_api_add_pg_string(address, "created_at", result, row, 10);
    cc_api_add_pg_string(address, "updated_at", result, row, 11);

    return address;
}

static int handle_profile(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;
    const int auth_status = authenticate_or_error(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    const char *full_name_value = NULL;
    const char *email_value = NULL;
    const char *phone_value = NULL;

    const int name_kind = cc_api_json_field_string(body, "full_name", &full_name_value);
    const int email_kind = cc_api_json_field_string(body, "email", &email_value);
    const int phone_kind = cc_api_json_field_string(body, "phone", &phone_value);

    if (name_kind < 0 || email_kind < 0 || phone_kind < 0) {
        json_object_put(body);
        return send_validation_error(conn, "One or more profile fields have invalid types.");
    }

    const int has_name = name_kind != 0;
    const int has_email = email_kind != 0;
    const int has_phone = phone_kind != 0;

    if (!has_name && !has_email && !has_phone) {
        json_object_put(body);
        return send_validation_error(conn, "Provide at least one profile field to update.");
    }

    char full_name[512];
    char email[256];
    char phone[16];
    const char *email_param = NULL;
    const char *phone_param = NULL;

    if (has_name) {
        if (name_kind != 1 || full_name_value == NULL
            || copy_trimmed(
                   full_name_value,
                   full_name,
                   sizeof full_name,
                   1,
                   120
               )
                != 0) {
            json_object_put(body);
            return send_validation_error(conn, "full_name must be 1 to 120 characters.");
        }
    }

    if (has_email && email_kind == 1) {
        if (email_value == NULL
            || cc_normalize_email(email_value, email, sizeof email) != 0) {
            json_object_put(body);
            return send_validation_error(conn, "email is not a valid address.");
        }
        email_param = email;
    } else if (email_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "email has an invalid type.");
    }

    if (has_phone && phone_kind == 1) {
        if (phone_value == NULL
            || cc_normalize_phone(phone_value, phone, sizeof phone) != 0) {
            json_object_put(body);
            return send_validation_error(
                conn,
                "phone must be a valid Bangladeshi mobile number."
            );
        }
        phone_param = phone;
    } else if (phone_kind == -1) {
        json_object_put(body);
        return send_validation_error(conn, "phone has an invalid type.");
    }

    json_object_put(body);

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[7] = {
        context.user_id,
        has_name ? "true" : "false",
        has_name ? full_name : NULL,
        has_email ? "true" : "false",
        has_email ? email_param : NULL,
        has_phone ? "true" : "false",
        has_phone ? phone_param : NULL
    };

    PGresult *result = cc_db_exec(
        &db,
        "UPDATE users SET "
        "full_name = CASE WHEN $2::boolean THEN $3::text ELSE full_name END, "
        "email = CASE WHEN $4::boolean THEN $5::citext ELSE email END, "
        "phone = CASE WHEN $6::boolean THEN $7::text ELSE phone END "
        "WHERE id = $1::uuid AND deleted_at IS NULL RETURNING "
        CC_ACCOUNT_USER_COLUMNS,
        7,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const char *sqlstate = cc_db_sqlstate(result);
        const char *constraint = cc_db_constraint(result);
        int error_status = 503;
        const char *error_code = "SERVICE_UNAVAILABLE";
        const char *error_message = "The database is temporarily unavailable.";

        if (sqlstate != NULL && strcmp(sqlstate, "23505") == 0) {
            error_status = 409;
            if (constraint != NULL && strstr(constraint, "email") != NULL) {
                error_code = "EMAIL_TAKEN";
                error_message = "Another account already uses this email.";
            } else if (constraint != NULL && strstr(constraint, "phone") != NULL) {
                error_code = "PHONE_TAKEN";
                error_message = "Another account already uses this phone number.";
            } else {
                error_code = "CONFLICT";
                error_message = "The profile could not be updated.";
            }
        } else if (sqlstate != NULL && strcmp(sqlstate, "23514") == 0) {
            error_status = 400;
            error_code = "CONTACT_REQUIRED";
            error_message = "An account must keep an email address or a phone number.";
        }

        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, error_status, error_code, error_message);
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 401, "INVALID_TOKEN", "The account is not available.");
    }

    json_object *user = cc_auth_user_json(result, 0);

    if (user == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the profile.");
    }

    PQclear(result);
    cc_db_close(&db);

    return send_json_with_key(conn, 200, "user", user);
}

static int handle_addresses(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;
    const int auth_status = authenticate_or_error(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[1] = { context.user_id };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT " CC_ADDRESS_COLUMNS " FROM addresses "
        "WHERE user_id = $1::uuid ORDER BY is_default DESC, created_at DESC",
        1,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "address list", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    json_object *addresses = json_object_new_array();

    if (addresses == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list addresses.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *address = address_json(result, row);

        if (address != NULL) {
            json_object_array_add(addresses, address);
        }
    }

    PQclear(result);
    cc_db_close(&db);

    return send_json_with_key(conn, 200, "addresses", addresses);
}

static int handle_create_address(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;
    const int auth_status = authenticate_or_error(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    cc_address_values values;
    memset(&values, 0, sizeof values);

    const int parse_status = parse_address_values(conn, body, &values, 0);
    json_object_put(body);

    if (parse_status != 0) {
        return parse_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    /* Transaction keeps the one-default-address invariant under concurrency. */
    PGresult *begin_result = cc_db_exec(&db, "BEGIN", 0, NULL);

    if (begin_result == NULL || !cc_db_result_ok(begin_result)) {
        if (begin_result != NULL) {
            PQclear(begin_result);
        }
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(begin_result);

    if (values.is_default) {
        const char *clear_params[1] = { context.user_id };
        PGresult *clear_result = cc_db_exec(
            &db,
            "UPDATE addresses SET is_default = false "
            "WHERE user_id = $1::uuid AND is_default",
            1,
            clear_params
        );

        if (clear_result == NULL || !cc_db_result_ok(clear_result)) {
            if (clear_result != NULL) {
                PQclear(clear_result);
            }
            (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
            cc_db_close(&db);
            return send_db_unavailable(conn);
        }

        PQclear(clear_result);
    }

    const char *params[10] = {
        context.user_id,
        values.label,
        values.recipient,
        values.phone,
        values.division,
        values.district,
        values.thana,
        values.address_line,
        values.postcode[0] != '\0' ? values.postcode : NULL,
        values.is_default ? "true" : "false"
    };

    PGresult *insert_result = cc_db_exec(
        &db,
        "INSERT INTO addresses "
        "(user_id, label, recipient, phone, division, district, thana, address_line, postcode, is_default) "
        "VALUES ($1::uuid, $2, $3, $4, $5, $6, $7, $8, $9, $10::boolean) "
        "RETURNING " CC_ADDRESS_COLUMNS,
        10,
        params
    );

    if (insert_result == NULL || !cc_db_result_ok(insert_result) || PQntuples(insert_result) != 1) {
        const char *sqlstate = insert_result != NULL ? cc_db_sqlstate(insert_result) : NULL;
        if (insert_result != NULL) {
            PQclear(insert_result);
        }
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        cc_db_close(&db);

        if (sqlstate != NULL && strcmp(sqlstate, "23505") == 0) {
            return cc_http_send_error(
                conn,
                409,
                "CONFLICT",
                "A default address already exists. Please retry."
            );
        }

        return send_db_unavailable(conn);
    }

    json_object *address = address_json(insert_result, 0);

    if (address == NULL) {
        PQclear(insert_result);
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not create the address.");
    }

    PQclear(insert_result);

    PGresult *commit_result = cc_db_exec(&db, "COMMIT", 0, NULL);

    if (commit_result == NULL || !cc_db_result_ok(commit_result)) {
        if (commit_result != NULL) {
            PQclear(commit_result);
        }
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        json_object_put(address);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(commit_result);
    cc_db_close(&db);

    return send_json_with_key(conn, 201, "address", address);
}

static int load_address(
    cc_db *db,
    const char *address_id,
    const char *user_id,
    cc_address_values *values,
    PGresult **out_result
)
{
    const char *params[2] = { address_id, user_id };
    PGresult *result = cc_db_exec(
        db,
        "SELECT label, recipient, phone, division, district, thana, address_line, postcode, "
        "is_default FROM addresses WHERE id = $1::uuid AND user_id = $2::uuid FOR UPDATE",
        2,
        params
    );

    if (result == NULL) {
        return -1;
    }

    if (!cc_db_result_ok(result)) {
        *out_result = result;
        return -2;
    }

    if (PQntuples(result) != 1) {
        PQclear(result);
        return 1;
    }

    (void)cc_strlcpy(values->label, PQgetvalue(result, 0, 0), sizeof values->label);
    (void)cc_strlcpy(values->recipient, PQgetvalue(result, 0, 1), sizeof values->recipient);
    (void)cc_strlcpy(values->phone, PQgetvalue(result, 0, 2), sizeof values->phone);
    (void)cc_strlcpy(values->division, PQgetvalue(result, 0, 3), sizeof values->division);
    (void)cc_strlcpy(values->district, PQgetvalue(result, 0, 4), sizeof values->district);
    (void)cc_strlcpy(values->thana, PQgetvalue(result, 0, 5), sizeof values->thana);
    (void)cc_strlcpy(values->address_line, PQgetvalue(result, 0, 6), sizeof values->address_line);

    if (PQgetisnull(result, 0, 7)) {
        values->postcode[0] = '\0';
    } else {
        (void)cc_strlcpy(values->postcode, PQgetvalue(result, 0, 7), sizeof values->postcode);
    }

    values->is_default = cc_api_pg_bool(result, 0, 8);

    PQclear(result);
    *out_result = NULL;
    return 0;
}

static int handle_update_address(
    struct mg_connection *conn,
    const cc_config *config,
    const char *address_id
)
{
    if (!cc_validate_uuid(address_id)) {
        return cc_http_send_error(conn, 404, "ADDRESS_NOT_FOUND", "The address was not found.");
    }

    cc_auth_context context;
    const int auth_status = authenticate_or_error(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    json_object *body = NULL;
    const int body_status = cc_api_read_json(conn, &body);

    if (body_status != 0) {
        return body_status;
    }

    if (!json_object_is_type(body, json_type_object)) {
        json_object_put(body);
        return send_validation_error(conn, "The request body must be an object.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        json_object_put(body);
        return send_db_unavailable(conn);
    }

    PGresult *begin_result = cc_db_exec(&db, "BEGIN", 0, NULL);

    if (begin_result == NULL || !cc_db_result_ok(begin_result)) {
        if (begin_result != NULL) {
            PQclear(begin_result);
        }
        json_object_put(body);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(begin_result);

    cc_address_values values;
    memset(&values, 0, sizeof values);

    PGresult *load_error = NULL;
    const int load_status = load_address(&db, address_id, context.user_id, &values, &load_error);

    if (load_status == -2) {
        const int sent = cc_api_send_db_error(conn, "address load", load_error, &db);
        PQclear(load_error);
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        json_object_put(body);
        cc_db_close(&db);
        return sent;
    }

    if (load_status != 0) {
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        json_object_put(body);
        cc_db_close(&db);
        if (load_status == 1) {
            return cc_http_send_error(
                conn,
                404,
                "ADDRESS_NOT_FOUND",
                "The address was not found."
            );
        }
        return send_db_unavailable(conn);
    }

    const int parse_status = parse_address_values(conn, body, &values, 1);
    json_object_put(body);

    if (parse_status != 0) {
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        cc_db_close(&db);
        return parse_status;
    }

    if (values.is_default) {
        const char *clear_params[2] = { context.user_id, address_id };
        PGresult *clear_result = cc_db_exec(
            &db,
            "UPDATE addresses SET is_default = false "
            "WHERE user_id = $1::uuid AND id <> $2::uuid AND is_default",
            2,
            clear_params
        );

        if (clear_result == NULL || !cc_db_result_ok(clear_result)) {
            if (clear_result != NULL) {
                PQclear(clear_result);
            }
            (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
            cc_db_close(&db);
            return send_db_unavailable(conn);
        }

        PQclear(clear_result);
    }

    const char *params[11] = {
        address_id,
        context.user_id,
        values.label,
        values.recipient,
        values.phone,
        values.division,
        values.district,
        values.thana,
        values.address_line,
        values.postcode[0] != '\0' ? values.postcode : NULL,
        values.is_default ? "true" : "false"
    };

    PGresult *update_result = cc_db_exec(
        &db,
        "UPDATE addresses SET label = $3, recipient = $4, phone = $5, division = $6, "
        "district = $7, thana = $8, address_line = $9, postcode = $10, is_default = $11::boolean "
        "WHERE id = $1::uuid AND user_id = $2::uuid RETURNING " CC_ADDRESS_COLUMNS,
        11,
        params
    );

    if (update_result == NULL || !cc_db_result_ok(update_result) || PQntuples(update_result) != 1) {
        const char *sqlstate = update_result != NULL ? cc_db_sqlstate(update_result) : NULL;
        if (update_result != NULL) {
            PQclear(update_result);
        }
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        cc_db_close(&db);

        if (sqlstate != NULL && strcmp(sqlstate, "23505") == 0) {
            return cc_http_send_error(
                conn,
                409,
                "CONFLICT",
                "A default address already exists. Please retry."
            );
        }

        return send_db_unavailable(conn);
    }

    json_object *address = address_json(update_result, 0);

    if (address == NULL) {
        PQclear(update_result);
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not update the address.");
    }

    PQclear(update_result);

    PGresult *commit_result = cc_db_exec(&db, "COMMIT", 0, NULL);

    if (commit_result == NULL || !cc_db_result_ok(commit_result)) {
        if (commit_result != NULL) {
            PQclear(commit_result);
        }
        (void)cc_db_exec(&db, "ROLLBACK", 0, NULL);
        json_object_put(address);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    PQclear(commit_result);
    cc_db_close(&db);

    return send_json_with_key(conn, 200, "address", address);
}

static int handle_delete_address(
    struct mg_connection *conn,
    const cc_config *config,
    const char *address_id
)
{
    if (!cc_validate_uuid(address_id)) {
        return cc_http_send_error(conn, 404, "ADDRESS_NOT_FOUND", "The address was not found.");
    }

    cc_auth_context context;
    const int auth_status = authenticate_or_error(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *params[2] = { address_id, context.user_id };
    PGresult *result = cc_db_exec(
        &db,
        "DELETE FROM addresses WHERE id = $1::uuid AND user_id = $2::uuid",
        2,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "address delete", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    const int changed = strcmp(PQcmdTuples(result), "1") == 0;
    PQclear(result);
    cc_db_close(&db);

    if (!changed) {
        return cc_http_send_error(conn, 404, "ADDRESS_NOT_FOUND", "The address was not found.");
    }

    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}

static int parse_pagination(
    struct mg_connection *conn,
    int default_limit,
    int maximum_limit,
    int *page,
    int *limit
)
{
    char value[32];
    int found = cc_api_query_param(conn, "page", value, sizeof value);

    if (found < 0) {
        return -1;
    }

    *page = 1;

    if (found == 1) {
        long parsed = 0;

        if (cc_api_parse_long(value, 1, 1000000, &parsed) != 0) {
            return -1;
        }
        *page = (int)parsed;
    }

    found = cc_api_query_param(conn, "limit", value, sizeof value);

    if (found < 0) {
        return -1;
    }

    *limit = default_limit;

    if (found == 1) {
        long parsed = 0;

        if (cc_api_parse_long(value, 1, maximum_limit, &parsed) != 0) {
            return -1;
        }
        *limit = (int)parsed;
    }

    return 0;
}

static int handle_orders(struct mg_connection *conn, const cc_config *config)
{
    cc_auth_context context;
    const int auth_status = authenticate_or_error(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    int page = 1;
    int limit = 20;

    if (parse_pagination(conn, 20, 100, &page, &limit) != 0) {
        return send_validation_error(conn, "page and limit must be positive integers.");
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    char limit_text[16];
    char offset_text[32];
    (void)snprintf(limit_text, sizeof limit_text, "%d", limit);
    (void)snprintf(offset_text, sizeof offset_text, "%lld", (long long)(page - 1) * (long long)limit);

    const char *params[3] = { context.user_id, limit_text, offset_text };
    PGresult *result = cc_db_exec(
        &db,
        "SELECT o.id::text, o.order_number, o.status, o.payment_status, o.payment_provider, "
        "o.subtotal, o.discount, o.shipping_fee, o.total, o.currency, "
        "COALESCE(SUM(oi.quantity), 0)::bigint, COUNT(oi.id)::bigint, "
        "to_char(o.placed_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(o.created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM orders o LEFT JOIN order_items oi ON oi.order_id = o.id "
        "WHERE o.user_id = $1::uuid GROUP BY o.id "
        "ORDER BY o.created_at DESC LIMIT $2::int OFFSET $3::int",
        3,
        params
    );

    if (result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(result)) {
        const int sent = cc_api_send_db_error(conn, "order list", result, &db);
        PQclear(result);
        cc_db_close(&db);
        return sent;
    }

    json_object *orders = json_object_new_array();

    if (orders == NULL) {
        PQclear(result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list orders.");
    }

    for (int row = 0; row < PQntuples(result); ++row) {
        json_object *order = json_object_new_object();

        if (order == NULL) {
            continue;
        }

        cc_api_add_pg_string(order, "id", result, row, 0);
        cc_api_add_pg_string(order, "order_number", result, row, 1);
        cc_api_add_pg_string(order, "status", result, row, 2);
        cc_api_add_pg_string(order, "payment_status", result, row, 3);
        cc_api_add_pg_string(order, "payment_provider", result, row, 4);
        cc_api_add_pg_int64(order, "total", result, row, 8);
        cc_api_add_pg_string(order, "currency", result, row, 9);
        cc_api_add_pg_int64(order, "items_count", result, row, 10);
        cc_api_add_pg_string(order, "placed_at", result, row, 12);

        json_object_array_add(orders, order);
    }

    PQclear(result);
    cc_db_close(&db);

    json_object *root = json_object_new_object();

    if (root == NULL) {
        json_object_put(orders);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not list orders.");
    }

    json_object_object_add(root, "orders", orders);

    const char *body = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PLAIN);
    const int sent = cc_http_send_json(conn, 200, body);
    json_object_put(root);
    return sent;
}

static int handle_order(
    struct mg_connection *conn,
    const cc_config *config,
    const char *order_id
)
{
    if (!cc_validate_uuid(order_id)) {
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    cc_auth_context context;
    const int auth_status = authenticate_or_error(conn, config, &context);

    if (auth_status != 0) {
        return auth_status;
    }

    cc_db db;
    memset(&db, 0, sizeof db);

    if (cc_db_open(&db, config->database_url) != 0) {
        return send_db_unavailable(conn);
    }

    const char *order_params[2] = { order_id, context.user_id };
    PGresult *order_result = cc_db_exec(
        &db,
        "SELECT id::text, order_number, status, payment_status, payment_provider, "
        "subtotal, discount, shipping_fee, total, currency, customer_note, "
        "shipping_address::text, "
        "to_char(placed_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(cancelled_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(delivered_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'), "
        "to_char(updated_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM orders WHERE id = $1::uuid AND user_id = $2::uuid",
        2,
        order_params
    );

    if (order_result == NULL) {
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(order_result)) {
        const int sent = cc_api_send_db_error(conn, "order detail", order_result, &db);
        PQclear(order_result);
        cc_db_close(&db);
        return sent;
    }

    if (PQntuples(order_result) != 1) {
        PQclear(order_result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
    }

    json_object *order = json_object_new_object();

    if (order == NULL) {
        PQclear(order_result);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the order.");
    }

    cc_api_add_pg_string(order, "id", order_result, 0, 0);
    cc_api_add_pg_string(order, "order_number", order_result, 0, 1);
    cc_api_add_pg_string(order, "status", order_result, 0, 2);
    cc_api_add_pg_string(order, "payment_status", order_result, 0, 3);
    cc_api_add_pg_string(order, "payment_provider", order_result, 0, 4);
    cc_api_add_pg_int64(order, "subtotal", order_result, 0, 5);
    cc_api_add_pg_int64(order, "discount", order_result, 0, 6);
    cc_api_add_pg_int64(order, "shipping_fee", order_result, 0, 7);
    cc_api_add_pg_int64(order, "total", order_result, 0, 8);
    cc_api_add_pg_string(order, "currency", order_result, 0, 9);
    cc_api_add_pg_string(order, "customer_note", order_result, 0, 10);
    json_object_object_add(order, "shipping_address", cc_api_parse_jsonb(order_result, 0, 11));
    cc_api_add_pg_string(order, "placed_at", order_result, 0, 12);
    cc_api_add_pg_string(order, "cancelled_at", order_result, 0, 13);
    cc_api_add_pg_string(order, "delivered_at", order_result, 0, 14);
    cc_api_add_pg_string(order, "created_at", order_result, 0, 15);
    cc_api_add_pg_string(order, "updated_at", order_result, 0, 16);

    PQclear(order_result);

    const char *item_params[1] = { order_id };
    PGresult *item_result = cc_db_exec(
        &db,
        "SELECT id::text, variant_id::text, product_name, variant_name, sku, quantity, "
        "unit_price, line_total, batch_allocations::text, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM order_items WHERE order_id = $1::uuid ORDER BY created_at, id",
        1,
        item_params
    );

    if (item_result == NULL) {
        json_object_put(order);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(item_result)) {
        const int sent = cc_api_send_db_error(conn, "order items", item_result, &db);
        PQclear(item_result);
        json_object_put(order);
        cc_db_close(&db);
        return sent;
    }

    json_object *items = json_object_new_array();

    if (items == NULL) {
        PQclear(item_result);
        json_object_put(order);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the order.");
    }

    long long items_count = 0;

    for (int row = 0; row < PQntuples(item_result); ++row) {
        json_object *item = json_object_new_object();

        if (item == NULL) {
            continue;
        }

        if (!PQgetisnull(item_result, row, 5)) {
            items_count += strtoll(PQgetvalue(item_result, row, 5), NULL, 10);
        }

        cc_api_add_pg_string(item, "id", item_result, row, 0);
        cc_api_add_pg_string(item, "variant_id", item_result, row, 1);
        cc_api_add_pg_string(item, "product_name", item_result, row, 2);
        cc_api_add_pg_string(item, "variant_name", item_result, row, 3);
        cc_api_add_pg_string(item, "sku", item_result, row, 4);
        cc_api_add_pg_int64(item, "quantity", item_result, row, 5);
        cc_api_add_pg_int64(item, "unit_price", item_result, row, 6);
        cc_api_add_pg_int64(item, "line_total", item_result, row, 7);
        json_object_object_add(item, "batch_allocations", cc_api_parse_jsonb(item_result, row, 8));
        cc_api_add_pg_string(item, "created_at", item_result, row, 9);

        json_object_array_add(items, item);
    }

    PQclear(item_result);
    json_object_object_add(order, "items_count", json_object_new_int64(items_count));

    const char *history_params[1] = { order_id };
    PGresult *history_result = cc_db_exec(
        &db,
        "SELECT id::text, from_status, to_status, note, "
        "to_char(created_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') "
        "FROM order_status_history WHERE order_id = $1::uuid ORDER BY created_at, id",
        1,
        history_params
    );

    if (history_result == NULL) {
        json_object_put(items);
        json_object_put(order);
        cc_db_close(&db);
        return send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(history_result)) {
        const int sent = cc_api_send_db_error(conn, "order history", history_result, &db);
        PQclear(history_result);
        json_object_put(items);
        json_object_put(order);
        cc_db_close(&db);
        return sent;
    }

    json_object *history = json_object_new_array();

    if (history == NULL) {
        PQclear(history_result);
        json_object_put(items);
        json_object_put(order);
        cc_db_close(&db);
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Could not load the order.");
    }

    for (int row = 0; row < PQntuples(history_result); ++row) {
        json_object *event = json_object_new_object();

        if (event == NULL) {
            continue;
        }

        cc_api_add_pg_string(event, "id", history_result, row, 0);
        cc_api_add_pg_string(event, "from_status", history_result, row, 1);
        cc_api_add_pg_string(event, "to_status", history_result, row, 2);
        cc_api_add_pg_string(event, "note", history_result, row, 3);
        cc_api_add_pg_string(event, "created_at", history_result, row, 4);

        json_object_array_add(history, event);
    }

    PQclear(history_result);
    cc_db_close(&db);

    json_object_object_add(order, "items", items);
    json_object_object_add(order, "status_history", history);

    return send_json_with_key(conn, 200, "order", order);
}

int cc_account_handle(struct mg_connection *conn, void *cbdata)
{
    const cc_app *app = cbdata;

    if (app == NULL) {
        return cc_http_send_error(conn, 500, "INTERNAL_ERROR", "Configuration is unavailable.");
    }

    if (cc_http_is_method(conn, "OPTIONS")) {
        return cc_http_send_preflight(conn);
    }

    char suffix[160];

    if (cc_api_path_suffix(conn, "/api/v1/account", suffix, sizeof suffix) != 0) {
        return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
    }

    if (strcmp(suffix, "/profile") == 0) {
        if (!cc_http_is_method(conn, "PATCH")) {
            return cc_http_send_method_not_allowed(conn, "PATCH", "Use PATCH for this endpoint.");
        }
        return handle_profile(conn, &app->config);
    }

    if (strcmp(suffix, "/addresses") == 0) {
        if (cc_http_is_method(conn, "GET") || cc_http_is_method(conn, "HEAD")) {
            return handle_addresses(conn, &app->config);
        }
        if (cc_http_is_method(conn, "POST")) {
            return handle_create_address(conn, &app->config);
        }
        return cc_http_send_method_not_allowed(
            conn,
            "GET, HEAD, POST",
            "Use GET or POST for this endpoint."
        );
    }

    if (strncmp(suffix, "/addresses/", 11) == 0) {
        const char *raw_id = suffix + 11;

        if (raw_id[0] == '\0' || strchr(raw_id, '/') != NULL) {
            return cc_http_send_error(
                conn,
                404,
                "ADDRESS_NOT_FOUND",
                "The address was not found."
            );
        }

        char decoded[64];

        if (cc_api_decode_path(raw_id, decoded, sizeof decoded) != 0) {
            return cc_http_send_error(
                conn,
                404,
                "ADDRESS_NOT_FOUND",
                "The address was not found."
            );
        }

        if (cc_http_is_method(conn, "PATCH")) {
            return handle_update_address(conn, &app->config, decoded);
        }
        if (cc_http_is_method(conn, "DELETE")) {
            return handle_delete_address(conn, &app->config, decoded);
        }

        return cc_http_send_method_not_allowed(
            conn,
            "PATCH, DELETE",
            "Use PATCH or DELETE for this endpoint."
        );
    }

    if (strcmp(suffix, "/orders") == 0) {
        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        }
        return handle_orders(conn, &app->config);
    }

    if (strncmp(suffix, "/orders/", 8) == 0) {
        const char *raw_id = suffix + 8;

        if (raw_id[0] == '\0' || strchr(raw_id, '/') != NULL) {
            return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
        }

        char decoded[64];

        if (cc_api_decode_path(raw_id, decoded, sizeof decoded) != 0) {
            return cc_http_send_error(conn, 404, "ORDER_NOT_FOUND", "The order was not found.");
        }

        if (!cc_http_is_method(conn, "GET") && !cc_http_is_method(conn, "HEAD")) {
            return cc_http_send_method_not_allowed(conn, "GET", "Use GET for this endpoint.");
        }

        return handle_order(conn, &app->config, decoded);
    }

    return cc_http_send_error(conn, 404, "NOT_FOUND", "The requested endpoint does not exist.");
}
