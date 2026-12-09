#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "http.h"
#include "auth.h"
int main(void){AppConfig c;db_load_config(&c);MYSQL *m=db_connect(&c);User u;if(!app_require_role(m,&c,"admin",&u)){db_close(m);return 0;}char *body=http_read_body();Param *p=NULL;size_t n=0;http_parse_form(body,&p,&n);int id=atoi(http_param(p,n,"id"));if(!id){const char *qs=getenv("QUERY_STRING");if(qs)sscanf(qs,"id=%d",&id);}if(id){MYSQL_STMT *s=mysql_stmt_init(m);const char *q="UPDATE products SET is_active=0 WHERE product_id=?";mysql_stmt_prepare(s,q,strlen(q));MYSQL_BIND b[1];memset(b,0,sizeof(b));b[0].buffer_type=MYSQL_TYPE_LONG;b[0].buffer=&id;mysql_stmt_bind_param(s,b);mysql_stmt_execute(s);mysql_stmt_close(s);}http_headers("Location: /cgi-bin/products.cgi");db_close(m);free(body);http_free_params(p,n);return 0;}
