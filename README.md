# Online Retail Store Management System

A role-based online retail store management system built with **Linux systems programming** in **C (CGI)**, **MySQL** and **Apache**. It handles product browsing, customer accounts, inventory management, order processing, simulated payments, order tracking and sales reports.

---

## Table of Contents

1. [Features](#features)
2. [Technology Stack](#technology-stack)
3. [Architecture](#architecture)
4. [Project Structure](#project-structure)
5. [Database](#database)
6. [CGI Pages](#cgi-pages)
7. [Security](#security)
8. [Requirements](#requirements)
9. [Installation](#installation)
10. [Running the Project](#running-the-project)
11. [Rebuilding After Changes](#rebuilding-after-changes)
12. [Testing](#testing)
13. [Troubleshooting](#troubleshooting)
14. [Limitations](#limitations)

---

## Features

### Customer

- Register, log in and update own profile
- Browse and search products
- Buy products with quantity selection
- View only their own orders
- Pay for orders through a simulated payment gateway and see a payment confirmation page
- Track order status from placement to delivery

### Administrator

- Add, edit and deactivate products
- View, search and manage customers
- View and update all orders (`SHIPPED`, `DELIVERED`, `CANCELLED`)
- Cancelled orders restore stock automatically
- View reports: sales revenue, orders by status, low-stock items and top-selling products

### System

- Real-time inventory: stock is reduced inside a database transaction when an order is placed
- Secure login with separate admin and customer roles
- Role-aware navigation and pages

---

## Technology Stack

| Component | Technology |
|-----------|-----------|
| Operating system | Linux (Ubuntu / Debian) |
| Language | C11 (`gcc`) |
| Web server | Apache 2.4 with `mod_cgid` |
| Database | MySQL 8.0 |
| Database client library | `libmysqlclient-dev` |
| Password hashing | `crypt_r` (SHA-512, salted) via `libcrypt` |
| Front end | HTML5 and CSS3 |
| Build system | GNU Make |

---

## Architecture

```text
Browser
   |
   | HTTP
   v
Apache 2.4
   |
   | CGI (fork/exec per request)
   v
C CGI program (*.cgi)
   |
   +-- db.c   -> libmysqlclient -> MySQL
   +-- http.c -> form parsing, HTML escaping, response headers
   +-- auth.c -> sessions and role authorization
   +-- log.c  -> file logging protected with flock
```

Apache starts a separate CGI process for every request. Each program reads the CGI environment variables and POST data, runs prepared SQL statements and writes HTML to standard output.

### Order flow

1. Customer places an order. The program starts a transaction, locks the product rows (`SELECT ... FOR UPDATE`), checks stock, creates the order and its items, reduces stock and commits. Any failure rolls everything back.
2. Customer pays. The payment is recorded and the order becomes `PAID`.
3. Admin marks the order `SHIPPED`, then `DELIVERED`. Cancelling an order restores the stock.

```text
PLACED --> PAID --> SHIPPED --> DELIVERED
   \         \
    +---------+--> CANCELLED (stock restored)
```

### Linux systems programming concepts used

- Process model: Apache `fork`/`exec` for each CGI request
- CGI protocol: environment variables, `stdin` and `stdout`
- File I/O for configuration loading and logging
- File locking (`flock`) for safe concurrent logging
- Random session IDs read from the system random source
- Error reporting with `errno` / `strerror`

---

## Project Structure

```text
<project-root>/
├── README.md
├── Makefile
├── config/
│   └── retail.conf.example      # template for the runtime config
├── docs/
│   ├── design.md
│   ├── install.md
│   └── user_manual.md
├── include/
│   ├── auth.h
│   ├── db.h
│   ├── http.h
│   └── log.h
├── sql/
│   ├── schema.sql               # tables
│   └── seed.sql                 # sample products
├── src/
│   ├── cgi/                     # one C file per page (see CGI Pages)
│   ├── lib/
│   │   ├── auth.c
│   │   ├── db.c
│   │   ├── http.c
│   │   └── log.c
│   └── tools/
│       └── create_admin.c       # creates the first admin account
├── www/
│   ├── index.html
│   └── css/style.css
└── bin/                         # generated build output
```

---

## Database

Database name: `retail_store` (MySQL 8.0, InnoDB).

| Table | Purpose |
|-------|---------|
| `users` | Accounts with role (`admin` / `customer`), hashed password, active flag |
| `sessions` | Server-side login sessions with expiry |
| `products` | Product details, price, stock quantity, active flag (soft delete) |
| `orders` | Order header: customer, status, total |
| `order_items` | Products and quantities in each order, with price at purchase time |
| `payments` | Payment records: method, amount, status |

The full definitions are in `sql/schema.sql`, and sample products are in `sql/seed.sql`.

---

## CGI Pages

| CGI | Access | Function |
|-----|--------|----------|
| `index.cgi` | Public | Role-aware home page and featured products |
| `register.cgi` | Public | Customer registration |
| `login.cgi` | Public | Login and session creation |
| `logout.cgi` | Logged in | Delete session and log out |
| `products.cgi` | Public / customer / admin | Search products; buy buttons for customers, edit/delete for admins |
| `product_add.cgi` | Admin | Add a product |
| `product_edit.cgi` | Admin | Edit product details and stock |
| `product_delete.cgi` | Admin | Deactivate a product |
| `customers.cgi` | Admin | Search, view, activate and deactivate customers |
| `profile.cgi` | Customer | Edit own profile |
| `order_place.cgi` | Customer | Create an order and reduce stock transactionally |
| `payment.cgi` | Customer | Simulated payment and result page |
| `order_track.cgi` | Customer / admin | Customers see their own orders; admins see all |
| `order_update.cgi` | Admin | Update order status |
| `report_sales.cgi` | Admin | Revenue, order status totals, top-selling products |
| `report_inventory.cgi` | Admin | Stock levels and low-stock items |
| `hello.cgi` | Public | Database connection smoke test |

---

## Security

- Passwords hashed with salted SHA-512 (`crypt_r`); never stored in plain text
- MySQL prepared statements for all queries (prevents SQL injection)
- HTML escaping of all dynamic output (prevents XSS)
- 256-bit random session IDs stored in `HttpOnly`, `SameSite=Strict` cookies
- Server-side role checks: customers can only view and pay for their own orders, and admin pages return 403 for non-admins
- Logout deletes the session on the server and expires the cookie
- `Cache-Control: no-store` headers so private pages are not shown from the browser cache after logout
- Database credentials kept in a config file outside the repository, readable only by root and the Apache user

---

## Requirements

- Ubuntu / Debian Linux with `sudo` access
- Apache 2.4
- MySQL 8.0 (not MariaDB)
- GCC 11 or newer, GNU Make
- `libmysqlclient-dev`, `libcrypt-dev`

---

## Installation

Run all commands from the **project root** (the folder containing the `Makefile`). Choose a database password and use it wherever you see `YOUR_DB_PASSWORD`.

### 1. Install dependencies

```bash
sudo apt update
sudo apt install -y build-essential pkg-config libmysqlclient-dev libcrypt-dev mysql-server apache2
```

### 2. Start MySQL and Apache (and start them automatically at boot)

```bash
sudo systemctl enable --now mysql apache2
```

### 3. Create the database and user

```bash
sudo mysql < sql/schema.sql
sudo mysql retail_store < sql/seed.sql
sudo mysql -e "CREATE USER IF NOT EXISTS 'retail_user'@'localhost' IDENTIFIED BY 'YOUR_DB_PASSWORD';"
sudo mysql -e "GRANT ALL PRIVILEGES ON retail_store.* TO 'retail_user'@'localhost'; FLUSH PRIVILEGES;"
```

Verify:

```bash
sudo mysql retail_store -e "SHOW TABLES; SELECT COUNT(*) AS products FROM products;"
```

### 4. Create the application config

```bash
sudo mkdir -p /etc/retail /var/log/retail
sudo cp config/retail.conf.example /etc/retail/retail.conf
sudo nano /etc/retail/retail.conf
```

The file must use exactly these keys (set `db_password` to your password):

```ini
db_host=localhost
db_name=retail_store
db_user=retail_user
db_password=YOUR_DB_PASSWORD
session_minutes=30
log_file=/var/log/retail/app.log
```

Set permissions so Apache (user `www-data`) can read it:

```bash
sudo chown root:www-data /etc/retail/retail.conf
sudo chmod 640 /etc/retail/retail.conf
sudo chown www-data:www-data /var/log/retail
sudo -u www-data test -r /etc/retail/retail.conf && echo "Config is readable by Apache"
```

### 5. Enable CGI in Apache

```bash
sudo a2enmod cgid
sudo apache2ctl configtest
sudo systemctl restart apache2
```

### 6. Build and deploy

```bash
make clean
make
sudo make install
sudo systemctl restart apache2
```

`make install` copies the CGI programs to `/usr/lib/cgi-bin/` and the static files to `/var/www/html/`.

### 7. Create the first administrator

```bash
./bin/create_admin
```

Enter the admin username, full name, email and password when prompted.

---

## Running the Project

If MySQL and Apache are not already running:

```bash
sudo systemctl start mysql apache2
```

Open **http://localhost/** in a browser.

| Page | URL |
|------|-----|
| Home | `http://localhost/` |
| Database test | `http://localhost/cgi-bin/hello.cgi` |
| Products | `http://localhost/cgi-bin/products.cgi` |
| Login | `http://localhost/cgi-bin/login.cgi` |
| Register | `http://localhost/cgi-bin/register.cgi` |
| My orders | `http://localhost/cgi-bin/order_track.cgi` |
| Profile | `http://localhost/cgi-bin/profile.cgi` |
| Customers (admin) | `http://localhost/cgi-bin/customers.cgi` |
| Sales report (admin) | `http://localhost/cgi-bin/report_sales.cgi` |
| Inventory report (admin) | `http://localhost/cgi-bin/report_inventory.cgi` |

---

## Rebuilding After Changes

After changing C source code:

```bash
make
sudo make install
```

After changing only the stylesheet:

```bash
sudo install -m 0644 www/css/style.css /var/www/html/css/style.css
```

Refresh the browser with `Ctrl+Shift+R` to bypass the cached CSS. CGI programs are loaded fresh on every request, so Apache does not need a restart after rebuilding.

### Reset the database

This deletes all data:

```bash
sudo mysql -e "DROP DATABASE IF EXISTS retail_store;"
sudo mysql < sql/schema.sql
sudo mysql retail_store < sql/seed.sql
sudo mysql -e "GRANT ALL PRIVILEGES ON retail_store.* TO 'retail_user'@'localhost'; FLUSH PRIVILEGES;"
./bin/create_admin
```

---

## Testing

Manual checklist (also usable as the demo script):

1. Open `/` and confirm the home page loads.
2. Open `/cgi-bin/hello.cgi` and confirm the database is reachable.
3. Register a customer account and log in. `Login` and `Register` should disappear from the navigation.
4. On Products, confirm a customer sees quantity inputs and Buy buttons.
5. Place an order and confirm stock decreases.
6. Order more than the available stock and confirm it is rejected.
7. Pay for the order and confirm the payment success page, `PAID` status and a `SUCCESS` payment row.
8. Log in as a second customer and open the first customer's order URL. It must show `Order not found`.
9. Log out and press the browser Back button. Private pages must not be shown.
10. As a customer, open an admin URL. It must show `Access denied`.
11. Log in as admin. Add, edit and deactivate a product.
12. Move an order to `SHIPPED`, then `DELIVERED`, and confirm the customer sees the status.
13. Cancel an order and confirm stock is restored.
14. Open the sales and inventory reports. Confirm revenue matches the database:

```bash
sudo mysql retail_store -e "SELECT COALESCE(SUM(amount),0) FROM payments WHERE status='SUCCESS';"
```

Useful database checks:

```bash
sudo mysql retail_store -e "SELECT user_id, username, role, is_active FROM users;"
sudo mysql retail_store -e "SELECT order_id, user_id, status, total_amount FROM orders ORDER BY order_id DESC LIMIT 10;"
sudo mysql retail_store -e "SELECT * FROM products WHERE stock_qty < 0;"
```

The last query must return no rows.

---

## Troubleshooting

| Problem | What to check |
|---------|---------------|
| Apache will not start | `sudo apache2ctl configtest`, then `sudo journalctl -u apache2 --no-pager -n 50` |
| `hello.cgi` says database connection failed | `sudo tail -20 /var/log/apache2/error.log` and check `/etc/retail/retail.conf` (path, key names, password, permissions) |
| Error says `using password: NO` | The config could not be read by Apache. Re-run the `chown` / `chmod` commands in step 4 |
| `Access denied for user 'retail_user'` | Password in `retail.conf` does not match MySQL. Reset with `sudo mysql -e "ALTER USER 'retail_user'@'localhost' IDENTIFIED BY 'YOUR_DB_PASSWORD'; FLUSH PRIVILEGES;"` |
| 500 Internal Server Error or blank page | `sudo tail -50 /var/log/apache2/error.log`, then `make clean && make && sudo make install` |
| `.cgi` file downloads instead of running | CGI module not enabled: `sudo a2enmod cgid && sudo systemctl restart apache2` |
| 403 Forbidden on a CGI | `sudo chmod 755 /usr/lib/cgi-bin/*.cgi` |
| Cannot write log file | `sudo chown www-data:www-data /var/log/retail` |
| Styling looks old | Hard refresh with `Ctrl+Shift+R` |
| Login always fails | Check the account exists and is active in the `users` table; recreate with `./bin/create_admin` |

Application log: `sudo tail -50 /var/log/retail/app.log`

---

## Limitations

- Payments are simulated; there is no connection to a real payment gateway.
- The site runs over plain HTTP. For real deployment, enable HTTPS with `mod_ssl`.
- CGI starts a new process per request, which keeps the design simple but scales less well than FastCGI or a persistent server.
