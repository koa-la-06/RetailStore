#ifndef HTTP_H
#define HTTP_H
#include <stddef.h>

typedef struct { char *key; char *value; } Param;
void http_headers(const char *extra);
char *http_read_body(void);
int http_parse_form(const char *body, Param **params, size_t *count);
char *http_param(Param *params, size_t count, const char *key);
void http_free_params(Param *params, size_t count);
char *http_html_escape(const char *s);
void http_url_decode(char *s);
const char *http_cookie(const char *name);
void http_print_page_header(const char *title);
void http_print_page_footer(void);
#endif
