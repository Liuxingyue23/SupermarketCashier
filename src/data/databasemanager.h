#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include <QList>
#include <QSqlDatabase>
#include <QString>

#include "../models/product.h"
#include "../models/user.h"

#include "user_repository.h"

class DatabaseManager : public UserRepository
{
public:
    static DatabaseManager &instance();

    bool initDatabase(
        const QString &databasePath = "goods.db");
    bool importProductsFromDatabase(
        const QString &sourceDatabasePath);
    void closeDatabase();

    bool addProduct(const Product &product);
    bool getProductById(
        const QString &productId,
        Product &product);
    bool getProductByBarcode(
        const QString &barcode,
        Product &product);
    QList<Product> getAllProducts();
    bool deleteProduct(const QString &productId);
    bool updateProductStock(
        const QString &productId,
        int newStock);

private:
    DatabaseManager() = default;
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager &) = delete;
    DatabaseManager &operator=(
        const DatabaseManager &) = delete;

};

#endif // DATABASE_MANAGER_H
