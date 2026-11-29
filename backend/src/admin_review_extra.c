#include "admin_review_extra.h"

#include "admin_util.h"
#include "api_util.h"
#include "http.h"
#include "util/strings.h"
#include "validate.h"

#include <libpq-fe.h>

#include <string.h>

static int recalculate_product(cc_db *db, const char *product_id)
{
    const char *params[1] = { product_id };
    PGresult *result = cc_db_exec(
        db,
        "UPDATE products SET "
        "avg_rating = COALESCE(("
        " SELECT ROUND(AVG(r.rating)::numeric, 2) FROM reviews r "
        " WHERE r.product_id = $1::uuid AND r.status = 'approved'"
        "), 0), "
        "review_count = ("
        " SELECT count(*) FROM reviews r "
        " WHERE r.product_id = $1::uuid AND r.status = 'approved'"
        ") WHERE id = $1::uuid",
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

int cc_admin_review_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const char *suffix
)
{
    if (strncmp(suffix, "/reviews/", 9) != 0) {
        return -2;
    }

    const char *rest = suffix + 9;

    if (rest[0] == '\0' || strchr(rest, '/') != NULL) {
        return -2;
    }

    char review_id[64];

    if (cc_api_decode_path(rest, review_id, sizeof review_id) != 0
        || !cc_validate_uuid(review_id)) {
        return cc_http_send_error(conn, 404, "REVIEW_NOT_FOUND", "The review was not found.");
    }

    if (!cc_http_is_method(conn, "DELETE")) {
        return -2;
    }

    const char *params[1] = { review_id };
    PGresult *lookup = cc_db_exec(
        db,
        "SELECT product_id::text FROM reviews WHERE id = $1::uuid",
        1,
        params
    );

    if (lookup == NULL) {
        return cc_admin_send_db_unavailable(conn);
    }

    if (!cc_db_result_ok(lookup)) {
        const int sent = cc_api_send_db_error(conn, "admin review lookup", lookup, db);
        PQclear(lookup);
        return sent;
    }

    if (PQntuples(lookup) != 1) {
        PQclear(lookup);
        return cc_http_send_error(conn, 404, "REVIEW_NOT_FOUND", "The review was not found.");
    }

    char product_id[40];
    (void)cc_strlcpy(product_id, PQgetvalue(lookup, 0, 0), sizeof product_id);
    PQclear(lookup);

    if (cc_admin_transaction_begin(db) != 0) {
        return cc_admin_send_db_unavailable(conn);
    }

    PGresult *delete_result = cc_db_exec(
        db,
        "DELETE FROM reviews WHERE id = $1::uuid",
        1,
        params
    );

    if (delete_result == NULL || !cc_db_result_ok(delete_result)) {
        if (delete_result != NULL) {
            PQclear(delete_result);
        }
        cc_admin_transaction_rollback(db);
        return cc_admin_send_db_unavailable(conn);
    }

    PQclear(delete_result);

    if (recalculate_product(db, product_id) != 0) {
        cc_admin_transaction_rollback(db);
        return cc_admin_send_db_unavailable(conn);
    }

    if (cc_admin_transaction_commit(db) != 0) {
        cc_admin_transaction_rollback(db);
        return cc_admin_send_db_unavailable(conn);
    }

    return cc_http_send_empty_ex(conn, 204, NULL, 0);
}
