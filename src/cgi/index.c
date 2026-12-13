#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "http.h"
#include "auth.h"

int main(void){
    AppConfig c; db_load_config(&c); MYSQL *m=db_connect(&c); User u;
    int logged=app_current_user(m,&c,&u);
    http_headers(NULL); http_print_page_header("Retail Store");

    if(logged){char *eu=http_html_escape(u.full_name[0]?u.full_name:u.username);printf("<section class='welcome'><p>Welcome back, <strong>%s</strong></p></section>",eu);free(eu);} 
    printf("<section class='hero'><div><p class='eyebrow'>THE MODERN MARKETPLACE</p><h1>Everything you need,<br>one elegant store.</h1><p class='hero-copy'>Discover carefully selected essentials with fast, simple ordering.</p><a class='btn primary hero-btn' href='/cgi-bin/products.cgi'>Shop Now</a></div><div class='hero-art'><span>R</span></div></section>");

    printf("<section class='featured'><div class='section-heading'><div><p class='eyebrow'>FEATURED</p><h2>Popular Picks</h2></div><a class='text-link' href='/cgi-bin/products.cgi'>View all products →</a></div><div class='product-grid featured-grid'>");
    if(m&&!mysql_query(m,"SELECT product_id,name,description,price,stock_qty FROM products WHERE is_active=1 ORDER BY product_id DESC LIMIT 4")){
        MYSQL_RES *res=mysql_store_result(m); if(res){MYSQL_ROW row;while((row=mysql_fetch_row(res))){char *name=http_html_escape(row[1]);char *desc=http_html_escape(row[2]);char letter=row[1][0]?row[1][0]: 'P';int stock=atoi(row[4]);printf("<article class='product-card'><div class='product-image'><span>%c</span></div><div class='product-body'><h3>%s</h3><p class='product-description'>%s</p><div class='product-meta'><strong class='price'>₹%.2f</strong>",letter,name,desc,atof(row[3]));if(stock<=0)printf("<span class='stock-badge stock-out'>Out of stock</span>");else if(stock<=5)printf("<span class='stock-badge stock-low'>Low stock: %d</span>",stock);else printf("<span class='stock-badge stock-in'>In stock</span>");printf("</div></div></article>");free(name);free(desc);}mysql_free_result(res);} 
    }
    printf("</div></section>"); http_print_page_footer(); db_close(m); return 0;
}
