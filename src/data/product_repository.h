#ifndef PRODUCT_REPOSITORY_H
#define PRODUCT_REPOSITORY_H

#include <QHash>
#include <QVector>
#include <QString>

#include <vector>

#include "../models/product.h"
#include "../models/shoppingcart.h"
#include "../models/user.h"

struct DailySalesStats
{
    QString date;
    int orderCount;
    double totalAmount;
    double averageOrder;
};

struct MonthlySalesStats
{
    QString month;
    int orderCount;
    double totalAmount;
    double averageOrder;
    int cashierCount;
};

struct SalesRankingItem
{
    QString productId;
    QString productName;
    QString barcode;
    int totalQuantity;
    double totalRevenue;
    double unitPrice;
};

class DatabaseMigration
{
public:
    static bool initialize(QString *errorMessage = nullptr);

    static bool initializeAtPath(
        const QString &databasePath,
        QString *errorMessage = nullptr);

    static bool importProductsFromDatabase(
        const QString &sourceDatabasePath,
        QString *errorMessage = nullptr);
};

class InventoryRepository
{
public:
    static bool updateStock(
        const QString &productId,
        int stock,
        QString *errorMessage = nullptr);

    static bool updateWarningStock(
        const QString &productId,
        int warningStock,
        QString *errorMessage = nullptr);

    static bool updateStocks(
        const QHash<QString, int> &stockByProductId,
        QString *errorMessage = nullptr);

    static bool adjustStock(const QString &id, int before, int after,
                            const QString &note, QString *errorMessage);
};

class OrderRepository
{
public:
    static bool commitSale(
        const QHash<QString, int> &quantityByProductId,
        QString *errorMessage = nullptr);

    static bool commitSaleWithRecord(
        const QVector<SaleLine> &lines,
        int cashierId,
        qint64 paidInCent,
        QString *errorMessage = nullptr, qint64 *orderId = nullptr,
        const QString &requestId = {}, const QString &payload = {}, int revision = -1);

    static bool refundSale(qint64 saleId, const User &admin, const QString &reason,
                           QString *errorMessage = nullptr);
};

class StatisticsRepository
{
public:
    static bool getDailySalesStats(
        const QString &date,
        DailySalesStats *stats,
        QString *errorMessage = nullptr);

    static bool getSalesStatsForRange(
        const QString &dateFrom,
        const QString &dateTo,
        DailySalesStats *stats,
        QString *errorMessage = nullptr);

    static bool getMonthlySalesStats(
        int year,
        int month,
        MonthlySalesStats *stats,
        QString *errorMessage = nullptr);

    static bool getSalesRanking(
        const QString &dateFrom,
        const QString &dateTo,
        std::vector<SalesRankingItem> *ranking,
        QString *errorMessage = nullptr);

    static bool getTodaySalesStats(
        DailySalesStats *stats,
        QString *errorMessage = nullptr);

    static bool getMonthToDateSalesStats(
        MonthlySalesStats *stats,
        QString *errorMessage = nullptr);
};

// 兼容原有入口；新模块直接调用各领域仓储。
class ProductRepository : public DatabaseMigration, public InventoryRepository,
                          public OrderRepository, public StatisticsRepository
{
public:
    static bool loadAllProducts(
        std::vector<Product> *products,
        QString *errorMessage = nullptr);

    static bool loadOnSaleProducts(
        std::vector<Product> *products,
        QString *errorMessage = nullptr);

    static bool getProductById(
        const QString &productId,
        Product *product,
        QString *errorMessage = nullptr);

    static bool insertProduct(
        const Product &product,
        QString *errorMessage = nullptr);

    static bool restoreProduct(const QString &id, QString *error);

    static bool deleteProduct(
        const QString &productId,
        QString *errorMessage = nullptr);
};
#endif
