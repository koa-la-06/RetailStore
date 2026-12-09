# Online Retail Store Management System

Online retail store management system built with **Linux systems programming**. It manages inventory, customers, orders, payments and reports through a web interface.

## Tech Stack

| Layer | Technology |
|-------|-----------|
| OS | Linux (Ubuntu) |
| Language | C (gcc) |
| Database | MySQL 8.0 (`libmysqlclient-dev`, not MariaDB) |
| Web server | Apache 2.4 with CGI (`mod_cgid`) |
| Front end | Plain HTML + CSS |
| Build | `make` |

## Features

- Web interface for managing inventory, sales and customer information (admin pages for products, orders and customers; customers can edit their own profile)
- Real-time inventory: stock updates automatically when an item is sold
- Secure login for admin and customers (salted password hashing, session cookie)
- Admin can add, modify and delete products
- Online payment processing (simulated gateway)
- Order processing and tracking: `PLACED -> PAID -> SHIPPED -> DELIVERED` (or `CANCELLED`)
- Reports: sales, revenue and inventory levels

## Architecture

```
Browser --HTTP--> Apache --CGI--> C programs (*.cgi) --libmysqlclient--> MySQL
                                        |
                                        +--> log file (flock-protected)
```

- Apache serves static HTML/CSS and runs each C program as a CGI process per request.
- CGI programs read input from environment variables and `stdin`, query MySQL, and print HTML to `stdout`.
- Shared C code (`db`, `http`, `auth`, `log`) is compiled into every CGI program.
- Stock updates and order creation run inside one MySQL transaction with `SELECT ... FOR UPDATE`, so stock can never go negative.

### Linux systems programming used

- Processes: Apache `fork`/`exec` for each CGI request
- Environment variables and `stdin`/`stdout` (CGI protocol)
- File I/O (`open`, `write`, `close`) for logging and CSV export
- File locking (`flock`) so concurrent requests can write to the same log safely
- Reading random bytes from `/dev/urandom` for session tokens
- Error handling with `errno`

## Project Structure

```
OnlineRetailStoreManagementSystem/
├── README.md
├── Makefile
├── config/retail.conf.example     # DB credentials
├── sql/
│   ├── schema.sql
│   └── seed.sql                   # sample products
├── include/                       # db.h http.h auth.h log.h
├── src/
│   ├── lib/                       # db.c http.c auth.c log.c
│   ├── cgi/                       # one file per page, see Pages below
│   └── tools/create_admin.c       # creates first admin user
├── www/                           # index.html, css/style.css
├── docs/                          # design doc, user manual, install guide
└── bin/                           # build output
```

## Database

Database: `retail_store`, engine InnoDB.

```sql
CREATE TABLE users (
  user_id INT AUTO_INCREMENT PRIMARY KEY,
  username VARCHAR(50) UNIQUE NOT NULL,
  password_hash VARCHAR(255) NOT NULL,
  full_name VARCHAR(100) NOT NULL,
  email VARCHAR(100),
  address VARCHAR(255),
  role ENUM('admin','customer') NOT NULL DEFAULT 'customer',
  is_active TINYINT(1) NOT NULL DEFAULT 1
);

CREATE TABLE sessions (
  session_id CHAR(64) PRIMARY KEY,
  user_id INT NOT NULL,
  expires_at DATETIME NOT NULL,
  FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE
);

CREATE TABLE products (
  product_id INT AUTO_INCREMENT PRIMARY KEY,
  name VARCHAR(120) NOT NULL,
  description TEXT,
  price DECIMAL(10,2) NOT NULL,
  stock_qty INT NOT NULL DEFAULT 0 CHECK (stock_qty >= 0),
  is_active TINYINT(1) NOT NULL DEFAULT 1       -- 0 = deleted
);

CREATE TABLE orders (
  order_id INT AUTO_INCREMENT PRIMARY KEY,
  user_id INT NOT NULL,
  status ENUM('PLACED','PAID','SHIPPED','DELIVERED','CANCELLED') NOT NULL DEFAULT 'PLACED',
  total_amount DECIMAL(12,2) NOT NULL,
  created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
  FOREIGN KEY (user_id) REFERENCES users(user_id)
);

CREATE TABLE order_items (
  item_id INT AUTO_INCREMENT PRIMARY KEY,
  order_id INT NOT NULL,
  product_id INT NOT NULL,
  quantity INT NOT NULL CHECK (quantity > 0),
  unit_price DECIMAL(10,2) NOT NULL,
  FOREIGN KEY (order_id) REFERENCES orders(order_id),
  FOREIGN KEY (product_id) REFERENCES products(product_id)
);

CREATE TABLE payments (
  payment_id INT AUTO_INCREMENT PRIMARY KEY,
  order_id INT NOT NULL,
  method ENUM('CARD','UPI','COD') NOT NULL,
  amount DECIMAL(12,2) NOT NULL,
  status ENUM('SUCCESS','FAILED') NOT NULL,
  paid_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
  FOREIGN KEY (order_id) REFERENCES orders(order_id)
);
```

