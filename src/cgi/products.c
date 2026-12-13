#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "http.h"
#include "auth.h"

int main(void){
    AppConfig c; db_load_config(&c); MYSQL *m=db_connect(&c);
    User u; int logged=app_current_user(m,&c,&u);
    char *body=http_read_body(); Param *p=NULL; size_t n=0;
    http_parse_form(body,&p,&n); const char *qv=http_param(p,n,"q");

    http_headers(NULL); http_print_page_header("Products");
    printf("<div class='section-heading'><div><p class='eyebrow'>CURATED COLLECTION</p><h1>Shop Products</h1></div>");
    if(logged&&!strcmp(u.role,"admin")) printf("<a class='btn primary' href='/cgi-bin/product_add.cgi'>+ Add Product</a>");
    printf("</div><form class='search-bar' method='get'><input name='q' value='%s' placeholder='Search products'><button type='submit'>Search</button></form>",qv?http_html_escape(qv):"");

    MYSQL_STMT *s=mysql_stmt_init(m);
    const char *q=qv&&qv[0]?"SELECT product_id,name,description,price,stock_qty FROM products WHERE is_active=1 AND name LIKE CONCAT('%',?,'%') ORDER BY name":"SELECT product_id,name,description,price,stock_qty FROM products WHERE is_active=1 ORDER BY name";
    mysql_stmt_prepare(s,q,strlen(q)); MYSQL_BIND ib[1]; memset(ib,0,sizeof(ib));
    if(qv&&qv[0]){unsigned long lq=strlen(qv);ib[0].buffer_type=MYSQL_TYPE_STRING;ib[0].buffer=(void*)qv;ib[0].buffer_length=lq;mysql_stmt_bind_param(s,ib);}

    int id,stock; char name[121]={0},desc[1001]={0},price[20]={0};
    MYSQL_BIND ob[5]; memset(ob,0,sizeof(ob));
    ob[0].buffer_type=MYSQL_TYPE_LONG;ob[0].buffer=&id;
    ob[1].buffer_type=MYSQL_TYPE_STRING;ob[1].buffer=name;ob[1].buffer_length=120;
    ob[2].buffer_type=MYSQL_TYPE_STRING;ob[2].buffer=desc;ob[2].buffer_length=1000;
    ob[3].buffer_type=MYSQL_TYPE_STRING;ob[3].buffer=price;ob[3].buffer_length=19;
    ob[4].buffer_type=MYSQL_TYPE_LONG;ob[4].buffer=&stock;
    mysql_stmt_bind_result(s,ob);mysql_stmt_execute(s);mysql_stmt_store_result(s);

    printf("<div class='product-grid'>");
    while(mysql_stmt_fetch(s)==0){
        char *e1=http_html_escape(name),*e2=http_html_escape(desc);
        char letter=name[0]?name[0]:'P';
        printf("<article class='product-card'><div class='product-image'><span>%c</span></div><div class='product-body'><h3>%s</h3><p class='product-description'>%s</p><div class='product-meta'><strong class='price'>₹%s</strong>",letter,e1,e2,price);
        if(stock<=0) printf("<span class='stock-badge stock-out'>Out of stock</span>");
        else if(stock<=5) printf("<span class='stock-badge stock-low'>Low stock: %d</span>",stock);
        else printf("<span class='stock-badge stock-in'>In stock: %d</span>",stock);
        printf("</div>");
        if(logged&&!strcmp(u.role,"customer")){
            if(stock>0) printf("<form class='buy-form' method='post' action='/cgi-bin/order_place.cgi'><input type='hidden' name='product_id' value='%d'><label>Quantity</label><input name='quantity' type='number' min='1' max='%d' value='1'><button class='primary full' type='submit'>Buy / Add to order</button></form>",id,stock);
            else printf("<button class='primary full' disabled>Out of stock</button>");
        }else if(logged&&!strcmp(u.role,"admin")){
            printf("<div class='card-actions'><a class='btn secondary' href='/cgi-bin/product_edit.cgi?id=%d'>Edit</a><a class='btn danger' href='/cgi-bin/product_delete.cgi?id=%d'>Delete</a></div>",id,id);
        }else printf("<a class='btn primary full' href='/cgi-bin/login.cgi'>Login to buy</a>");
        printf("</div></article>"); free(e1);free(e2);
    }
    printf("</div>");
    mysql_stmt_close(s); http_print_page_footer(); http_free_params(p,n); free(body); db_close(m); return 0;
}
