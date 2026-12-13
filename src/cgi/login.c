#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "http.h"
#include "auth.h"

int main(void){
    AppConfig c; db_load_config(&c);
    MYSQL *m=db_connect(&c);
    char *body=http_read_body(); Param *p=NULL; size_t n=0;
    http_parse_form(body,&p,&n);
    int post=getenv("REQUEST_METHOD")&&strcmp(getenv("REQUEST_METHOD"),"POST")==0;

    if(post){
        char *u=http_param(p,n,"username"),*pw=http_param(p,n,"password");
        char hash[256]={0},role[16]={0}; int uid=0,isactive=0;
        MYSQL_STMT *s=mysql_stmt_init(m);
        const char *q="SELECT user_id,password_hash,is_active,role FROM users WHERE username=?";
        mysql_stmt_prepare(s,q,strlen(q));
        MYSQL_BIND ib[1],ob[4]; memset(ib,0,sizeof(ib)); memset(ob,0,sizeof(ob));
        unsigned long lu=strlen(u); ib[0].buffer_type=MYSQL_TYPE_STRING;ib[0].buffer=u;ib[0].buffer_length=lu;
        ob[0].buffer_type=MYSQL_TYPE_LONG;ob[0].buffer=&uid;
        ob[1].buffer_type=MYSQL_TYPE_STRING;ob[1].buffer=hash;ob[1].buffer_length=255;
        ob[2].buffer_type=MYSQL_TYPE_TINY;ob[2].buffer=&isactive;
        ob[3].buffer_type=MYSQL_TYPE_STRING;ob[3].buffer=role;ob[3].buffer_length=15;
        mysql_stmt_bind_param(s,ib); mysql_stmt_bind_result(s,ob);
        mysql_stmt_execute(s); mysql_stmt_store_result(s);
        int found=mysql_stmt_fetch(s)==0; mysql_stmt_close(s);

        if(found&&isactive&&app_verify_password(pw,hash)&&app_create_session(m,uid,&c)){
            char extra[360];
            snprintf(extra,sizeof(extra),"Status: 302 Found\r\nSet-Cookie: session=%s; Path=/; HttpOnly; SameSite=Strict\r\nLocation: /cgi-bin/products.cgi",app_session_token());
            http_headers(extra); db_close(m); free(body); http_free_params(p,n); return 0;
        }

        http_headers(NULL); http_print_page_header("Login");
        printf("<div class='form-card'><h1>Welcome back</h1><div class='alert alert-error'>Invalid username or password, or account disabled.</div><form method='post'><label>Username</label><input name='username' required><label>Password</label><input name='password' type='password' required><button class='primary full' type='submit'>Sign in</button></form><p class='form-link'><a href='/cgi-bin/register.cgi'>Create account</a></p></div>");
    }else{
        http_headers(NULL); http_print_page_header("Login");
        printf("<div class='form-card'><h1>Welcome back</h1><form method='post'><label>Username</label><input name='username' required><label>Password</label><input name='password' type='password' required><button class='primary full' type='submit'>Sign in</button></form><p class='form-link'><a href='/cgi-bin/register.cgi'>Create account</a></p></div>");
    }
    http_print_page_footer(); http_free_params(p,n); free(body); db_close(m); return 0;
}
