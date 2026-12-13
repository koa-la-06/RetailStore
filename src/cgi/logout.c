#include <stdio.h>
#include <stdlib.h>
#include "db.h"
#include "http.h"
#include "auth.h"

int main(void){
    AppConfig c; db_load_config(&c);
    MYSQL *m=db_connect(&c);
    const char *token=http_cookie("session");
    app_delete_session(m,token);
    http_headers("Status: 302 Found\r\nSet-Cookie: session=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0\r\nLocation: /");
    db_close(m); return 0;
}
