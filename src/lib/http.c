#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "http.h"
#include "db.h"
#include "auth.h"

void http_headers(const char *extra) {
    printf("Content-Type: text/html; charset=UTF-8\r\n");
    printf("Cache-Control: no-store, no-cache, must-revalidate, max-age=0\r\n");
    printf("Pragma: no-cache\r\n");
    printf("Expires: 0\r\n");
    if (extra && *extra) printf("%s\r\n",extra);
    printf("\r\n");
}
char *http_read_body(void) {
    const char *cl=getenv("CONTENT_LENGTH"); long n=cl?atol(cl):0;
    if(n<=0){ char *x=malloc(1); if(x)x[0]=0; return x; }
    char *b=malloc((size_t)n+1); if(!b)return NULL;
    size_t r=fread(b,1,(size_t)n,stdin); b[r]=0; return b;
}
void http_url_decode(char *s){
    char *o=s; for(char *p=s;*p;p++){ if(*p=='+' )*o++=' '; else if(*p=='%'&&isxdigit((unsigned char)p[1])&&isxdigit((unsigned char)p[2])){char h[3]={p[1],p[2],0};*o++=(char)strtol(h,NULL,16);p+=2;}else *o++=*p;}*o=0;
}
int http_parse_form(const char *body,Param **out,size_t *count){
    if(!body){*out=NULL;*count=0;return 0;} char *copy=strdup(body); if(!copy)return -1;
    size_t cap=16,n=0; Param *p=calloc(cap,sizeof(*p)); if(!p){free(copy);return -1;}
    char *save=NULL,*part=strtok_r(copy,"&",&save); while(part){char *eq=strchr(part,'='); if(!eq){part=strtok_r(NULL,"&",&save);continue;}*eq=0;http_url_decode(part);http_url_decode(eq+1);if(n==cap){cap*=2;p=realloc(p,cap*sizeof(*p));}p[n].key=strdup(part);p[n].value=strdup(eq+1);n++;part=strtok_r(NULL,"&",&save);}free(copy);*out=p;*count=n;return 0;
}
char *http_param(Param *p,size_t n,const char *key){for(size_t i=0;i<n;i++)if(!strcmp(p[i].key,key))return p[i].value;return "";}
void http_free_params(Param *p,size_t n){if(!p)return;for(size_t i=0;i<n;i++){free(p[i].key);free(p[i].value);}free(p);}
char *http_html_escape(const char *s){if(!s)s="";char *out=malloc(strlen(s)*6+1);if(!out)return NULL;char *o=out;for(;*s;s++){const char *r=NULL;switch(*s){case '&':r="&amp;";break;case '<':r="&lt;";break;case '>':r="&gt;";break;case '"':r="&quot;";break;case '\'':r="&#39;";break;}if(r){strcpy(o,r);o+=strlen(r);}else *o++=*s;}*o=0;return out;}
const char *http_cookie(const char *name){const char *h=getenv("HTTP_COOKIE");static char val[128];if(!h)return NULL;char tmp[1024];strncpy(tmp,h,sizeof(tmp)-1);tmp[sizeof(tmp)-1]=0;char *save=NULL,*part=strtok_r(tmp,";",&save);while(part){while(*part==' ')part++;char *eq=strchr(part,'=');if(eq&&strlen(name)==(size_t)(eq-part)&&!strncmp(part,name,(size_t)(eq-part))){strncpy(val,eq+1,sizeof(val)-1);val[sizeof(val)-1]=0;return val;}part=strtok_r(NULL,";",&save);}return NULL;}
void http_print_page_header(const char *title){
    char role[16]={0}, username[51]={0};
    AppConfig config; if(db_load_config(&config)){
        MYSQL *connection=db_connect(&config); if(connection){
            User user;
            if(app_current_user(connection,&config,&user)){
                snprintf(role,sizeof(role),"%s",user.role);
                snprintf(username,sizeof(username),"%s",user.username);
            }
            db_close(connection);
        }
    }
    char *ename= http_html_escape(title);
    printf("<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>%s</title><link rel='stylesheet' href='/css/style.css'></head><body><header class='topbar'><nav class='navbar'><a class='brand' href='/'><span class='brand-mark'>R</span><span>Retail Store</span></a><div class='nav-links'>",ename?ename:title);
    free(ename);
    const char *uri=getenv("REQUEST_URI"); if(!uri) uri="";
    printf("<a href='/'%s>Home</a>",strstr(uri,"/cgi-bin/products.cgi")||strstr(uri,"/cgi-bin/")?"":" class='active'");
    printf("<a href='/cgi-bin/products.cgi'%s>Products</a>",strstr(uri,"/cgi-bin/products.cgi")?" class='active'":"");
    if(!strcmp(role,"admin")){
        printf("<a href='/cgi-bin/order_track.cgi'%s>Manage Orders</a>",strstr(uri,"order_track")?" class='active'":"");
        printf("<a href='/cgi-bin/customers.cgi'%s>Customers</a>",strstr(uri,"customers")?" class='active'":"");
        printf("<a href='/cgi-bin/report_sales.cgi'%s>Reports</a>",strstr(uri,"report")?" class='active'":"");
        char *eu=http_html_escape(username);
        printf("<a class='logout-link' href='/cgi-bin/logout.cgi'>Logout (%s)</a>",eu?eu:"Admin"); free(eu);
    }else if(!strcmp(role,"customer")){
        printf("<a href='/cgi-bin/order_track.cgi'%s>My Orders</a>",strstr(uri,"order_track")?" class='active'":"");
        printf("<a href='/cgi-bin/profile.cgi'%s>Profile</a>",strstr(uri,"profile")?" class='active'":"");
        char *eu=http_html_escape(username);
        printf("<a class='logout-link' href='/cgi-bin/logout.cgi'>Logout (%s)</a>",eu?eu:"Account"); free(eu);
    }else{
        printf("<a href='/cgi-bin/login.cgi'%s>Login</a>",strstr(uri,"login")?" class='active'":"");
        printf("<a href='/cgi-bin/register.cgi'%s>Register</a>",strstr(uri,"register")?" class='active'":"");
    }
    printf("</div></nav></header><main class='page-shell'>");
}
void http_print_page_footer(void){printf("</main><footer>Online Retail Store Management System</footer></body></html>");}
