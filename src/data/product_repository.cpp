#include "product_repository.h"

#include <QDateTime>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QtMath>

#include "sql_support.h"
using namespace SqlSupport;

namespace {
ProductStatus statusFromDatabase(int value)
{
    switch (value)
    {
    case 0:
        return ProductStatus::Pending;
    case 1:
        return ProductStatus::OnSale;
    case 2:
        return ProductStatus::OffSale;
    default:
        return ProductStatus::Pending;
    }
}

int statusToDatabase(ProductStatus status)
{
    switch (status)
    {
    case ProductStatus::Pending:
        return 0;
    case ProductStatus::OnSale:
        return 1;
    case ProductStatus::OffSale:
        return 2;
    }

    return 0;
}

bool loadProducts(
    const QString &whereClause,
    std::vector<Product> *products,
    QString *errorMessage)
{
    if (products == nullptr)
    {
        setErrorMessage(
            errorMessage,
            "商品结果容器不能为空。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlQuery query;
    const QString sql =
        "SELECT id, barcode, name, category, unit, "
        "price, quantity, warning_stock, status, update_time, image_path "
        "FROM products "
        + whereClause
        + " ORDER BY id";

    if (!query.exec(sql))
    {
        setErrorMessage(
            errorMessage,
            "无法读取商品数据："
                + query.lastError().text());
        return false;
    }

    std::vector<Product> loadedProducts;

    while (query.next())
    {
        Product product(
            query.value(0).toString(),
            query.value(1).toString(),
            query.value(2).toString(),
            query.value(3).toString(),
            query.value(4).toString(),
            qRound64(query.value(5).toDouble() * 100.0),
            query.value(6).toInt(),
            query.value(7).toInt(),
            statusFromDatabase(query.value(8).toInt()));
        product.setUpdateTime(query.value(9).toString());
        product.setImagePath(query.value(10).toString());
        loadedProducts.push_back(product);
    }

    *products = std::move(loadedProducts);
    return true;
}

}
bool ProductRepository::loadAllProducts(
    std::vector<Product> *products,
    QString *errorMessage)
{
    return loadProducts("WHERE archived=0", products, errorMessage);
}

bool ProductRepository::loadOnSaleProducts(
    std::vector<Product> *products,
    QString *errorMessage)
{
    return loadProducts(
        "WHERE archived=0 AND status = 1 ",
        products,
        errorMessage);
}

bool ProductRepository::getProductById(
    const QString &productId,
    Product *product,
    QString *errorMessage)
{
    if (product == nullptr)
    {
        setErrorMessage(errorMessage, "商品结果容器不能为空。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "SELECT id, barcode, name, category, unit, "
        "price, quantity, warning_stock, status, update_time, image_path "
        "FROM products WHERE id = ? AND archived=0");
    query.addBindValue(productId);

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "无法读取商品数据："
                + query.lastError().text());
        return false;
    }

    if (!query.next())
    {
        setErrorMessage(errorMessage, "未找到商品编号：" + productId);
        return false;
    }

    *product = Product(
        query.value(0).toString(),
        query.value(1).toString(),
        query.value(2).toString(),
        query.value(3).toString(),
        query.value(4).toString(),
        qRound64(query.value(5).toDouble() * 100.0),
        query.value(6).toInt(),
        query.value(7).toInt(),
        statusFromDatabase(query.value(8).toInt()));
    product->setUpdateTime(query.value(9).toString());
    product->setImagePath(query.value(10).toString());

    return true;
}

bool ProductRepository::insertProduct(
    const Product &product,
    QString *errorMessage)
{
    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    if (product.productId().trimmed().isEmpty() || product.barcode().trimmed().isEmpty()
        || product.name().trimmed().isEmpty() || product.priceInCent() <= 0
        || product.priceInCent() > Money::limit || product.stock() < 0 || product.warningStock() < 0)
    {
        setErrorMessage(errorMessage, "编号、条码和名称必填，价格应在 0.01 至 999999.00 元，库存和预警值不能为负。");
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "INSERT INTO products("
        "id, barcode, name, category, unit, price, "
        "quantity, warning_stock, status, update_time, image_path) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    query.addBindValue(product.productId());
    query.addBindValue(product.barcode());
    query.addBindValue(product.name());
    query.addBindValue(product.category());
    query.addBindValue(product.unit());
    query.addBindValue(product.priceInCent() / 100.0);
    query.addBindValue(product.stock());
    query.addBindValue(product.warningStock());
    query.addBindValue(statusToDatabase(product.status()));
    query.addBindValue(
        product.updateTime().isEmpty()
        ? QDateTime::currentDateTime().toString(
              "yyyy-MM-dd hh:mm:ss")
        : product.updateTime());
    query.addBindValue(
        product.imagePath().isNull()
        ? QString("")
        : product.imagePath());

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "无法新增商品："
                + query.lastError().text());
        return false;
    }

    return true;
}

bool ProductRepository::restoreProduct(const QString &id, QString *error)
{
    QSqlQuery q;
    q.prepare("UPDATE products SET archived=0 WHERE id=? AND archived=1");
    q.addBindValue(id);
    if (q.exec() && q.numRowsAffected()==1) return true;
    setErrorMessage(error,"找不到已归档的商品");
    return false;
}

bool ProductRepository::deleteProduct(
    const QString &productId,
    QString *errorMessage)
{
    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlQuery query;
    query.prepare("UPDATE products SET archived=1 WHERE id = ? AND archived=0");
    query.addBindValue(productId);

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "无法删除商品："
                + query.lastError().text());
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setErrorMessage(errorMessage, "未找到需要删除的商品。");
        return false;
    }

    return true;
}
