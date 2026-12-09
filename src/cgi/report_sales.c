#include <stdio.h>
#include <stdlib.h>
#include "db.h"
#include "http.h"
#include "auth.h"

int main(void){
    AppConfig c; db_load_config(&c);
    MYSQL *m=db_connect(&c); User u;
    if(!app_require_role(m,&c,"admin",&u)){db_close(m);return 0;}
    http_headers(NULL); http_print_page_header("Sales Report");
    printf("<h1>Sales Report</h1>");
    if(!mysql_query(m,"SELECT COUNT(*),COALESCE(SUM(total_amount),0) FROM orders WHERE status IN ('PAID','SHIPPED','DELIVERED')")){
        MYSQL_RES *res=mysql_store_result(m);
        if(res){MYSQL_ROW row=mysql_fetch_row(res); if(row) printf("<div class='grid'><article class='card'><h3>Paid orders</h3><p>%s</p></article><article class='card'><h3>Revenue</h3><p>₹%s</p></article></div>",row[0],row[1]);mysql_free_result(res);} 
    }
    printf("<h2>Orders by status</h2><table><tr><th>Status</th><th>Count</th></tr>");
    if(!mysql_query(m,"SELECT status,COUNT(*) FROM orders GROUP BY status")){
        MYSQL_RES *res=mysql_store_result(m);
        if(res){MYSQL_ROW row; while((row=mysql_fetch_row(res))) printf("<tr><td>%s</td><td>%s</td></tr>",row[0],row[1]);mysql_free_result(res);} 
    }
    printf("</table>"); http_print_page_footer(); db_close(m); return 0;
}
