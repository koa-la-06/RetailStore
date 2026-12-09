#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <crypt.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include "auth.h"
#include "http.h"

char *app_hash_password(const char *password){
    struct crypt_data d; memset(&d,0,sizeof(d));
    unsigned char seed[16]; int fd=open("/dev/urandom",O_RDONLY);
    if(fd<0) return NULL;
    ssize_t n=read(fd,seed,sizeof(seed)); close(fd);
    if(n!=(ssize_t)sizeof(seed))return NULL;
    char salt[40]; static const char alphabet[]="./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    snprintf(salt,sizeof(salt),"$6$rounds=10000$"); size_t pos=strlen(salt);
    for(int i=0;i<16;i++) salt[pos++]=alphabet[seed[i]&63];
    salt[pos]=0; char *r=crypt_r(password,salt,&d);
    return r?strdup(r):NULL;
}
int app_verify_password(const char *password,const char *hash){struct crypt_data d;memset(&d,0,sizeof(d));char *r=crypt_r(password,hash,&d);return r&&strcmp(r,hash)==0;}
static char created_session_token[65];
const char *app_session_token(void){return created_session_token[0]?created_session_token:NULL;}
int app_create_session(MYSQL *conn,int user_id,const AppConfig *config){
    unsigned char b[32]; int fd=open("/dev/urandom",O_RDONLY);if(fd<0)return 0;ssize_t n=read(fd,b,sizeof(b));close(fd);if(n!=(ssize_t)sizeof(b))return 0;static const char h[]="0123456789abcdef";for(int i=0;i<32;i++){created_session_token[i*2]=h[b[i]>>4];created_session_token[i*2+1]=h[b[i]&15];}created_session_token[64]=0;MYSQL_STMT *st=mysql_stmt_init(conn);const char *q="INSERT INTO sessions(session_id,user_id,expires_at) VALUES (?, ?, DATE_ADD(NOW(), INTERVAL ? MINUTE))";if(mysql_stmt_prepare(st,q,strlen(q))){mysql_stmt_close(st);return 0;}MYSQL_BIND bind[3];memset(bind,0,sizeof(bind));unsigned long tl=strlen(created_session_token);bind[0].buffer_type=MYSQL_TYPE_STRING;bind[0].buffer=created_session_token;bind[0].buffer_length=tl;bind[0].is_unsigned=0;bind[1].buffer_type=MYSQL_TYPE_LONG;bind[1].buffer=&user_id;bind[2].buffer_type=MYSQL_TYPE_LONG;bind[2].buffer=(void*)&config->session_minutes;if(mysql_stmt_bind_param(st,bind)||mysql_stmt_execute(st)){mysql_stmt_close(st);return 0;}mysql_stmt_close(st); return 1;}
int app_current_user(MYSQL *conn,const AppConfig *config,User *u){(void)config;const char *token=http_cookie("session");if(!token)return 0;MYSQL_STMT *st=mysql_stmt_init(conn);const char *q="SELECT u.user_id,u.username,u.role,u.full_name FROM sessions s JOIN users u ON u.user_id=s.user_id WHERE s.session_id=? AND s.expires_at>NOW() AND u.is_active=1";if(mysql_stmt_prepare(st,q,strlen(q))){mysql_stmt_close(st);return 0;}MYSQL_BIND in[1],out[4];memset(in,0,sizeof(in));memset(out,0,sizeof(out));unsigned long tl=strlen(token);in[0].buffer_type=MYSQL_TYPE_STRING;in[0].buffer=(void*)token;in[0].buffer_length=tl;unsigned long ll[4];memset(ll,0,sizeof(ll));out[0].buffer_type=MYSQL_TYPE_LONG;out[0].buffer=&u->user_id;out[1].buffer_type=MYSQL_TYPE_STRING;out[1].buffer=u->username;out[1].buffer_length=50;out[1].length=&ll[1];out[2].buffer_type=MYSQL_TYPE_STRING;out[2].buffer=u->role;out[2].buffer_length=15;out[2].length=&ll[2];out[3].buffer_type=MYSQL_TYPE_STRING;out[3].buffer=u->full_name;out[3].buffer_length=100;out[3].length=&ll[3];if(mysql_stmt_bind_param(st,in)||mysql_stmt_bind_result(st,out)||mysql_stmt_execute(st)||mysql_stmt_store_result(st)||mysql_stmt_fetch(st)!=0){mysql_stmt_close(st);return 0;}mysql_stmt_close(st);return 1;}
int app_require_role(MYSQL *conn,const AppConfig *config,const char *role,User *u){if(!app_current_user(conn,config,u)){http_headers("Status: 401 Unauthorized");http_print_page_header("Login required");printf("<h1>Login required</h1><p><a class='btn' href='/cgi-bin/login.cgi'>Login</a></p>");http_print_page_footer();return 0;}if(strcmp(u->role,role)){http_headers("Status: 403 Forbidden");http_print_page_header("Access denied");printf("<h1>Access denied</h1><p>You do not have permission to view this page.</p>");http_print_page_footer();return 0;}return 1;}
void app_delete_session(MYSQL *conn,const char *token){if(!token)return;MYSQL_STMT *st=mysql_stmt_init(conn);const char *q="DELETE FROM sessions WHERE session_id=?";if(!mysql_stmt_prepare(st,q,strlen(q))){MYSQL_BIND b[1];memset(b,0,sizeof(b));unsigned long n=strlen(token);b[0].buffer_type=MYSQL_TYPE_STRING;b[0].buffer=(void*)token;b[0].buffer_length=n;if(!mysql_stmt_bind_param(st,b))mysql_stmt_execute(st);}mysql_stmt_close(st);}
