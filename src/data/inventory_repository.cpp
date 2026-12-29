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

bool InventoryRepository::updateStock(
    const QString &productId,
    int stock,
    QString *errorMessage)
{
    if (stock < 0)
    {
        setErrorMessage(errorMessage, "库存不能小于零。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "UPDATE products "
        "SET quantity = ?, update_time = ? "
        "WHERE id = ? AND archived=0");
    query.addBindValue(stock);
    query.addBindValue(
        QDateTime::currentDateTime().toString(
            "yyyy-MM-dd hh:mm:ss"));
    query.addBindValue(productId);

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "无法更新库存："
                + query.lastError().text());
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setErrorMessage(errorMessage, "未找到需要更新的商品。");
        return false;
    }

    return true;
}

bool InventoryRepository::updateWarningStock(
    const QString &productId,
    int warningStock,
    QString *errorMessage)
{
    if (warningStock < 0)
    {
        setErrorMessage(errorMessage, "库存预警值不能小于零。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "UPDATE products "
        "SET warning_stock = ?, update_time = ? "
        "WHERE id = ? AND archived=0");
    query.addBindValue(warningStock);
    query.addBindValue(
        QDateTime::currentDateTime().toString(
            "yyyy-MM-dd hh:mm:ss"));
    query.addBindValue(productId);

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "无法更新库存预警值："
                + query.lastError().text());
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setErrorMessage(errorMessage, "未找到需要更新的商品。");
        return false;
    }

    return true;
}

bool InventoryRepository::updateStocks(
    const QHash<QString, int> &stockByProductId,
    QString *errorMessage)
{
    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlDatabase database = QSqlDatabase::database();

    if (!database.transaction())
    {
        setErrorMessage(
            errorMessage,
            "无法开始库存保存事务："
                + database.lastError().text());
        return false;
    }

    QSqlQuery query(database);
    query.prepare(
        "UPDATE products "
        "SET quantity = ?, update_time = ? "
        "WHERE id = ? AND archived=0");

    for (auto iterator = stockByProductId.constBegin();
         iterator != stockByProductId.constEnd();
         ++iterator)
    {
        if (iterator.value() < 0)
        {
            return rollbackWithError(
                database,
                errorMessage,
                "商品“" + iterator.key() + "”的库存不能小于零。");
        }

        query.bindValue(0, iterator.value());
        query.bindValue(
            1,
            QDateTime::currentDateTime().toString(
                "yyyy-MM-dd hh:mm:ss"));
        query.bindValue(2, iterator.key());

        if (!query.exec() || query.numRowsAffected() != 1)
        {
            return rollbackWithError(
                database,
                errorMessage,
                "无法保存商品“" + iterator.key() + "”的库存："
                    + query.lastError().text());
        }
    }

    if (!database.commit())
    {
        return rollbackWithError(
            database,
            errorMessage,
            "无法提交库存保存事务："
                + database.lastError().text());
    }

    return true;
}

bool InventoryRepository::adjustStock(const QString &id, int before, int after,
                                    const QString &note, QString *error)
{
    auto db = QSqlDatabase::database();
    if (after < 0 || !db.transaction())
    {
        setErrorMessage(error, "数量无效或无法开始库存事务");
        return false;
    }
    QSqlQuery q(db);
    q.prepare("UPDATE products SET quantity=?, update_time=datetime('now','localtime') "
              "WHERE id=? AND archived=0 AND quantity=?");
    q.addBindValue(after);
    q.addBindValue(id);
    q.addBindValue(before);
    if (!q.exec() || q.numRowsAffected() != 1 || (before != after && !annotateStock(id, note)))
        return rollbackWithError(db, error, "库存已变化或流水写入失败，请刷新后重试。");
    if (!db.commit()) return rollbackWithError(db, error, db.lastError().text());
    return true;
}
