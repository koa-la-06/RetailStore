#include <stdio.h>
#include <stdlib.h>
#include "db.h"
#include "http.h"
#include "auth.h"
int main(void){AppConfig c;db_load_config(&c);MYSQL *m=db_connect(&c);User u;if(!app_require_role(m,&c,"admin",&u)){db_close(m);return 0;}http_headers(NULL);http_print_page_header("Inventory Report");printf("<h1>Inventory Report</h1><table><tr><th>Product</th><th>Stock</th><th>Price</th><th>Low stock</th></tr>");if(!mysql_query(m,"SELECT name,stock_qty,price FROM products WHERE is_active=1 ORDER BY stock_qty ASC, name") ){MYSQL_RES *res=mysql_store_result(m);if(res){MYSQL_ROW row;while((row=mysql_fetch_row(res)))printf("<tr><td>%s</td><td>%s</td><td>₹%s</td><td>%s</td></tr>",row[0],row[1],row[2],atoi(row[1])<5?"YES":"");mysql_free_result(res);}}printf("</table>");http_print_page_footer();db_close(m);return 0;}
