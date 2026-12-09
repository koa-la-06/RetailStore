# Installation Guide

## Ubuntu/Debian
```bash
sudo apt update
sudo apt install -y build-essential pkg-config libmysqlclient-dev libcrypt-dev mysql-server apache2
```

## Database
```bash
sudo mysql -e "CREATE USER 'retail_user'@'localhost' IDENTIFIED BY 'ChangeMe#123';"
sudo mysql < sql/schema.sql
sudo mysql retail_store < sql/seed.sql
sudo mysql -e "GRANT ALL ON retail_store.* TO 'retail_user'@'localhost';"
```

## Apache and application
```bash
sudo mkdir -p /etc/retail /var/log/retail
sudo cp config/retail.conf.example /etc/retail/retail.conf
sudo chown root:www-data /etc/retail/retail.conf
sudo chmod 640 /etc/retail/retail.conf
sudo chown www-data:www-data /var/log/retail
sudo a2enmod cgid
sudo systemctl restart apache2
make clean && make
sudo make install
./bin/create_admin
```

Open `http://localhost/`.
