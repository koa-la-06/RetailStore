#ifndef AUTH_H
#define AUTH_H
#include <mysql/mysql.h>
#include "db.h"

typedef struct { int user_id; char username[51]; char role[16]; char full_name[101]; } User;

char *app_hash_password(const char *password);
int app_verify_password(const char *password, const char *hash);
int app_create_session(MYSQL *conn, int user_id, const AppConfig *config);
const char *app_session_token(void);
int app_current_user(MYSQL *conn, const AppConfig *config, User *user);
int app_require_role(MYSQL *conn, const AppConfig *config, const char *role, User *user);
void app_delete_session(MYSQL *conn, const char *token);
#endif