## Pages (CGI programs)

| Program | Who | Purpose |
|---------|-----|---------|
| `register.cgi` | public | Create customer account |
| `login.cgi` / `logout.cgi` | public | Login and logout |
| `products.cgi` | all | List and search products |
| `product_add.cgi` | admin | Add product |
| `product_edit.cgi` | admin | Modify product and stock |
| `product_delete.cgi` | admin | Delete product (sets `is_active = 0`) |
| `customers.cgi` | admin | View, search and edit customer information; deactivate customer |
| `profile.cgi` | customer | View and update own details (name, email, address) |
| `order_place.cgi` | customer | Place order, reduce stock (transaction) |
| `payment.cgi` | customer | Pay for order (simulated), status becomes `PAID` |
| `order_track.cgi` | customer/admin | View order status |
| `order_update.cgi` | admin | Mark `SHIPPED` / `DELIVERED` / `CANCELLED` (cancel restores stock) |
| `report_sales.cgi` | admin | Total sales and revenue, orders by status |
| `report_inventory.cgi` | admin | Stock levels, low-stock items |

## Security

- Passwords hashed with salted SHA-512 (`crypt_r`), never stored in plain text
- All SQL uses prepared statements (`mysql_stmt_*`) to prevent SQL injection
- All output is HTML-escaped to prevent XSS
- Session token is 256-bit random, stored in an `HttpOnly` cookie
- Admin pages check the user role on the server
- DB credentials live in a config file kept out of Git

## Setup

```bash
# 1. Dependencies
sudo apt update
sudo apt install -y build-essential pkg-config libmysqlclient-dev libcrypt-dev mysql-server apache2

# 2. Database
sudo mysql -e "CREATE USER 'retail_user'@'localhost' IDENTIFIED BY 'ChangeMe#123';"
sudo mysql < sql/schema.sql
sudo mysql retail_store < sql/seed.sql
sudo mysql -e "GRANT ALL ON retail_store.* TO 'retail_user'@'localhost';"

# 3. Config
sudo mkdir -p /etc/retail /var/log/retail
sudo install -o root -g www-data -m 640 /dev/null /etc/retail/retail.conf
sudo tee /etc/retail/retail.conf >/dev/null <<'EOF'
db_host=localhost
db_name=retail_store
db_user=retail_user
db_password=ChangeMe#123
session_minutes=30
log_file=/var/log/retail/app.log
EOF
sudo chown root:www-data /etc/retail/retail.conf
sudo chmod 640 /etc/retail/retail.conf
sudo chown www-data:www-data /var/log/retail

# 4. Apache
sudo a2enmod cgid
sudo systemctl restart apache2

# 5. Build and deploy
make
sudo make install        # copies bin/*.cgi to /usr/lib/cgi-bin/ and www/ to /var/www/html/

# 6. Create first admin
./bin/create_admin
```

Open `http://localhost/` in a browser. Smoke test: `http://localhost/cgi-bin/hello.cgi`.

## Build Rules (for developers)

- Compile with `gcc -std=c11 -Wall -Wextra`, link with `$(mysql_config --cflags --libs)` and `-lcrypt`.
- MySQL headers define some common names, so prefix own functions (e.g. `app_hash_password`).
- Every CGI must print `Content-Type: text/html` followed by a blank line before any output.

## Testing

Manual checklist (also usable as demo script):

1. Register a customer, log in, log out
2. Admin adds, edits and deletes a product
3. Customer orders a product: stock decreases
4. Order more than available stock: order rejected
5. Customer pays: status becomes `PAID`
6. Admin marks order `SHIPPED`, then `DELIVERED`: customer sees status
7. Cancel an order: stock restored
8. Customer opens an admin URL: access denied
9. Admin views sales and inventory reports
10. Admin views and edits customer information; customer updates own profile

## Deliverables

- [ ] Working system (this repository)
- [ ] Documentation: design document, user manual, installation guide (`docs/`)
- [ ] Demo video of all features
- [ ] Presentation slides

## Limitations

- Payment is simulated; no real gateway.
- One process per request (CGI), which is simple but not the fastest.

## Author

`<name, roll number, guide, college>`
