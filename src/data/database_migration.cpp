#include "product_repository.h"

#include <QDateTime>
#include <QFileInfo>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariant>
#include <QtMath>

#include "sql_support.h"
using namespace SqlSupport;

bool executeSql(
    const QString &sql,
    QString *errorMessage)
{
    QSqlQuery query;

    if (!query.exec(sql))
    {
        setErrorMessage(
            errorMessage,
            "数据库初始化失败："
                + query.lastError().text());
        return false;
    }

    return true;
}

QHash<QString, bool> productColumns(
    QString *errorMessage)
{
    QHash<QString, bool> columns;
    QSqlQuery query("PRAGMA table_info(products)");

    if (query.lastError().isValid())
    {
        setErrorMessage(
            errorMessage,
            "无法读取商品表结构："
                + query.lastError().text());
        return {};
    }

    while (query.next())
    {
        columns.insert(
            query.value(1).toString(),
            true);
    }

    return columns;
}

// 迁移前先按旧表的实际列检查；在检查通过前不改写表或业务值。
static bool validateExistingProducts(QSqlDatabase &db, QString *error)
{
    if (!db.tables().contains("products",Qt::CaseInsensitive)) return true;
    const auto fields=db.record("products");
    for (const auto &key: QStringList{"id","name","price","quantity"}) {
        if (!fields.contains(key)) {
            setErrorMessage(error,"旧商品表缺少必要字段："+key+"。未执行升级。");
            return false;
        }
    }
    const QString warning=fields.contains("warning_stock") ? "warning_stock" : "0";
    const QString barcode=fields.contains("barcode") ? "coalesce(nullif(trim(barcode),''),id)" : "id";
    const QString status=fields.contains("status") ? "status" : "1";
    const QString archive=fields.contains("archived") ? "archived" : "0";
    const auto sql=QString(R"(
        WITH source AS (
          SELECT id,name,price,quantity,%1 AS warning,%2 AS code,%3 AS state,%4 AS archived_flag
          FROM products
        )
        SELECT id,name,price,quantity,warning,code,state,archived_flag,
          (typeof(price) NOT IN ('integer','real') OR price<=0 OR price>999999
           OR abs(price*100-round(price*100))>0.00001),
          (typeof(quantity)<>'integer' OR quantity NOT BETWEEN 0 AND 2147483647),
          (typeof(warning)<>'integer' OR warning NOT BETWEEN 0 AND 2147483647),
          (state IS NULL OR state NOT IN (0,1,2)),
          (archived_flag IS NULL OR archived_flag NOT IN (0,1))
        FROM source ORDER BY id
    )").arg(warning,barcode,status,archive);
    QSqlQuery q(db);
    if (!q.exec(sql)) {setErrorMessage(error,q.lastError().text());return false;}
    QHash<QString,QString> ids;
    QJsonArray errors;
    const QStringList reasons{"单价须为 0.01 至 999999.00 元且最多两位小数",
                              "库存应为非负整数","预警值应为非负整数","上架状态异常","归档标记异常"};
    while(q.next()) {
        QStringList issues;
        const auto id=q.value(0).toString();
        const auto code=q.value(5).toString();
        if (id.trimmed().isEmpty() || q.value(1).toString().trimmed().isEmpty())
            issues<<"商品编号或名称为空";
        if (ids.contains(code)) issues<<"条码与商品 "+ids.value(code)+" 重复";
        else ids.insert(code,id);
        for(int i=0;i<reasons.size();++i)
            if(q.value(8+i).toBool()) issues<<reasons[i];
        if (issues.isEmpty()) continue;
        QJsonObject entry;
        const QStringList keys{"id","name","price","quantity","warning_stock","barcode","status","archived"};
        for(int i=0;i<keys.size();++i) entry[keys[i]]=QJsonValue::fromVariant(q.value(i));
        entry["issues"]=QJsonArray::fromStringList(issues);
        errors.append(entry);
    }
    if(q.lastError().isValid()){setErrorMessage(error,q.lastError().text());return false;}
    if(errors.isEmpty()) return true;
    QString message=QString("发现 %1 条异常商品，已停止升级，未修改业务数据。请备份后核实并修正，再重新启动。").arg(errors.size());
    const auto first=errors.first().toObject();
    message+="\n首条编号 "+first["id"].toString()+"："+first["issues"].toArray().first().toString();
    const auto path=QFileInfo(db.databaseName()).dir().filePath(
        "migration-errors-"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".json");
    QSaveFile file(path);
    const auto bytes=QJsonDocument(errors).toJson();
    if(db.databaseName()!=":memory:" && file.open(QIODevice::WriteOnly)
        && file.write(bytes)==bytes.size() && file.commit())
        message+="\n完整报告："+QDir::toNativeSeparators(path);
    else message+="\n未能保存报告，请检查目录权限。";
    setErrorMessage(error,message);
    return false;
}

