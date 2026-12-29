#include <QCoreApplication>
#include <QDir>
#include <QSqlQuery>
#include <QDate>
#include "../src/data/product_repository.h"
#include <QTemporaryDir>
#include <QTextStream>

#include "../src/data/databasemanager.h"

namespace {

bool require(
    bool condition,
    const QString &message)
{
    if (!condition)
    {
        QTextStream(stderr)
            << "FAILED: " << message << Qt::endl;
        return false;
    }

    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);
    QTemporaryDir temporaryDirectory;

    if (!require(
            temporaryDirectory.isValid(),
            "无法创建临时测试目录。")
        || !require(
            QDir::setCurrent(temporaryDirectory.path()),
            "无法切换到临时测试目录。"))
    {
        return 1;
    }

    DatabaseManager &database =
        DatabaseManager::instance();

    if (application.arguments().contains("migration"))
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName("goods.db");
        if (!db.open()) return 1;
        QSqlQuery q(db);
        if (!q.exec("CREATE TABLE users(user_id INTEGER PRIMARY KEY, username TEXT UNIQUE, "
                    "password TEXT, role TEXT, status INTEGER)")
            || !q.exec("INSERT INTO users VALUES(1,'old','same','Administrator',1),"
                       "(2,'other','same','Cashier',1)")) return 1;
        db.close();
        User u;
        for (int i=0; i<2; ++i)
        {
            if (!database.initDatabase("goods.db")
                || !database.authenticateUser("old","same",u) || !u.isAdministrator()
                || !q.exec("SELECT COUNT(DISTINCT password),COUNT(*) FROM users WHERE password<>'same'")
                || !q.next() || q.value(0).toInt()!=2 || q.value(1).toInt()!=2) return 1;
            q.finish();
            database.closeDatabase();
        }
        QTextStream(stdout) << "PASS: password migration" << Qt::endl;
        return 0;
    }
    if (!require(
            database.initDatabase("goods.db"),
            database.lastError()))
    {
        return 1;
    }

    User admin;
    if (!require(database.needsSetup() && !database.setupAdmin("short")
                 && database.setupAdmin("admin-test") && !database.needsSetup()
                 && !database.setupAdmin("duplicate")
                 && database.authenticateUser("admin", "admin-test", admin)
                 && admin.isAdministrator() && admin.password().isEmpty()
                 && database.changePassword(admin, "changed-test")
                 && !database.authenticateUser("admin", "admin-test", admin)
                 && database.authenticateUser("admin", "changed-test", admin),
                 "首次设置和修改管理员密码失败"))
        return 1;
    QSqlQuery hash("SELECT password FROM users WHERE username='admin'");
    if (!require(hash.next() && hash.value(0).toString().startsWith("pbkdf2-sha256$"),
                 "密码应存储为带盐摘要")) return 1;
    hash.finish();

    const User newUser(
        0,
        "operator",
        "test1234",
        UserRole::Cashier,
        AccountStatus::Enabled);

    if (!require(
            database.addUser(newUser),
            database.lastError())
        || !require(
            !database.addUser(newUser),
            "重复用户名必须被拒绝。"))
    {
        return 1;
    }

    User operatorUser;

    if (!require(
            database.authenticateUser(
                "operator",
                "test1234",
                operatorUser),
            database.lastError())
        || !require(
            database.deleteUserByName("operator"),
            database.lastError())
        || !require(
            !database.authenticateUser(
                "operator",
                "test1234",
                operatorUser),
            "删除的用户不能继续登录。"))
    {
        return 1;
    }

    const Product product(
        "C001",
        "880000000001",
        "控制台商品",
        1290,
        8,
        2,
        ProductStatus::Active,
        "2026-07-13 15:30:00");

    if (!require(
            database.addProduct(product),
            database.lastError()))
    {
        return 1;
    }

    Product loadedById;
    Product loadedByBarcode;

    if (!require(
            database.getProductById(
                "C001",
                loadedById),
            database.lastError())
        || !require(
            database.getProductByBarcode(
                "880000000001",
                loadedByBarcode),
            database.lastError())
        || !require(
            loadedById.category() == "未分类"
                && loadedById.unit() == "件"
                && loadedById.status()
                    == ProductStatus::OnSale,
            "控制台商品必须映射到共享商品模型。"))
    {
        return 1;
    }

    if (Money::parse("0.29") != 29 || Money::parse("0.001") || Money::parse("-1")
        || database.addProduct(Product("bad","bad","bad","food","box",-1,-1,-1,ProductStatus::OnSale))) return 1;
    using Repo = ProductRepository;
    QString error;
    const auto date = QDate::currentDate().toString(Qt::ISODate);
    DailySalesStats stats;
    std::vector<SalesRankingItem> ranking;
    QSqlQuery q;
    if (!require(Repo::commitSaleWithRecord({{"C001","控制台商品",1290,2}},admin.userId(),2600,&error)
                 && !Repo::refundSale(1,User(),"无权限",&error)
                 && !Repo::refundSale(1,admin,"",&error)
                 && q.exec("CREATE TRIGGER fail_restore BEFORE UPDATE ON products "
                           "BEGIN SELECT RAISE(ABORT,'test'); END")
                 && !Repo::refundSale(1,admin,"失败测试",&error)
                 && q.exec("DROP TRIGGER fail_restore")
                 && Repo::getTodaySalesStats(&stats) && stats.orderCount==1
                 && Repo::refundSale(1,admin,"退货",&error)
                 && !Repo::refundSale(1,admin,"重复",&error)
                 && Repo::getTodaySalesStats(&stats) && stats.orderCount==0
                 && Repo::getSalesRanking(date,date,&ranking) && ranking.empty()
                 && Repo::getProductById("C001",&loadedById) && loadedById.stock()==8
                 && q.exec("SELECT COUNT(*) FROM stock_log WHERE product_id='C001'")
                 && q.next() && q.value(0).toInt()==3, "退款、回滚或库存流水异常 "+error))
        return 1;
    q.finish();
    if (!require(Repo::adjustStock("C001",8,9,"入库",&error)
                 && !Repo::adjustStock("C001",8,4,"过期库存",&error),
                 "过期库存不能覆盖最新库存")) return 1;

    if (!require(
            database.updateProductStock("C001", 5),
            database.lastError())
        || !require(
            database.getProductById(
                "C001",
                loadedById),
            database.lastError())
        || !require(
            loadedById.stock() == 5
                && !loadedById.updateTime().isEmpty(),
            "控制台库存修改必须同步库存和更新时间。")
        || !require(
            database.deleteProduct("C001"),
            database.lastError())
        || !require(
            database.getAllProducts().isEmpty(),
            "删除控制台商品后共享商品表应为空。"))
    {
        return 1;
    }

    if (!Repo::restoreProduct("C001",&error)
        || !Repo::commitSaleWithRecord({{"C001","控制台商品",1290,1}},admin.userId(),1290,&error)
        || !Repo::deleteProduct("C001",&error) || !Repo::refundSale(2,admin,"归档后退货",&error)
        || !Repo::restoreProduct("C001",&error)
        || !Repo::getProductById("C001",&loadedById) || loadedById.stock()!=5) return 1;

    QTextStream(stdout)
        << "PASS: DatabaseManager" << Qt::endl;
    return 0;
}
