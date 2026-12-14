#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "http.h"
#include "auth.h"
#include "log.h"

int main(void){
    AppConfig c; db_load_config(&c);
    MYSQL *m=db_connect(&c); User u;
    if(!app_require_role(m,&c,"customer",&u)){db_close(m); return 0;}

    char *body=http_read_body(); Param *p=NULL; size_t n=0;
    http_parse_form(body,&p,&n);
    if(!n){
        const char *qs=getenv("QUERY_STRING");
        if(qs && qs[0]) http_parse_form(qs,&p,&n);
    }
    int oid=atoi(http_param(p,n,"order_id"));

    http_headers(NULL); http_print_page_header("Cancel Order");
    if(oid<=0){
        printf("<h1>Cancel order</h1><p class='error'>Invalid order.</p>");
    }else{
        MYSQL_STMT *check=mysql_stmt_init(m);
        const char *cq="SELECT status FROM orders WHERE order_id=? AND user_id=? FOR UPDATE";
        mysql_stmt_prepare(check,cq,strlen(cq));
        MYSQL_BIND ib[2],ob[1]; memset(ib,0,sizeof(ib)); memset(ob,0,sizeof(ob));
        ib[0].buffer_type=MYSQL_TYPE_LONG; ib[0].buffer=&oid;
        ib[1].buffer_type=MYSQL_TYPE_LONG; ib[1].buffer=&u.user_id;
        char status[16]={0}; ob[0].buffer_type=MYSQL_TYPE_STRING; ob[0].buffer=status; ob[0].buffer_length=15;
        mysql_stmt_bind_param(check,ib); mysql_stmt_bind_result(check,ob);

        int can_cancel=0;
        if(!mysql_stmt_execute(check) && mysql_stmt_store_result(check)==0 && mysql_stmt_fetch(check)==0){
            can_cancel=!strcmp(status,"PLACED") || !strcmp(status,"PAID");
        }
        mysql_stmt_close(check);

        if(!can_cancel){
            printf("<h1>Unable to cancel</h1><p class='error'>Only PLACED or PAID orders can be cancelled.</p>");
        }else if(mysql_query(m,"START TRANSACTION")!=0){
            printf("<h1>Cancellation failed</h1><p class='error'>The order could not be cancelled. Please try again.</p>");
        }else{
            MYSQL_STMT *items=mysql_stmt_init(m);
            const char *iq="SELECT oi.product_id,oi.quantity FROM order_items oi JOIN orders o ON o.order_id=oi.order_id WHERE oi.order_id=? AND o.user_id=? FOR UPDATE";
            mysql_stmt_prepare(items,iq,strlen(iq));
            MYSQL_BIND iib[2],iob[2]; memset(iib,0,sizeof(iib)); memset(iob,0,sizeof(iob));
            iib[0].buffer_type=MYSQL_TYPE_LONG; iib[0].buffer=&oid;
            iib[1].buffer_type=MYSQL_TYPE_LONG; iib[1].buffer=&u.user_id;
            int pid,qty; iob[0].buffer_type=MYSQL_TYPE_LONG; iob[0].buffer=&pid;
            iob[1].buffer_type=MYSQL_TYPE_LONG; iob[1].buffer=&qty;
            mysql_stmt_bind_param(items,iib); mysql_stmt_bind_result(items,iob);
            int ok=!mysql_stmt_execute(items) && !mysql_stmt_store_result(items);

            if(ok){
                while(mysql_stmt_fetch(items)==0){
                    MYSQL_STMT *stock=mysql_stmt_init(m);
                    const char *sq="UPDATE products SET stock_qty=stock_qty+? WHERE product_id=?";
                    mysql_stmt_prepare(stock,sq,strlen(sq));
                    MYSQL_BIND sb[2]; memset(sb,0,sizeof(sb));
                    sb[0].buffer_type=MYSQL_TYPE_LONG; sb[0].buffer=&qty;
                    sb[1].buffer_type=MYSQL_TYPE_LONG; sb[1].buffer=&pid;
                    mysql_stmt_bind_param(stock,sb);
                    if(mysql_stmt_execute(stock)) ok=0;
                    mysql_stmt_close(stock);
                }
            }
            mysql_stmt_close(items);

            if(ok){
                MYSQL_STMT *up=mysql_stmt_init(m);
                const char *uq="UPDATE orders SET status='CANCELLED' WHERE order_id=? AND user_id=? AND status IN ('PLACED','PAID')";
                mysql_stmt_prepare(up,uq,strlen(uq));
                MYSQL_BIND ub[2]; memset(ub,0,sizeof(ub));
                ub[0].buffer_type=MYSQL_TYPE_LONG; ub[0].buffer=&oid;
                ub[1].buffer_type=MYSQL_TYPE_LONG; ub[1].buffer=&u.user_id;
                mysql_stmt_bind_param(up,ub);
                ok=!mysql_stmt_execute(up) && mysql_stmt_affected_rows(up)==1;
                mysql_stmt_close(up);
            }

            if(ok){
                MYSQL_STMT *pay=mysql_stmt_init(m);
                const char *pq="UPDATE payments SET status='FAILED' WHERE order_id=? AND status='SUCCESS'";
                mysql_stmt_prepare(pay,pq,strlen(pq));
                MYSQL_BIND pb[1]; memset(pb,0,sizeof(pb));
                pb[0].buffer_type=MYSQL_TYPE_LONG; pb[0].buffer=&oid;
                mysql_stmt_bind_param(pay,pb);
                mysql_stmt_execute(pay); mysql_stmt_close(pay);
                mysql_query(m,"COMMIT");
                app_log(c.log_file,"customer cancelled order: order=%d user=%d",oid,u.user_id);
                printf("<h1>Order cancelled</h1><p class='success'>Order #%d has been cancelled and its stock has been restored.</p>",oid);
            }else{
                mysql_query(m,"ROLLBACK");
                printf("<h1>Cancellation failed</h1><p class='error'>The order could not be cancelled. Please try again.</p>");
            }
        }
    }
    printf("<p><a class='btn' href='/cgi-bin/order_track.cgi'>Back to my orders</a></p>");
    http_print_page_footer(); http_free_params(p,n); free(body); db_close(m); return 0;
}