bool DatabaseMigration::initialize(QString *errorMessage)
{
    return initializeAtPath("goods.db", errorMessage);
}

bool DatabaseMigration::initializeAtPath(
    const QString &databasePath,
    QString *errorMessage)
{
    QSqlDatabase database;

    if (QSqlDatabase::contains())
    {
        database = QSqlDatabase::database();
    }
    else
    {
        database = QSqlDatabase::addDatabase("QSQLITE");
    }

    database.setConnectOptions("QSQLITE_BUSY_TIMEOUT=5000");
    database.setDatabaseName(databasePath);

    if (!database.open())
    {
        setErrorMessage(
            errorMessage,
            "无法连接商品数据库："
                + database.lastError().text());
        return false;
    }

    if (!validateExistingProducts(database,errorMessage)) return false;
    if (!executeSql("PRAGMA journal_mode=WAL",errorMessage)) return false;

    if (!executeSql(
            "CREATE TABLE IF NOT EXISTS products("
            "id TEXT PRIMARY KEY,"
            "barcode TEXT,"
            "name TEXT NOT NULL,"
            "category TEXT NOT NULL DEFAULT '未分类',"
            "unit TEXT NOT NULL DEFAULT '件',"
            "price REAL NOT NULL,"
            "quantity INTEGER NOT NULL DEFAULT 0,"
            "warning_stock INTEGER NOT NULL DEFAULT 0,"
            "status INTEGER NOT NULL DEFAULT 1,"
            "update_time TEXT NOT NULL DEFAULT '',"
            "image_path TEXT NOT NULL DEFAULT '')",
            errorMessage))
    {
        return false;
    }

    if (!executeSql(
            "CREATE TABLE IF NOT EXISTS app_metadata("
            "key TEXT PRIMARY KEY,"
            "value TEXT NOT NULL)",
            errorMessage))
    {
        return false;
    }

    if (!executeSql(
            "CREATE TABLE IF NOT EXISTS sales("
            "sale_id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "cashier_id INTEGER NOT NULL,"
            "total_amount REAL NOT NULL,"
            "paid_amount REAL NOT NULL,"
            "change_amount REAL NOT NULL,"
            "sale_time TEXT NOT NULL)",
            errorMessage))
    {
        return false;
    }

    if (!executeSql(
            "CREATE TABLE IF NOT EXISTS order_items("
            "item_id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "sale_id INTEGER NOT NULL,"
            "product_id TEXT NOT NULL,"
            "product_name TEXT NOT NULL,"
            "barcode TEXT NOT NULL,"
            "unit_price REAL NOT NULL,"
            "quantity INTEGER NOT NULL,"
            "subtotal REAL NOT NULL,"
            "FOREIGN KEY(sale_id) REFERENCES sales(sale_id))",
            errorMessage))
    {
        return false;
    }

    const QStringList ledgerSchema = {
        "CREATE TABLE IF NOT EXISTS terminal_requests(request_id TEXT PRIMARY KEY, cashier_id INTEGER NOT NULL,"
        "payload TEXT NOT NULL, sale_id INTEGER NOT NULL REFERENCES sales(sale_id))",
        "CREATE TABLE IF NOT EXISTS refunds(sale_id INTEGER PRIMARY KEY REFERENCES sales(sale_id),"
        "operator_id INTEGER NOT NULL, reason TEXT NOT NULL, refunded_at TEXT NOT NULL)",
        "CREATE VIEW IF NOT EXISTS valid_sales AS SELECT * FROM sales WHERE NOT EXISTS "
        "(SELECT 1 FROM refunds WHERE refunds.sale_id=sales.sale_id)",
        "CREATE INDEX IF NOT EXISTS sales_time_idx ON sales(sale_time)",
        "CREATE INDEX IF NOT EXISTS item_sale_idx ON order_items(sale_id)",
        "CREATE TABLE IF NOT EXISTS stock_log(seq INTEGER PRIMARY KEY, product_id TEXT, "
        "name TEXT, before_qty INTEGER, after_qty INTEGER, note TEXT, "
        "changed_at TEXT DEFAULT(datetime('now','localtime')))"
    };
    for (const auto &sql : ledgerSchema)
        if (!executeSql(sql, errorMessage)) return false;

    const QHash<QString, bool> columns =
        productColumns(errorMessage);

    if (columns.isEmpty())
    {
        return false;
    }

    const QList<QPair<QString, QString>> migrations = {
        {"archived", "ALTER TABLE products ADD COLUMN archived INTEGER NOT NULL DEFAULT 0 CHECK(archived IN (0,1))"},
        {"barcode", "ALTER TABLE products ADD COLUMN barcode TEXT"},
        {"category", "ALTER TABLE products ADD COLUMN category TEXT NOT NULL DEFAULT '未分类'"},
        {"unit", "ALTER TABLE products ADD COLUMN unit TEXT NOT NULL DEFAULT '件'"},
        {"warning_stock", "ALTER TABLE products ADD COLUMN warning_stock INTEGER NOT NULL DEFAULT 0"},
        {"status", "ALTER TABLE products ADD COLUMN status INTEGER NOT NULL DEFAULT 1"},
        {"update_time", "ALTER TABLE products ADD COLUMN update_time TEXT NOT NULL DEFAULT ''"},
        {"image_path", "ALTER TABLE products ADD COLUMN image_path TEXT NOT NULL DEFAULT ''"}
    };

    for (const auto &migration : migrations)
    {
        if (!columns.contains(migration.first)
            && !executeSql(migration.second, errorMessage))
        {
            return false;
        }
    }

    if (!executeSql(
            "UPDATE products SET barcode = id "
            "WHERE barcode IS NULL OR TRIM(barcode) = ''",
            errorMessage)
        || !executeSql(
            "UPDATE products SET category = '未分类' "
            "WHERE category IS NULL OR TRIM(category) = ''",
            errorMessage)
        || !executeSql(
            "UPDATE products SET unit = '件' "
            "WHERE unit IS NULL OR TRIM(unit) = ''",
            errorMessage)
        || !executeSql(
            "UPDATE products SET warning_stock = 0 "
            "WHERE warning_stock IS NULL OR warning_stock < 0",
            errorMessage)
        || !executeSql(
            "UPDATE products SET status = 1 "
            "WHERE status IS NULL OR status NOT IN (0, 1, 2)",
            errorMessage)
        || !executeSql(
            "CREATE UNIQUE INDEX IF NOT EXISTS "
            "products_barcode_unique "
            "ON products(barcode) "
            "WHERE barcode IS NOT NULL AND TRIM(barcode) <> ''",
            errorMessage))
    {
        return false;
    }

    // 触发器与商品变更处于同一事务，回滚时流水也会撤销。
    if (!executeSql("CREATE INDEX IF NOT EXISTS log_product_seq ON stock_log(product_id,seq)",errorMessage))
        return false;
    for (const auto &action : QStringList{"INSERT", "UPDATE OF price,quantity,warning_stock"})
    {
        const QString sql = "CREATE TRIGGER IF NOT EXISTS validate_" + action.section(' ',0,0)
            + " BEFORE " + action + " ON products WHEN NEW.price<=0 OR NEW.price>999999 "
              "OR abs(NEW.price*100-round(NEW.price*100))>0.00001 "
              "OR typeof(NEW.quantity)<>'integer' OR NEW.quantity NOT BETWEEN 0 AND 2147483647 "
              "OR typeof(NEW.warning_stock)<>'integer' OR NEW.warning_stock NOT BETWEEN 0 AND 2147483647 "
              "BEGIN SELECT RAISE(ABORT,'Invalid price or stock'); END";
        if (!executeSql(sql,errorMessage)) return false;
    }
    const QStringList triggers = {
        "CREATE TRIGGER IF NOT EXISTS archive_log AFTER UPDATE OF archived ON products "
        "WHEN NEW.archived<>OLD.archived BEGIN INSERT INTO stock_log(product_id,name,before_qty,after_qty,note) "
        "VALUES(NEW.id,NEW.name,OLD.quantity,NEW.quantity,CASE WHEN NEW.archived=1 THEN '归档' ELSE '恢复' END); END",
        "CREATE TRIGGER IF NOT EXISTS stock_insert AFTER INSERT ON products BEGIN "
        "INSERT INTO stock_log(product_id,name,before_qty,after_qty,note) "
        "VALUES(NEW.id,NEW.name,0,NEW.quantity,'新增/导入'); END",
        "CREATE TRIGGER IF NOT EXISTS stock_delete AFTER DELETE ON products BEGIN "
        "INSERT INTO stock_log(product_id,name,before_qty,after_qty,note) "
        "VALUES(OLD.id,OLD.name,OLD.quantity,0,'删除'); END",
        "CREATE TRIGGER IF NOT EXISTS stock_update AFTER UPDATE OF quantity ON products "
        "WHEN NEW.quantity<>OLD.quantity BEGIN "
        "INSERT INTO stock_log(product_id,name,before_qty,after_qty,note) "
        "VALUES(NEW.id,NEW.name,OLD.quantity,NEW.quantity,'库存调整'); END"
    };
    for (const auto &sql : triggers)
        if (!executeSql(sql, errorMessage)) return false;
    return true;
}

