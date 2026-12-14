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
    if(!app_require_role(m,&c,"customer",&u)){db_close(m);return 0;}

    char *body=http_read_body(); Param *p=NULL; size_t n=0;
    const char *qs=getenv("QUERY_STRING");
    const char *request_method=getenv("REQUEST_METHOD");
    if(request_method && !strcmp(request_method,"POST")) http_parse_form(body,&p,&n);
    else if(qs && qs[0]) http_parse_form(qs,&p,&n);
    else http_parse_form(body,&p,&n);

    int oid=atoi(http_param(p,n,"order_id"));
    int payment_id=atoi(http_param(p,n,"payment_id"));
    char *method=http_param(p,n,"method");

    if(getenv("REQUEST_METHOD") && !strcmp(getenv("REQUEST_METHOD"),"POST")){
        oid=atoi(http_param(p,n,"order_id"));
        method=http_param(p,n,"method");
        if(oid>0 && (!strcmp(method,"CARD")||!strcmp(method,"UPI")||!strcmp(method,"COD"))){
            mysql_query(m,"START TRANSACTION");
            MYSQL_STMT *s=mysql_stmt_init(m);
            const char *q="SELECT status,total_amount FROM orders WHERE order_id=? AND user_id=? FOR UPDATE";
            mysql_stmt_prepare(s,q,strlen(q));
            MYSQL_BIND ib[2],ob[2]; memset(ib,0,sizeof(ib)); memset(ob,0,sizeof(ob));
            ib[0].buffer_type=MYSQL_TYPE_LONG;ib[0].buffer=&oid;
            ib[1].buffer_type=MYSQL_TYPE_LONG;ib[1].buffer=&u.user_id;
            char status[16]={0},amount[20]={0};
            ob[0].buffer_type=MYSQL_TYPE_STRING;ob[0].buffer=status;ob[0].buffer_length=15;
            ob[1].buffer_type=MYSQL_TYPE_STRING;ob[1].buffer=amount;ob[1].buffer_length=19;
            mysql_stmt_bind_param(s,ib);mysql_stmt_bind_result(s,ob);
            mysql_stmt_execute(s);mysql_stmt_store_result(s);
            int found=mysql_stmt_fetch(s)==0;
            mysql_stmt_close(s);

            if(!found){mysql_query(m,"ROLLBACK");
                http_headers(NULL);http_print_page_header("Order not found");
                printf("<h1>Order not found</h1><p>This order is not available to your account.</p><p><a class='btn' href='/cgi-bin/order_track.cgi'>View my orders</a></p>");
            }else if(!strcmp(status,"PAID")||!strcmp(status,"SHIPPED")||!strcmp(status,"DELIVERED")||!strcmp(status,"CANCELLED")){
                mysql_query(m,"ROLLBACK"); http_headers(NULL);http_print_page_header("Payment not available");
                char *es=http_html_escape(status);
                if(!strcmp(status,"CANCELLED")) printf("<h1>Payment unavailable</h1><p>This order is CANCELLED and cannot be paid.</p>");
                else printf("<h1>Payment already completed</h1><p>This order is %s. It cannot be charged again.</p>",es);
                printf("<p><a class='btn' href='/cgi-bin/order_track.cgi?order_id=%d'>View my order</a></p>",oid);free(es);
            }else if(strcmp(status,"PLACED")!=0){mysql_query(m,"ROLLBACK");
                http_headers(NULL);http_print_page_header("Payment Failed");
                printf("<h1>Payment Failed</h1><p>The order could not be paid in its current state.</p><p><a class='btn' href='/cgi-bin/payment.cgi?order_id=%d'>Retry payment</a></p>",oid);
            }else{
                MYSQL_STMT *ps=mysql_stmt_init(m);
                const char *pq="INSERT INTO payments(order_id,method,amount,status) VALUES(?, ?, ?, 'SUCCESS')";
                double paid=atof(amount); unsigned long ml=strlen(method);
                MYSQL_BIND pb[3];memset(pb,0,sizeof(pb));
                pb[0].buffer_type=MYSQL_TYPE_LONG;pb[0].buffer=&oid;
                pb[1].buffer_type=MYSQL_TYPE_STRING;pb[1].buffer=method;pb[1].buffer_length=ml;
                pb[2].buffer_type=MYSQL_TYPE_DOUBLE;pb[2].buffer=&paid;
                int payment_ok=(mysql_stmt_prepare(ps,pq,strlen(pq))==0 &&
                                 !mysql_stmt_bind_param(ps,pb) &&
                                 !mysql_stmt_execute(ps));
                my_ulonglong inserted_id=payment_ok ? mysql_insert_id(m) : 0;
                mysql_stmt_close(ps);

                if(payment_ok){
                    MYSQL_STMT *us=mysql_stmt_init(m);
                    const char *uq="UPDATE orders SET status='PAID' WHERE order_id=? AND user_id=? AND status='PLACED'";
                    MYSQL_BIND ub[2];memset(ub,0,sizeof(ub));
                    ub[0].buffer_type=MYSQL_TYPE_LONG;ub[0].buffer=&oid;
                    ub[1].buffer_type=MYSQL_TYPE_LONG;ub[1].buffer=&u.user_id;
                    payment_ok=(mysql_stmt_prepare(us,uq,strlen(uq))==0 &&
                                !mysql_stmt_bind_param(us,ub) &&
                                !mysql_stmt_execute(us));
                    mysql_stmt_close(us);
                }
                if(payment_ok){mysql_query(m,"COMMIT");app_log(c.log_file,"payment success: order=%d user=%d payment=%llu",oid,u.user_id,(unsigned long long)inserted_id);
                    char extra[256];snprintf(extra,sizeof(extra),"Status: 303 See Other\r\nLocation: /cgi-bin/payment.cgi?result=success&order_id=%d&payment_id=%llu",oid,(unsigned long long)inserted_id);
                    http_headers(extra);return 0;
                }
                mysql_query(m,"ROLLBACK");
                char extra[128];snprintf(extra,sizeof(extra),"Status: 303 See Other\r\nLocation: /cgi-bin/payment.cgi?result=failed&order_id=%d",oid);
                http_headers(extra);return 0;
            }
            http_print_page_footer();
        }else{
            http_headers(NULL);http_print_page_header("Payment Failed");
            printf("<h1>Payment Failed</h1><p>Invalid order or payment method.</p><p><a class='btn' href='/cgi-bin/order_track.cgi'>View my orders</a></p>");http_print_page_footer();
        }
        http_free_params(p,n);free(body);db_close(m);return 0;
    }

    if(http_param(p,n,"result") && !strcmp(http_param(p,n,"result"),"success") && oid>0 && payment_id>0){
        MYSQL_STMT *s=mysql_stmt_init(m);
        const char *q="SELECT p.payment_id,p.amount,p.method,o.order_id,o.status FROM payments p JOIN orders o ON o.order_id=p.order_id WHERE p.payment_id=? AND o.order_id=? AND o.user_id=? AND p.status='SUCCESS'";
        mysql_stmt_prepare(s,q,strlen(q));MYSQL_BIND ib[3],ob[5];memset(ib,0,sizeof(ib));memset(ob,0,sizeof(ob));
        ib[0].buffer_type=MYSQL_TYPE_LONG;ib[0].buffer=&payment_id;
        ib[1].buffer_type=MYSQL_TYPE_LONG;ib[1].buffer=&oid;
        ib[2].buffer_type=MYSQL_TYPE_LONG;ib[2].buffer=&u.user_id;
        int pid;char amount[20]={0},method_out[16]={0},order_status[16]={0};int result_oid;
        ob[0].buffer_type=MYSQL_TYPE_LONG;ob[0].buffer=&pid;
        ob[1].buffer_type=MYSQL_TYPE_STRING;ob[1].buffer=amount;ob[1].buffer_length=19;
        ob[2].buffer_type=MYSQL_TYPE_STRING;ob[2].buffer=method_out;ob[2].buffer_length=15;
        ob[3].buffer_type=MYSQL_TYPE_LONG;ob[3].buffer=&result_oid;
        ob[4].buffer_type=MYSQL_TYPE_STRING;ob[4].buffer=order_status;ob[4].buffer_length=15;
        mysql_stmt_bind_param(s,ib);mysql_stmt_bind_result(s,ob);mysql_stmt_execute(s);mysql_stmt_store_result(s);
        http_headers(NULL);http_print_page_header("Payment Successful");
        if(mysql_stmt_fetch(s)==0){
            char *ea=http_html_escape(amount),*em=http_html_escape(method_out);
            char ref[64];snprintf(ref,sizeof(ref),"PAY-%lld",(long long)pid);
            char *er=http_html_escape(ref);
            printf("<div class='success-card'><div class='success-check'>✓</div><h1>Payment Successful</h1><p class='success'>Your payment was processed successfully.</p><p><strong>Order ID:</strong> %d</p><p><strong>Amount paid:</strong> ₹%s</p><p><strong>Payment method:</strong> %s</p><p><strong>Transaction reference:</strong> %s</p>",result_oid,ea,em,er);
            printf("<div class='success-actions'><a class='btn primary' href='/cgi-bin/order_track.cgi?order_id=%d'>View my order</a><a class='btn secondary' href='/cgi-bin/products.cgi'>Continue shopping</a></div></div>",result_oid);
            free(ea);free(em);free(er);
        }else printf("<h1>Payment Not Found</h1><p>This payment is not available to your account.</p>");
        mysql_stmt_close(s);http_print_page_footer();
    }else if(http_param(p,n,"result") && !strcmp(http_param(p,n,"result"),"failed") && oid>0){
        http_headers(NULL);http_print_page_header("Payment Failed");
        printf("<div class='success-card'><div class='success-check error-check'>×</div><h1>Payment Failed</h1><p class='error'>The payment could not be completed. No charge was recorded.</p><p><strong>Order ID:</strong> %d</p>",oid);
        printf("<div class='success-actions'><a class='btn primary' href='/cgi-bin/payment.cgi?order_id=%d'>Retry payment</a><a class='btn secondary' href='/cgi-bin/order_track.cgi?order_id=%d'>View order</a></div></div>",oid,oid);
        http_print_page_footer();
    }else{
        if(oid<=0){http_headers(NULL);http_print_page_header("Payment");printf("<h1>Order not found</h1><p>Please select an order from My Orders.</p>");http_print_page_footer();}
        else{
            MYSQL_STMT *s=mysql_stmt_init(m);
            const char *q="SELECT status,total_amount FROM orders WHERE order_id=? AND user_id=?";
            mysql_stmt_prepare(s,q,strlen(q));MYSQL_BIND ib[2],ob[2];memset(ib,0,sizeof(ib));memset(ob,0,sizeof(ob));
            ib[0].buffer_type=MYSQL_TYPE_LONG;ib[0].buffer=&oid;ib[1].buffer_type=MYSQL_TYPE_LONG;ib[1].buffer=&u.user_id;
            char status[16]={0},amount[20]={0};ob[0].buffer_type=MYSQL_TYPE_STRING;ob[0].buffer=status;ob[0].buffer_length=15;ob[1].buffer_type=MYSQL_TYPE_STRING;ob[1].buffer=amount;ob[1].buffer_length=19;
            mysql_stmt_bind_param(s,ib);mysql_stmt_bind_result(s,ob);mysql_stmt_execute(s);mysql_stmt_store_result(s);
            http_headers(NULL);http_print_page_header("Payment");
            if(mysql_stmt_fetch(s)==0){
                char *ea=http_html_escape(amount);
                if(!strcmp(status,"PLACED")) printf("<h1>Simulated payment</h1><p>Order: #%d</p><p>Amount: ₹%s</p><form method='post'><input type='hidden' name='order_id' value='%d'><label>Payment method</label><select name='method'><option>CARD</option><option>UPI</option><option>COD</option></select><button type='submit'>Pay</button></form>",oid,ea,oid);
                else if(!strcmp(status,"CANCELLED")) printf("<h1>Payment unavailable</h1><p>This order is CANCELLED and cannot be paid.</p>");
                else printf("<h1>Payment already completed</h1><p>This order is %s and cannot be charged again.</p>",status);
                free(ea);
            }else printf("<h1>Order not found</h1><p>This order is not available to your account.</p>");
            mysql_stmt_close(s);http_print_page_footer();
        }
    }
    http_free_params(p,n);free(body);db_close(m);return 0;
}
