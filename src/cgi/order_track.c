#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "http.h"
#include "auth.h"

int main(void){
    AppConfig c; db_load_config(&c);
    MYSQL *m=db_connect(&c); User u;
    if(!app_current_user(m,&c,&u)){
        http_headers("Status: 302 Found\r\nLocation: /cgi-bin/login.cgi");
        db_close(m); return 0;
    }

    char *body=http_read_body(); Param *p=NULL; size_t n=0;
    const char *qs=getenv("QUERY_STRING");
    if(qs && qs[0]) http_parse_form(qs,&p,&n); else http_parse_form(body,&p,&n);
    int requested=atoi(http_param(p,n,"order_id"));

    http_headers(NULL); http_print_page_header("Orders");
    if(requested>0){
        MYSQL_STMT *s=mysql_stmt_init(m);
        const char *q;
        MYSQL_BIND ib[2]; memset(ib,0,sizeof(ib));
        if(!strcmp(u.role,"admin"))
            q="SELECT o.order_id,u.full_name,o.status,o.total_amount,o.created_at FROM orders o JOIN users u ON u.user_id=o.user_id WHERE o.order_id=?";
        else
            q="SELECT o.order_id,u.full_name,o.status,o.total_amount,o.created_at FROM orders o JOIN users u ON u.user_id=o.user_id WHERE o.order_id=? AND o.user_id=?";
        mysql_stmt_prepare(s,q,strlen(q));
        ib[0].buffer_type=MYSQL_TYPE_LONG; ib[0].buffer=&requested;
        if(strcmp(u.role,"admin")){ib[1].buffer_type=MYSQL_TYPE_LONG;ib[1].buffer=&u.user_id;}
        mysql_stmt_bind_param(s,ib);

        int oid; char customer[101]={0},status[16]={0},total[20]={0},created[30]={0};
        MYSQL_BIND ob[5]; memset(ob,0,sizeof(ob));
        ob[0].buffer_type=MYSQL_TYPE_LONG;ob[0].buffer=&oid;
        ob[1].buffer_type=MYSQL_TYPE_STRING;ob[1].buffer=customer;ob[1].buffer_length=100;
        ob[2].buffer_type=MYSQL_TYPE_STRING;ob[2].buffer=status;ob[2].buffer_length=15;
        ob[3].buffer_type=MYSQL_TYPE_STRING;ob[3].buffer=total;ob[3].buffer_length=19;
        ob[4].buffer_type=MYSQL_TYPE_STRING;ob[4].buffer=created;ob[4].buffer_length=29;
        mysql_stmt_bind_result(s,ob); mysql_stmt_execute(s); mysql_stmt_store_result(s);
        if(mysql_stmt_fetch(s)==0){
            char *ec=http_html_escape(customer),*es=http_html_escape(status),*et=http_html_escape(total),*ecr=http_html_escape(created);
            printf("<h1>Order #%d</h1><p><strong>Customer:</strong> %s</p><p><strong>Status:</strong> %s</p><p><strong>Total:</strong> ₹%s</p><p><strong>Created:</strong> %s</p>",oid,ec,es,et,ecr);
            if(!strcmp(u.role,"admin")) printf("<p><a class='btn' href='/cgi-bin/order_update.cgi?order_id=%d'>Update status</a></p>",oid);
            else if(!strcmp(status,"PLACED") || !strcmp(status,"PAID")) printf("<form method='post' action='/cgi-bin/order_cancel.cgi' onsubmit='return confirm(\"Cancel this order?\")'><input type='hidden' name='order_id' value='%d'><button type='submit' class='btn secondary'>Cancel order</button></form>",oid);
            free(ec);free(es);free(et);free(ecr);
        }else{
            printf("<h1>Order not found</h1><p>The order does not exist or is not available to this account.</p>");
        }
        mysql_stmt_close(s);
    }else{
        MYSQL_STMT *s=mysql_stmt_init(m); MYSQL_BIND ib[1]; memset(ib,0,sizeof(ib));
        const char *q;
        if(!strcmp(u.role,"admin")){
            q="SELECT o.order_id,u.full_name,o.status,o.total_amount,o.created_at FROM orders o JOIN users u ON u.user_id=o.user_id ORDER BY o.order_id DESC";
            mysql_stmt_prepare(s,q,strlen(q));
        }else{
            q="SELECT o.order_id,u.full_name,o.status,o.total_amount,o.created_at FROM orders o JOIN users u ON u.user_id=o.user_id WHERE o.user_id=? ORDER BY o.order_id DESC";
            mysql_stmt_prepare(s,q,strlen(q));
            ib[0].buffer_type=MYSQL_TYPE_LONG;ib[0].buffer=&u.user_id;mysql_stmt_bind_param(s,ib);
        }
        int oid; char customer[101]={0},status[16]={0},total[20]={0},created[30]={0};
        MYSQL_BIND ob[5]; memset(ob,0,sizeof(ob));
        ob[0].buffer_type=MYSQL_TYPE_LONG;ob[0].buffer=&oid;
        ob[1].buffer_type=MYSQL_TYPE_STRING;ob[1].buffer=customer;ob[1].buffer_length=100;
        ob[2].buffer_type=MYSQL_TYPE_STRING;ob[2].buffer=status;ob[2].buffer_length=15;
        ob[3].buffer_type=MYSQL_TYPE_STRING;ob[3].buffer=total;ob[3].buffer_length=19;
        ob[4].buffer_type=MYSQL_TYPE_STRING;ob[4].buffer=created;ob[4].buffer_length=29;
        mysql_stmt_bind_result(s,ob);mysql_stmt_execute(s);mysql_stmt_store_result(s);
        printf("<h1>%s</h1><table><tr><th>#</th><th>Customer</th><th>Status</th><th>Total</th><th>Created</th><th>Action</th></tr>",strcmp(u.role,"admin")==0?"Manage Orders":"My Orders");
        while(mysql_stmt_fetch(s)==0){
            char *ec=http_html_escape(customer),*es=http_html_escape(status),*et=http_html_escape(total),*ecr=http_html_escape(created);
            printf("<tr><td><a href='/cgi-bin/order_track.cgi?order_id=%d'>%d</a></td><td>%s</td><td>%s</td><td>₹%s</td><td>%s</td><td>",oid,oid,ec,es,et,ecr);
            if(!strcmp(u.role,"admin")) printf("<a href='/cgi-bin/order_update.cgi?order_id=%d'>Update</a>",oid);
            else if(!strcmp(status,"PLACED") || !strcmp(status,"PAID")) printf("<form method='post' action='/cgi-bin/order_cancel.cgi' style='display:inline' onsubmit='return confirm(\"Cancel this order?\")'><input type='hidden' name='order_id' value='%d'><button type='submit' class='btn secondary'>Cancel</button></form>",oid);
            printf("</td></tr>"); free(ec);free(es);free(et);free(ecr);
        }
        printf("</table>"); mysql_stmt_close(s);
    }
    http_print_page_footer(); http_free_params(p,n); free(body); db_close(m); return 0;
}
