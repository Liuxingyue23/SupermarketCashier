#pragma once


#include <QDateTime>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QtMath>

namespace SqlSupport {
inline void setErrorMessage(
    QString *errorMessage,
    const QString &message)
{
    if (errorMessage != nullptr)
    {
        *errorMessage = message;
    }
}

inline bool ensureDatabaseOpen(QString *errorMessage)
{
    if (!QSqlDatabase::contains())
    {
        setErrorMessage(
            errorMessage,
            "数据库尚未初始化。");
        return false;
    }

    QSqlDatabase database = QSqlDatabase::database();

    if (database.isOpen())
    {
        return true;
    }

    if (!database.open())
    {
        setErrorMessage(
            errorMessage,
            "无法打开商品数据库："
                + database.lastError().text());
        return false;
    }

    return true;
}

inline bool rollbackWithError(
    QSqlDatabase &database,
    QString *errorMessage,
    const QString &message)
{
    database.rollback();
    setErrorMessage(errorMessage, message);
    return false;
}

// SQLite 单写者事务内，刚触发的库存流水是最新一行。
inline bool annotateStock(const QString &id, const QString &note)
{
    QSqlQuery q;
    q.prepare("UPDATE stock_log SET note=? WHERE seq=(SELECT MAX(seq) FROM stock_log) AND product_id=?");
    q.addBindValue(note);
    q.addBindValue(id);
    return q.exec() && q.numRowsAffected() == 1;
}

}
