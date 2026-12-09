# Design Document

## Overview
The system follows a CGI architecture: Apache invokes a separate C process for each request. Shared libraries provide database access, HTTP form handling, authentication, and locking-protected logging.

## Database
MySQL/InnoDB tables maintain users, sessions, products, orders, order items, and payments. Foreign keys enforce relationships; CHECK constraints reject negative stock and invalid item quantities.

## Transactions
Order placement starts a transaction, locks the product row with `SELECT ... FOR UPDATE`, verifies stock, inserts order records, reduces stock, and commits. Insufficient stock rolls back. Cancellation restores stock and changes the order status atomically.

## Security
Passwords use salted SHA-512 via `crypt_r`. SQL is parameterized with MySQL prepared statements. HTML output is escaped. Sessions are 256-bit random values in HttpOnly cookies and expire after the configured interval. Admin CGI pages verify role server-side.
