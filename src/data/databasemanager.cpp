#include "databasemanager.h"
#include "product_repository.h"

DatabaseManager &DatabaseManager::instance()
{
    static DatabaseManager manager;
    return manager;
}

DatabaseManager::~DatabaseManager()
{
    closeDatabase();
}

bool DatabaseManager::initDatabase(
    const QString &databasePath)
{
    m_lastError.clear();

    if (!ProductRepository::initializeAtPath(
            databasePath,
            &m_lastError))
    {
        return false;
    }

    m_db = QSqlDatabase::database();

    if (!createUserTable()
        || !migratePasswords())
    {
        return false;
    }

    return true;
}

bool DatabaseManager::importProductsFromDatabase(
    const QString &sourceDatabasePath)
{
    const bool succeeded =
        ProductRepository::importProductsFromDatabase(
            sourceDatabasePath,
            &m_lastError);

    if (succeeded)
    {
        m_lastError.clear();
    }

    return succeeded;
}

void DatabaseManager::closeDatabase()
{
    if (m_db.isValid() && m_db.isOpen())
    {
        m_db.close();
    }
}

bool DatabaseManager::addProduct(
    const Product &product)
{
    const bool succeeded =
        ProductRepository::insertProduct(
            product,
            &m_lastError);

    if (succeeded)
    {
        m_lastError.clear();
    }

    return succeeded;
}

bool DatabaseManager::getProductById(
    const QString &productId,
    Product &product)
{
    const QList<Product> products = getAllProducts();

    for (const Product &item : products)
    {
        if (item.productId() == productId)
        {
            product = item;
            m_lastError.clear();
            return true;
        }
    }

    m_lastError = "未找到商品编号：" + productId;
    return false;
}

bool DatabaseManager::getProductByBarcode(
    const QString &barcode,
    Product &product)
{
    const QList<Product> products = getAllProducts();

    for (const Product &item : products)
    {
        if (item.barcode() == barcode)
        {
            product = item;
            m_lastError.clear();
            return true;
        }
    }

    m_lastError = "未找到条形码：" + barcode;
    return false;
}

QList<Product> DatabaseManager::getAllProducts()
{
    std::vector<Product> products;

    if (!ProductRepository::loadAllProducts(
            &products,
            &m_lastError))
    {
        return {};
    }

    QList<Product> result;
    result.reserve(
        static_cast<qsizetype>(products.size()));

    for (const Product &product : products)
    {
        result.append(product);
    }

    m_lastError.clear();
    return result;
}

bool DatabaseManager::deleteProduct(
    const QString &productId)
{
    const bool succeeded =
        ProductRepository::deleteProduct(
            productId,
            &m_lastError);

    if (succeeded)
    {
        m_lastError.clear();
    }

    return succeeded;
}

bool DatabaseManager::updateProductStock(
    const QString &productId,
    int newStock)
{
    const bool succeeded =
        ProductRepository::updateStock(
            productId,
            newStock,
            &m_lastError);

    if (succeeded)
    {
        m_lastError.clear();
    }

    return succeeded;
}
