#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "db.h"

int db_load_config(AppConfig *c) {
    memset(c, 0, sizeof(*c));
    strcpy(c->host, "localhost"); strcpy(c->name, "retail_store");
    strcpy(c->user, "retail_user"); strcpy(c->password, "ChangeMe#123");
    c->session_minutes = 30; strcpy(c->log_file, "/var/log/retail/app.log");
    const char *path = getenv("RETAIL_CONFIG") ? getenv("RETAIL_CONFIG") : "/etc/retail/retail.conf";
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char line[512]; while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '='); if (!eq) continue; *eq++ = 0;
        char *nl = strchr(eq, '\n'); if (nl) *nl = 0;
        if (!strcmp(line,"db_host")) strncpy(c->host,eq,sizeof(c->host)-1);
        else if (!strcmp(line,"db_name")) strncpy(c->name,eq,sizeof(c->name)-1);
        else if (!strcmp(line,"db_user")) strncpy(c->user,eq,sizeof(c->user)-1);
        else if (!strcmp(line,"db_password")) strncpy(c->password,eq,sizeof(c->password)-1);
        else if (!strcmp(line,"session_minutes")) c->session_minutes=atoi(eq);
        else if (!strcmp(line,"log_file")) strncpy(c->log_file,eq,sizeof(c->log_file)-1);
    }
    fclose(f); return 1;
}
MYSQL *db_connect(const AppConfig *c) {
    MYSQL *m=mysql_init(NULL); if (!m) return NULL;
    if (!mysql_real_connect(m,c->host,c->user,c->password,c->name,0,NULL,0)) { fprintf(stderr,"DB error: %s\n",mysql_error(m)); mysql_close(m); return NULL; }
    mysql_set_character_set(m,"utf8mb4"); return m;
}
void db_close(MYSQL *c) { if(c) mysql_close(c); }
