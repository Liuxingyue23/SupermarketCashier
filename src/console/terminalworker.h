#pragma once
#include "../data/databasemanager.h"
#include "../data/product_repository.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSqlQuery>
#include <iostream>

// 仅由本机网关调用。用户凭据从 stdin 接收，避免进入命令行和进程列表。
inline QJsonObject terminalRequest(const QJsonObject &request, const QString &path)
{
    const auto op=request["op"].toString();
    if (op=="login") {
        auto &db=DatabaseManager::instance();
        User user;
        if (!db.initDatabase(path) || !db.authenticateUser(request["username"].toString(),
                request["password"].toString(),user))
            return {{"error","账号或密码无效，请先在桌面端完成初始化"}};
        return {{"id",user.userId()},{"username",user.username()},{"revision",user.revision()}};
    }
    auto db=QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(path);
    db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=5000");
    if(!db.open()) return {{"error","数据库不可用"}};
    const int id=request["id"].toInt();
    QSqlQuery auth(db);
    auth.prepare("SELECT 1 FROM users WHERE user_id=? AND username=? AND status=1 AND session_revision=?");
    auth.addBindValue(id);
    auth.addBindValue(request["username"].toString());
    const int revision=request["revision"].toInt(-1);
    auth.addBindValue(revision);
    if (!auth.exec() || !auth.next()) return {{"expired",true},{"error","账号已变化，请重新登录"}};
    auth.finish();
    if (op=="products") {
        std::vector<Product> products;
        QString error;
        if(!ProductRepository::loadOnSaleProducts(&products,&error)) return {{"error","商品查询失败"}};
        QJsonArray rows;
        for(const auto &p:products)
            rows.append(QJsonObject{{"id",p.productId()},{"name",p.name()},{"code",p.barcode()},
                                    {"cents",p.priceInCent()},{"stock",p.stock()}});
        return {{"products",rows}};
    }
    if (op!="checkout") return {{"error","未知操作"}};
    const auto key=request["key"].toString();
    const auto items=request["items"].toArray();
    const auto paid=request["paid"].toInt(-1);
    if (items.size()>200 || key.size()!=36) return {{"error","无效订单"}};
    QVector<SaleLine> lines;
    for(const QJsonValue item:items)
        lines.append(SaleLine{item.toObject()["id"].toString(),item.toObject()["name"].toString(),
                             item.toObject()["cents"].toInt(-1),item.toObject()["qty"].toInt(-1)});
    qint64 total=0, sale=0;
    QString error;
    const QString payload=QString::fromUtf8(QJsonDocument(items).toJson(QJsonDocument::Compact))
                          +":"+QString::number(paid);
    if(!calculateTotal(lines,total)) return {{"error","购物车无效"}};
    if(!OrderRepository::commitSaleWithRecord(lines,id,paid,&error,&sale,key,payload,revision))
        return {{"error",error}};
    return {{"order",sale},{"total",total},{"change",paid-total}};
}

inline int terminalWorker(const QString &path)
{
    std::string input;
    if (!std::getline(std::cin,input)) return 1;
    const auto req=QJsonDocument::fromJson(QByteArray::fromStdString(input)).object();
    const auto out=terminalRequest(req,path);
    std::cout<<QJsonDocument(out).toJson(QJsonDocument::Compact).toStdString()<<std::endl;
    return 0;
}
