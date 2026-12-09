#include <stdio.h>
#include <stdlib.h>
#include <mysql/mysql.h>
#include "db.h"
#include "http.h"

int main(void) {
    http_headers(NULL);
    printf("<!doctype html><html><head><meta charset='utf-8'><title>Database Test</title></head><body>");

    AppConfig config;
    if (!db_load_config(&config)) {
        printf("<p>Database connection FAILED (see Apache error.log).</p>");
    } else {
        MYSQL *connection = db_connect(&config);
        if (!connection) {
            printf("<p>Database connection FAILED (see Apache error.log).</p>");
        } else {
            MYSQL_RES *result = NULL;
            const char *count = "unknown";
            if (mysql_query(connection, "SELECT COUNT(*) FROM products") == 0) {
                result = mysql_store_result(connection);
                if (result) {
                    MYSQL_ROW row = mysql_fetch_row(result);
                    if (row && row[0]) count = row[0];
                }
            }
            printf("<p>Database OK. Products in store: %s</p>", count);
            if (result) mysql_free_result(result);
            db_close(connection);
        }
    }

    printf("</body></html>");
    return 0;
}
