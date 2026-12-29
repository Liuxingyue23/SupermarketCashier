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

bool StatisticsRepository::getDailySalesStats(
    const QString &date,
    DailySalesStats *stats,
    QString *errorMessage)
{
    if (stats == nullptr)
    {
        setErrorMessage(errorMessage, "统计结果容器不能为空。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "SELECT COUNT(*), SUM(total_amount), AVG(total_amount) "
        "FROM valid_sales "
        "WHERE sale_time LIKE ?");
    query.addBindValue(date + "%");

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "查询日销售统计失败："
                + query.lastError().text());
        return false;
    }

    stats->date = date;
    stats->orderCount = 0;
    stats->totalAmount = 0.0;
    stats->averageOrder = 0.0;

    if (query.next())
    {
        stats->orderCount = query.value(0).toInt();
        stats->totalAmount = query.value(1).toDouble();
        stats->averageOrder = stats->orderCount > 0
            ? query.value(2).toDouble()
            : 0.0;
    }

    return true;
}

bool StatisticsRepository::getSalesStatsForRange(
    const QString &dateFrom,
    const QString &dateTo,
    DailySalesStats *stats,
    QString *errorMessage)
{
    if (stats == nullptr)
    {
        setErrorMessage(errorMessage, "统计结果容器不能为空。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "SELECT COUNT(*), SUM(total_amount), AVG(total_amount) "
        "FROM valid_sales "
        "WHERE sale_time >= ? AND sale_time <= ?");
    query.addBindValue(dateFrom + " 00:00:00");
    query.addBindValue(dateTo + " 23:59:59");

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "查询销售统计失败："
                + query.lastError().text());
        return false;
    }

    stats->date = dateFrom + " 至 " + dateTo;
    stats->orderCount = 0;
    stats->totalAmount = 0.0;
    stats->averageOrder = 0.0;

    if (query.next())
    {
        stats->orderCount = query.value(0).toInt();
        stats->totalAmount = query.value(1).toDouble();
        stats->averageOrder = stats->orderCount > 0
            ? query.value(2).toDouble()
            : 0.0;
    }

    return true;
}

bool StatisticsRepository::getMonthlySalesStats(
    int year,
    int month,
    MonthlySalesStats *stats,
    QString *errorMessage)
{
    if (stats == nullptr)
    {
        setErrorMessage(errorMessage, "统计结果容器不能为空。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    const QString monthPrefix =
        QString("%1-%2").arg(year).arg(month, 2, 10, QChar('0'));

    QSqlQuery query;
    query.prepare(
        "SELECT COUNT(*), SUM(total_amount), AVG(total_amount), "
        "COUNT(DISTINCT cashier_id) "
        "FROM valid_sales "
        "WHERE sale_time LIKE ?");
    query.addBindValue(monthPrefix + "%");

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "查询月销售统计失败："
                + query.lastError().text());
        return false;
    }

    stats->month = monthPrefix;
    stats->orderCount = 0;
    stats->totalAmount = 0.0;
    stats->averageOrder = 0.0;
    stats->cashierCount = 0;

    if (query.next())
    {
        stats->orderCount = query.value(0).toInt();
        stats->totalAmount = query.value(1).toDouble();
        stats->averageOrder = stats->orderCount > 0
            ? query.value(2).toDouble()
            : 0.0;
        stats->cashierCount = query.value(3).toInt();
    }

    return true;
}

bool StatisticsRepository::getSalesRanking(
    const QString &dateFrom,
    const QString &dateTo,
    std::vector<SalesRankingItem> *ranking,
    QString *errorMessage)
{
    if (ranking == nullptr)
    {
        setErrorMessage(errorMessage, "排行结果容器不能为空。");
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "SELECT oi.product_id, oi.product_name, oi.barcode, "
        "SUM(oi.quantity), SUM(oi.subtotal), SUM(oi.subtotal)/NULLIF(SUM(oi.quantity),0) "
        "FROM order_items oi "
        "JOIN valid_sales s ON oi.sale_id = s.sale_id "
        "WHERE s.sale_time >= ? AND s.sale_time <= ? "
        "GROUP BY oi.product_id, oi.product_name, oi.barcode "
        "ORDER BY SUM(oi.quantity) DESC");
    query.addBindValue(dateFrom + " 00:00:00");
    query.addBindValue(dateTo + " 23:59:59");

    if (!query.exec())
    {
        setErrorMessage(
            errorMessage,
            "查询销量排行失败："
                + query.lastError().text());
        return false;
    }

    std::vector<SalesRankingItem> result;

    while (query.next())
    {
        SalesRankingItem item;
        item.productId = query.value(0).toString();
        item.productName = query.value(1).toString();
        item.barcode = query.value(2).toString();
        item.totalQuantity = query.value(3).toInt();
        item.totalRevenue = query.value(4).toDouble();
        item.unitPrice = query.value(5).toDouble();
        result.push_back(item);
    }

    *ranking = std::move(result);
    return true;
}

bool StatisticsRepository::getTodaySalesStats(
    DailySalesStats *stats,
    QString *errorMessage)
{
    const QString today =
        QDateTime::currentDateTime().toString("yyyy-MM-dd");
    return getDailySalesStats(today, stats, errorMessage);
}

bool StatisticsRepository::getMonthToDateSalesStats(
    MonthlySalesStats *stats,
    QString *errorMessage)
{
    const QDate today = QDate::currentDate();
    return getMonthlySalesStats(
        today.year(),
        today.month(),
        stats,
        errorMessage);
}
