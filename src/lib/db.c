#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
#include "db.h"

static char *db_trim(char *text) {
    while (isspace((unsigned char)*text)) text++;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) end--;
    *end = '\0';

    if (end - text >= 2 && ((*text == '"' && end[-1] == '"') ||
                            (*text == '\'' && end[-1] == '\''))) {
        text++;
        end[-1] = '\0';
    }
    return text;
}

static void db_copy(char *dest, size_t dest_size, const char *source) {
    if (dest_size == 0) return;
    snprintf(dest, dest_size, "%s", source);
}

int db_load_config(AppConfig *c) {
    memset(c, 0, sizeof(*c));

    const char *path = "/etc/retail/retail.conf";
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "DB config open failed: path=%s: %s\n", path, strerror(errno));
        return 0;
    }

    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;

        *eq++ = '\0';
        char *key = db_trim(line);
        char *value = db_trim(eq);

        if (!strcmp(key, "db_host")) db_copy(c->host, sizeof(c->host), value);
        else if (!strcmp(key, "db_name")) db_copy(c->name, sizeof(c->name), value);
        else if (!strcmp(key, "db_user")) db_copy(c->user, sizeof(c->user), value);
        else if (!strcmp(key, "db_password")) db_copy(c->password, sizeof(c->password), value);
        else if (!strcmp(key, "session_minutes")) c->session_minutes = atoi(value);
        else if (!strcmp(key, "log_file")) db_copy(c->log_file, sizeof(c->log_file), value);
    }
    fclose(f);

    if (!c->session_minutes) c->session_minutes = 30;
    if (!c->log_file[0]) db_copy(c->log_file, sizeof(c->log_file), "/var/log/retail/app.log");

    if (!c->host[0] || !c->name[0] || !c->user[0] || !c->password[0]) {
        fprintf(stderr, "DB config incomplete: path=%s: db_host, db_name, db_user, and db_password must be set\n", path);
        return 0;
    }
    return 1;
}

MYSQL *db_connect(const AppConfig *c) {
    MYSQL *m=mysql_init(NULL);
    if (!m) return NULL;
    if (!mysql_real_connect(m,c->host,c->user,c->password,c->name,0,NULL,0)) {
        fprintf(stderr,"DB connect failed: db_user=%s db_host=%s db_name=%s: %s\n",
                c->user, c->host, c->name, mysql_error(m));
        mysql_close(m);
        return NULL;
    }
    mysql_set_character_set(m,"utf8mb4");
    return m;
}
void db_close(MYSQL *c) { if(c) mysql_close(c); }
