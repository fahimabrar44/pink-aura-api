#ifndef CROSSCART_DB_H
#define CROSSCART_DB_H

#include <libpq-fe.h>

#include <stddef.h>

typedef struct cc_db_status {
    int ok;
    char detail[256];
} cc_db_status;

/* A per-request libpq connection. */
typedef struct cc_db {
    PGconn *conn;
} cc_db;

/*
 * Open a short-lived libpq connection and run SELECT 1.
 * Never returns a connection handle; safe for readiness checks.
 */
cc_db_status cc_db_ping(const char *database_url);

/* Connect using a libpq connection string. Returns 0 on success. */
int cc_db_open(cc_db *db, const char *database_url);

/* Close the connection (safe for a zeroed struct, idempotent). */
void cc_db_close(cc_db *db);

/*
 * Run a parameterized statement. All values are passed in text format.
 * Returns a PGresult owned by the caller (PQclear), or NULL when libpq could
 * not allocate/execute the command. Never interpolates values into SQL.
 */
PGresult *cc_db_exec(
    cc_db *db,
    const char *sql,
    int param_count,
    const char *const *param_values
);

/* True for PGRES_TUPLES_OK and PGRES_COMMAND_OK. */
int cc_db_result_ok(const PGresult *result);

/* SQLSTATE for a failed result, or NULL. */
const char *cc_db_sqlstate(const PGresult *result);

/* Constraint name for a constraint violation, or NULL. */
const char *cc_db_constraint(const PGresult *result);

/* Last connection-level error message. Do not return it to clients. */
const char *cc_db_error(const cc_db *db);

/* Result-level error message. Do not return it to clients. */
const char *cc_db_result_error(const PGresult *result);

#endif /* CROSSCART_DB_H */