bool DatabaseMigration::importProductsFromDatabase(
    const QString &sourceDatabasePath,
    QString *errorMessage)
{
    if (!QFileInfo::exists(sourceDatabasePath))
    {
        setErrorMessage(
            errorMessage,
            "商品资源数据库不存在："
                + sourceDatabasePath);
        return false;
    }

    if (!ensureDatabaseOpen(errorMessage))
    {
        return false;
    }

    const QString resourceVersion =
        "product_resources_1001_1150_v1";
    QSqlQuery metadataQuery;
    metadataQuery.prepare(
        "SELECT value FROM app_metadata WHERE key = ?");
    metadataQuery.addBindValue(resourceVersion);

    if (!metadataQuery.exec())
    {
        setErrorMessage(
            errorMessage,
            "无法检查商品资源导入状态："
                + metadataQuery.lastError().text());
        return false;
    }

    if (metadataQuery.next())
    {
        return true;
    }

    struct ImportedProduct
    {
        QString id;
        QString name;
        QString category;
        double price;
        int quantity;
    };

    std::vector<ImportedProduct> importedProducts;
    const QString connectionName =
        "product_resource_import";

    if (QSqlDatabase::contains(connectionName))
    {
        QSqlDatabase::removeDatabase(connectionName);
    }

    {
        QSqlDatabase sourceDatabase =
            QSqlDatabase::addDatabase(
                "QSQLITE",
                connectionName);
        sourceDatabase.setDatabaseName(
            sourceDatabasePath);

        if (!sourceDatabase.open())
        {
            setErrorMessage(
                errorMessage,
                "无法打开商品资源数据库："
                    + sourceDatabase.lastError().text());
            sourceDatabase = QSqlDatabase();
            QSqlDatabase::removeDatabase(connectionName);
            return false;
        }

        QSqlQuery sourceQuery(sourceDatabase);

        const auto fields=sourceDatabase.record("products");
        const QString categoryColumn=fields.contains("category") ? "category" : "'未分类'";
        if (!sourceQuery.exec("SELECT id,name,price,quantity," + categoryColumn +
                              " FROM products ORDER BY id"))
        {
            setErrorMessage(
                errorMessage,
                "无法读取商品资源数据库："
                    + sourceQuery.lastError().text());
            sourceQuery.finish();
            sourceDatabase.close();
            sourceDatabase = QSqlDatabase();
            QSqlDatabase::removeDatabase(connectionName);
            return false;
        }

        while (sourceQuery.next())
        {
            ImportedProduct product;
            product.id =
                sourceQuery.value(0).toString().trimmed();
            product.name =
                sourceQuery.value(1).toString();
            product.price =
                sourceQuery.value(2).toDouble();
            product.quantity =
                sourceQuery.value(3).toInt();

            product.category=sourceQuery.value(4).toString().trimmed();
            if(product.category.isEmpty()) product.category="未分类";
            if (!product.id.isEmpty())
            {
                importedProducts.push_back(product);
            }
        }

        sourceQuery.finish();
        sourceDatabase.close();
    }

    QSqlDatabase::removeDatabase(connectionName);

    QSqlDatabase database = QSqlDatabase::database();

    if (!database.transaction())
    {
        setErrorMessage(
            errorMessage,
            "无法开始商品资源导入事务："
                + database.lastError().text());
        return false;
    }

    QSqlQuery insertQuery(database);
    insertQuery.prepare(
        "INSERT OR IGNORE INTO products("
        "id, barcode, name, category, unit, price, "
        "quantity, warning_stock, status, update_time, image_path) "
        "VALUES(?, ?, ?, ?, '件', ?, ?, 0, 1, '', ?)");
    QSqlQuery imagePathQuery(database);
    imagePathQuery.prepare(
        "UPDATE products SET image_path = ? "
        "WHERE id = ? "
        "AND (image_path IS NULL OR TRIM(image_path) = '')");

    for (const ImportedProduct &product : importedProducts)
    {
        insertQuery.bindValue(0, product.id);
        insertQuery.bindValue(1, product.id);
        insertQuery.bindValue(2, product.name);
        insertQuery.bindValue(3, product.category);
        insertQuery.bindValue(4, product.price);
        insertQuery.bindValue(5, product.quantity);
        insertQuery.bindValue(
            6,
            "images/products/"
                + product.id
                + ".png");

        if (!insertQuery.exec())
        {
            return rollbackWithError(
                database,
                errorMessage,
                "导入商品“" + product.id + "”失败："
                    + insertQuery.lastError().text());
        }

        imagePathQuery.bindValue(
            0,
            "images/products/"
                + product.id
                + ".png");
        imagePathQuery.bindValue(1, product.id);

        if (!imagePathQuery.exec())
        {
            return rollbackWithError(
                database,
                errorMessage,
                "关联商品“" + product.id + "”图片失败："
                    + imagePathQuery.lastError().text());
        }
    }

    QSqlQuery markImportedQuery(database);
    markImportedQuery.prepare(
        "INSERT INTO app_metadata(key, value) VALUES(?, ?)");
    markImportedQuery.addBindValue(resourceVersion);
    markImportedQuery.addBindValue(
        QDateTime::currentDateTime().toString(
            Qt::ISODate));

    if (!markImportedQuery.exec())
    {
        return rollbackWithError(
            database,
            errorMessage,
            "无法记录商品资源导入状态："
                + markImportedQuery.lastError().text());
    }

    if (!database.commit())
    {
        return rollbackWithError(
            database,
            errorMessage,
            "无法提交商品资源导入事务："
                + database.lastError().text());
    }

    return true;
}
