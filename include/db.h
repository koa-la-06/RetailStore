#ifndef DB_H
#define DB_H
#include <mysql/mysql.h>

typedef struct { char host[128]; char name[128]; char user[128]; char password[128]; int session_minutes; char log_file[256]; } AppConfig;

int db_load_config(AppConfig *config);
MYSQL *db_connect(const AppConfig *config);
void db_close(MYSQL *conn);
#endif
