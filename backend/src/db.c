#include "db.h"

#include "util/strings.h"

#include <libpq-fe.h>

#include <string.h>

cc_db_status cc_db_ping(const char *database_url)
{
    cc_db_status status = { .ok = 0, .detail = "" };

    if (database_url == NULL || database_url[0] == '\0') {
        (void)cc_strlcpy(status.detail, "DATABASE_URL is not configured", sizeof status.detail);
        return status;
    }

    PGconn *conn = PQconnectdb(database_url);

    if (conn == NULL) {
        (void)cc_strlcpy(status.detail, "out of memory while connecting", sizeof status.detail);
        return status;
    }

    if (PQstatus(conn) != CONNECTION_OK) {
        (void)cc_strlcpy(status.detail, PQerrorMessage(conn), sizeof status.detail);
        PQfinish(conn);
        return status;
    }

    PGresult *result = PQexec(conn, "SELECT 1");

    if (result == NULL || PQresultStatus(result) != PGRES_TUPLES_OK) {
        const char *message = result != NULL ? PQresultErrorMessage(result) : PQerrorMessage(conn);
        (void)cc_strlcpy(status.detail, message != NULL ? message : "database query failed", sizeof status.detail);
        if (result != NULL) {
            PQclear(result);
        }
        PQfinish(conn);
        return status;
    }

    PQclear(result);
    PQfinish(conn);

    status.ok = 1;
    (void)cc_strlcpy(status.detail, "up", sizeof status.detail);

    return status;
}

int cc_db_open(cc_db *db, const char *database_url)
{
    if (db == NULL) {
        return -1;
    }

    db->conn = NULL;

    if (database_url == NULL || database_url[0] == '\0') {
        return -1;
    }

    PGconn *conn = PQconnectdb(database_url);

    if (conn == NULL) {
        return -1;
    }

    if (PQstatus(conn) != CONNECTION_OK) {
        PQfinish(conn);
        return -1;
    }

    (void)PQsetClientEncoding(conn, "UTF8");

    PGresult *setup = PQexec(
        conn,
        "SET statement_timeout = 5000; SET TIME ZONE 'UTC'"
    );

    if (setup == NULL || PQresultStatus(setup) != PGRES_COMMAND_OK) {
        if (setup != NULL) {
            PQclear(setup);
        }
        PQfinish(conn);
        return -1;
    }

    PQclear(setup);

    db->conn = conn;
    return 0;
}

void cc_db_close(cc_db *db)
{
    if (db == NULL || db->conn == NULL) {
        return;
    }

    PQfinish(db->conn);
    db->conn = NULL;
}

PGresult *cc_db_exec(
    cc_db *db,
    const char *sql,
    int param_count,
    const char *const *param_values
)
{
    if (db == NULL || db->conn == NULL || sql == NULL || param_count < 0) {
        return NULL;
    }

    if (param_count > 0 && param_values == NULL) {
        return NULL;
    }

    return PQexecParams(
        db->conn,
        sql,
        param_count,
        NULL,
        param_values,
        NULL,
        NULL,
        0
    );
}

int cc_db_result_ok(const PGresult *result)
{
    if (result == NULL) {
        return 0;
    }

    const ExecStatusType status = PQresultStatus(result);
    return status == PGRES_TUPLES_OK || status == PGRES_COMMAND_OK;
}

const char *cc_db_sqlstate(const PGresult *result)
{
    if (result == NULL) {
        return NULL;
    }

    return PQresultErrorField(result, PG_DIAG_SQLSTATE);
}

const char *cc_db_constraint(const PGresult *result)
{
    if (result == NULL) {
        return NULL;
    }

    return PQresultErrorField(result, PG_DIAG_CONSTRAINT_NAME);
}

const char *cc_db_error(const cc_db *db)
{
    if (db == NULL || db->conn == NULL) {
        return "no database connection";
    }

    return PQerrorMessage(db->conn);
}

const char *cc_db_result_error(const PGresult *result)
{
    if (result == NULL) {
        return "database result unavailable";
    }

    const char *message = PQresultErrorMessage(result);
    return message != NULL ? message : "database result error";
}
