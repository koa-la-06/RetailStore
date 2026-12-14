CC=gcc
CFLAGS=-std=c11 -Wall -Wextra -O2 -Iinclude
LIBS=-lmysqlclient -lcrypt
CGIDIR=bin
CGIS=index.cgi hello.cgi register.cgi login.cgi logout.cgi products.cgi product_add.cgi product_edit.cgi product_delete.cgi customers.cgi profile.cgi order_place.cgi payment.cgi order_track.cgi order_cancel.cgi order_update.cgi report_sales.cgi report_inventory.cgi
LIBOBJS=bin/db.o bin/http.o bin/auth.o bin/log.o

.PHONY: all clean install
all: $(CGIDIR)/create_admin $(addprefix $(CGIDIR)/,$(CGIS))

$(CGIDIR)/%.o: src/lib/%.c | $(CGIDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(CGIDIR)/create_admin: src/tools/create_admin.c $(LIBOBJS)
	$(CC) $(CFLAGS) $< $(LIBOBJS) $(LIBS) -o $@

$(CGIDIR)/%.cgi: src/cgi/%.c $(LIBOBJS)
	$(CC) $(CFLAGS) $< $(LIBOBJS) $(LIBS) -o $@

$(CGIDIR):
	mkdir -p $(CGIDIR)

clean:
	rm -rf $(CGIDIR)

install: all
	install -d /usr/lib/cgi-bin /var/www/html/css
	install -m 0755 $(CGIDIR)/*.cgi /usr/lib/cgi-bin/
	install -m 0755 $(CGIDIR)/create_admin /usr/local/bin/create_retail_admin
	install -m 0644 www/index.html /var/www/html/index.html
	install -m 0644 www/css/style.css /var/www/html/css/style.css
	install -m 0755 $(CGIDIR)/index.cgi /usr/lib/cgi-bin/index.cgi
	echo 'RedirectMatch 302 ^/$$ /cgi-bin/index.cgi' | sudo tee /etc/apache2/conf-available/retail.conf >/dev/null
	sudo a2enconf retail >/dev/null
