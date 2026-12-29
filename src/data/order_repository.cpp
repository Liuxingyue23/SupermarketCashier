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

bool OrderRepository::commitSale(
    const QHash<QString, int> &quantityByProductId,
    QString *errorMessage)
{
    if (quantityByProductId.isEmpty())
    {
        setErrorMessage(errorMessage, "本次交易没有商品。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlDatabase database = QSqlDatabase::database();

    if (!database.transaction())
    {
        setErrorMessage(
            errorMessage,
            "无法开始结算事务："
                + database.lastError().text());
        return false;
    }

    QSqlQuery query(database);
    query.prepare(
        "UPDATE products "
        "SET quantity = quantity - ?, update_time = ? "
        "WHERE id = ? AND archived=0 AND status = 1 AND quantity >= ?");

    for (auto iterator = quantityByProductId.constBegin();
         iterator != quantityByProductId.constEnd();
         ++iterator)
    {
        if (iterator.value() <= 0)
        {
            return rollbackWithError(
                database,
                errorMessage,
                "商品“" + iterator.key() + "”的购买数量不合法。");
        }

        query.bindValue(0, iterator.value());
        query.bindValue(
            1,
            QDateTime::currentDateTime().toString(
                "yyyy-MM-dd hh:mm:ss"));
        query.bindValue(2, iterator.key());
        query.bindValue(3, iterator.value());

        if (!query.exec())
        {
            return rollbackWithError(
                database,
                errorMessage,
                "扣减商品“" + iterator.key() + "”库存失败："
                    + query.lastError().text());
        }

        if (query.numRowsAffected() != 1)
        {
            return rollbackWithError(
                database,
                errorMessage,
                "商品“" + iterator.key()
                    + "”不存在、未上架或库存不足，请刷新后重试。");
        }
    }

    if (!database.commit())
    {
        return rollbackWithError(
            database,
            errorMessage,
            "无法提交结算事务："
                + database.lastError().text());
    }

    return true;
}

bool OrderRepository::refundSale(qint64 saleId, const User &admin,
                                   const QString &reason, QString *error)
{
    auto db = QSqlDatabase::database();
    if (!admin.isEnabled() || !admin.isAdministrator() || reason.trimmed().isEmpty() || !db.transaction())
    {
        setErrorMessage(error, "需要管理员权限、退款原因和可用数据库。");
        return false;
    }
    QSqlQuery q(db);
    q.prepare("INSERT INTO refunds(sale_id,operator_id,reason,refunded_at) "
              "SELECT sale_id,user_id,?,datetime('now','localtime') FROM valid_sales,users "
              "WHERE sale_id=? AND user_id=? AND role='Administrator' AND status=1 AND session_revision=?");
    q.addBindValue(reason.trimmed());
    q.addBindValue(saleId);
    q.addBindValue(admin.userId());
    q.addBindValue(admin.revision());
    if (!q.exec() || q.numRowsAffected()!=1)
        return rollbackWithError(db,error,"订单不存在、已退款或管理员权限已失效。");

    q.prepare("SELECT product_id,barcode,quantity,product_name FROM order_items WHERE sale_id=?");
    q.addBindValue(saleId);
    if (!q.exec() || !q.next()) return rollbackWithError(db,error,"原订单缺少明细。");
    do
    {
        const int qty = q.value(2).toInt();
        QSqlQuery restore(db);
        restore.prepare("UPDATE products SET quantity=quantity+?,update_time=datetime('now','localtime') "
                        "WHERE id=? AND barcode=? AND name=? AND quantity<=?");
        restore.addBindValue(qty);
        restore.addBindValue(q.value(0));
        restore.addBindValue(q.value(1));
        restore.addBindValue(q.value(3));
        if (qty <= 0) return rollbackWithError(db,error,"原订单数量异常。");
        restore.addBindValue(2147483647 - qty);
        if (!restore.exec() || restore.numRowsAffected()!=1
            || !annotateStock(q.value(0).toString(),QString("退款 #%1 · %2").arg(saleId).arg(reason)))
            return rollbackWithError(db,error,"原商品已变更或无法回补库存，整单退款已撤销。");
    } while (q.next());
    if (q.lastError().isValid() || !db.commit())
        return rollbackWithError(db,error,"退款提交失败。");
    return true;
}

bool OrderRepository::commitSaleWithRecord(
    const QVector<SaleLine> &lines,
    int cashierId,
    qint64 paidInCent,
    QString *errorMessage, qint64 *orderId, const QString &requestId, const QString &payload, int revision)
{
    qint64 totalInCent;
    if (!calculateTotal(lines, totalInCent) || paidInCent < totalInCent
        || paidInCent > maxPaymentInCent)
    {
        setErrorMessage(errorMessage, "购物车无效、金额超限或付款不足。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlDatabase database = QSqlDatabase::database();

    QSqlQuery begin(database);
    if (!begin.exec("BEGIN IMMEDIATE"))
    {
        setErrorMessage(
            errorMessage,
            "无法开始结算事务："
                + database.lastError().text());
        return false;
    }

    if (database.tables().contains("users"))
    {
        QSqlQuery active(database);
        active.prepare("SELECT 1 FROM users WHERE user_id=? AND status=1 AND (?=-1 OR session_revision=?)");
        active.addBindValue(cashierId);
        active.addBindValue(revision);
        active.addBindValue(revision);
        if (!active.exec() || !active.next())
            return rollbackWithError(database,errorMessage,"收银员账号已失效，请重新登录");
    }
    if (!requestId.isEmpty())
    {
        QSqlQuery check(database);
        check.prepare("SELECT cashier_id,payload,sale_id FROM terminal_requests WHERE request_id=?");
        check.addBindValue(requestId);
        if (!check.exec()) return rollbackWithError(database,errorMessage,check.lastError().text());
        if (check.next())
        {
            if (check.value(0).toInt()!=cashierId || check.value(1).toString()!=payload)
                return rollbackWithError(database,errorMessage,"交易编号已被另一笔订单使用");
            if (orderId) *orderId=check.value(2).toLongLong();
            database.rollback();
            return true;
        }
    }
    QSqlQuery updateStockQuery(database);
    updateStockQuery.prepare(
        "UPDATE products "
        "SET quantity = quantity - ?, update_time = ? "
        "WHERE id = ? AND archived=0 AND status = 1 AND quantity >= ?");

    QHash<QString, QString> barcodes;
    for (const auto &line : lines)
    {
        Product product;
        QString reason;
        if (!ProductRepository::getProductById(line.id, &product, &reason))
            return rollbackWithError(database, errorMessage, reason);

        // 挂单期间商品可能已变更，不能按旧价格收款。
        if (product.priceInCent() != line.priceInCent || product.name() != line.name)
            return rollbackWithError(database, errorMessage,
                "商品“" + line.name + "”已变更，请删除后重新添加。");

        barcodes.insert(line.id, product.barcode());
        updateStockQuery.bindValue(0, line.quantity);
        updateStockQuery.bindValue(
            1,
            QDateTime::currentDateTime().toString(
                "yyyy-MM-dd hh:mm:ss"));
        updateStockQuery.bindValue(2, line.id);
        updateStockQuery.bindValue(3, line.quantity);

        if (!updateStockQuery.exec())
        {
            return rollbackWithError(
                database,
                errorMessage,
                "扣减商品“" + line.id + "”库存失败："
                    + updateStockQuery.lastError().text());
        }

        if (updateStockQuery.numRowsAffected() != 1)
        {
            return rollbackWithError(
                database,
                errorMessage,
                "商品“" + line.id
                    + "”不存在、未上架或库存不足，请刷新后重试。");
        }
        if (!annotateStock(line.id, QString("销售 · 收银员 %1").arg(cashierId)))
            return rollbackWithError(database, errorMessage, "库存流水写入失败。");
    }

    QSqlQuery insertSaleQuery(database);
    insertSaleQuery.prepare(
        "INSERT INTO sales("
        "cashier_id, total_amount, paid_amount, "
        "change_amount, sale_time) "
        "VALUES(?, ?, ?, ?, ?)");
    insertSaleQuery.addBindValue(cashierId);
    insertSaleQuery.addBindValue(totalInCent / 100.0);
    insertSaleQuery.addBindValue(paidInCent / 100.0);
    insertSaleQuery.addBindValue((paidInCent - totalInCent) / 100.0);
    insertSaleQuery.addBindValue(
        QDateTime::currentDateTime().toString(
            "yyyy-MM-dd hh:mm:ss"));

    if (!insertSaleQuery.exec())
    {
        return rollbackWithError(
            database,
            errorMessage,
            "记录销售订单失败："
                + insertSaleQuery.lastError().text());
    }

    const qint64 saleId = insertSaleQuery.lastInsertId().toLongLong();
    if (!requestId.isEmpty())
    {
        QSqlQuery remember(database);
        remember.prepare("INSERT INTO terminal_requests VALUES(?,?,?,?)");
        remember.addBindValue(requestId);
        remember.addBindValue(cashierId);
        remember.addBindValue(payload);
        remember.addBindValue(saleId);
        if (!remember.exec()) return rollbackWithError(database,errorMessage,remember.lastError().text());
    }

    QSqlQuery insertItemQuery(database);
    insertItemQuery.prepare(
        "INSERT INTO order_items("
        "sale_id, product_id, product_name, barcode, "
        "unit_price, quantity, subtotal) "
        "VALUES(?, ?, ?, ?, ?, ?, ?)");

    for (const auto &line : lines)
    {
        insertItemQuery.bindValue(0, saleId);
        insertItemQuery.bindValue(1, line.id);
        insertItemQuery.bindValue(2, line.name);
        insertItemQuery.bindValue(3, barcodes.value(line.id));
        insertItemQuery.bindValue(4, line.priceInCent / 100.0);
        insertItemQuery.bindValue(5, line.quantity);
        insertItemQuery.bindValue(6, (line.priceInCent * line.quantity) / 100.0);

        if (!insertItemQuery.exec())
        {
            return rollbackWithError(
                database,
                errorMessage,
                "记录订单明细失败："
                    + insertItemQuery.lastError().text());
        }
    }

    if (!database.commit())
    {
        return rollbackWithError(
            database,
            errorMessage,
            "无法提交结算事务："
                + database.lastError().text());
    }

    if (orderId) *orderId=saleId;
    return true;
}
