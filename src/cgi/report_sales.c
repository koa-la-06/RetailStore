#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "http.h"
#include "auth.h"

int main(void){
    AppConfig c; db_load_config(&c);
    MYSQL *m=db_connect(&c); User u;
    if(!app_require_role(m,&c,"admin",&u)){db_close(m);return 0;}

    char revenue[32]={"0.00"}; int total_orders=0, low_stock=0;
    MYSQL_STMT *s=mysql_stmt_init(m);
    const char *q="SELECT COALESCE(SUM(amount),0) FROM payments WHERE status='SUCCESS'";
    mysql_stmt_prepare(s,q,strlen(q)); MYSQL_BIND out[1]; memset(out,0,sizeof(out));
    out[0].buffer_type=MYSQL_TYPE_STRING;out[0].buffer=revenue;out[0].buffer_length=31;
    mysql_stmt_bind_result(s,out);mysql_stmt_execute(s);mysql_stmt_store_result(s);mysql_stmt_fetch(s);mysql_stmt_close(s);

    MYSQL_RES *res;
    if(!mysql_query(m,"SELECT COUNT(*) FROM orders")&&(res=mysql_store_result(m))){MYSQL_ROW row=mysql_fetch_row(res);if(row)total_orders=atoi(row[0]);mysql_free_result(res);}
    if(!mysql_query(m,"SELECT COUNT(*) FROM products WHERE is_active=1 AND stock_qty<=5")&&(res=mysql_store_result(m))){MYSQL_ROW row=mysql_fetch_row(res);if(row)low_stock=atoi(row[0]);mysql_free_result(res);}

    http_headers(NULL); http_print_page_header("Sales Report");
    printf("<div class='section-heading'><div><p class='eyebrow'>BUSINESS OVERVIEW</p><h1>Sales Report</h1></div></div>");
    char *er=http_html_escape(revenue);
    printf("<div class='stat-grid'><article class='stat-card'><p>Total Revenue</p><strong>₹%s</strong></article><article class='stat-card'><p>Total Orders</p><strong>%d</strong></article><article class='stat-card'><p>Low Stock Items</p><strong>%d</strong></article></div>",er,total_orders,low_stock);free(er);

    printf("<section class='report-section'><h2>Orders by status</h2><div class='table-wrap'><table><thead><tr><th>Status</th><th>Orders</th></tr></thead><tbody>");
    if(!mysql_query(m,"SELECT status,COUNT(*) FROM orders GROUP BY status ORDER BY status")&&(res=mysql_store_result(m))){MYSQL_ROW row;while((row=mysql_fetch_row(res))){char *status=http_html_escape(row[0]);printf("<tr><td><span class='status-pill status-%s'>%s</span></td><td>%s</td></tr>",row[0],status,row[1]);free(status);}mysql_free_result(res);}
    printf("</tbody></table></div></section>");

    printf("<section class='report-section'><h2>Top Selling Products</h2><div class='table-wrap'><table><thead><tr><th>Product</th><th>Quantity sold</th><th>Revenue</th></tr></thead><tbody>");
    const char *top="SELECT p.name,COALESCE(SUM(oi.quantity),0),COALESCE(SUM(oi.quantity*oi.unit_price),0) FROM order_items oi JOIN products p ON p.product_id=oi.product_id JOIN orders o ON o.order_id=oi.order_id WHERE o.status IN ('PAID','SHIPPED','DELIVERED') GROUP BY p.product_id,p.name ORDER BY SUM(oi.quantity) DESC LIMIT 10";
    if(!mysql_query(m,top)&&(res=mysql_store_result(m))){MYSQL_ROW row;while((row=mysql_fetch_row(res))){char *name=http_html_escape(row[0]);char amount[32]={0};snprintf(amount,sizeof(amount),"%.2f",atof(row[2]));printf("<tr><td>%s</td><td>%s</td><td>₹%s</td></tr>",name,row[1],amount);free(name);}mysql_free_result(res);}
    printf("</tbody></table></div></section>");

    http_print_page_footer(); db_close(m); return 0;
}
