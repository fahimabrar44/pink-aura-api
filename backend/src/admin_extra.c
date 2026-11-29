#include "admin_extra.h"

#include "admin_catalog_extra.h"
#include "admin_category_extra.h"
#include "admin_content_extra.h"
#include "admin_customer_extra.h"
#include "admin_order_extra.h"
#include "admin_review_extra.h"

int cc_admin_extra_dispatch(
    struct mg_connection *conn,
    cc_db *db,
    const cc_config *config,
    const cc_auth_context *context,
    const char *role,
    const char *suffix
)
{
    int result = cc_admin_order_dispatch(conn, db, suffix);

    if (result != -2) {
        return result;
    }

    result = cc_admin_customer_dispatch(conn, db, config, context, role, suffix);

    if (result != -2) {
        return result;
    }

    result = cc_admin_catalog_dispatch(conn, db, context, role, suffix);

    if (result != -2) {
        return result;
    }

    result = cc_admin_category_dispatch(conn, db, context, suffix);

    if (result != -2) {
        return result;
    }

    result = cc_admin_content_dispatch(conn, db, context, suffix);

    if (result != -2) {
        return result;
    }

    return cc_admin_review_dispatch(conn, db, suffix);
}
