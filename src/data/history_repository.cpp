#include "history_repository.h"
#include <QVariant>

QSqlQuery HistoryRepository::orderItems(const QString &id)
{
    QSqlQuery items;
    items.prepare("SELECT product_name,quantity,printf('%.2f',unit_price),printf('%.2f',subtotal) "
              "FROM order_items WHERE sale_id=? ORDER BY item_id");
    items.addBindValue(id);
    return items;
}

QSqlQuery HistoryRepository::history(bool sales,QDate from,QDate to,const QString &keyword)
{
    QSqlQuery q;
    q.prepare(sales ?
        "SELECT s.sale_id AS 单号,s.sale_time AS 时间,s.cashier_id AS 收银员,"
        "printf('%.2f',s.total_amount) AS 合计,printf('%.2f',s.paid_amount) AS 实收,"
        "printf('%.2f',s.change_amount) AS 找零,"
        "CASE WHEN r.sale_id IS NULL THEN '已完成' ELSE '已退款' END AS 状态,"
        "r.refunded_at || ' · 操作员 ' || r.operator_id || ' · ' || r.reason AS 退款信息 "
        "FROM sales s LEFT JOIN refunds r ON r.sale_id=s.sale_id "
        "WHERE sale_time BETWEEN ? AND ? AND (?='' OR s.sale_id=?) ORDER BY s.sale_id DESC"
        : "SELECT changed_at AS 时间,product_id AS 编号,name AS 商品,before_qty AS 原库存,"
          "after_qty-before_qty AS 变动,after_qty AS 结存,note AS 说明 FROM stock_log "
          "WHERE changed_at BETWEEN ? AND ? AND (instr(product_id,?) OR instr(name,?)) ORDER BY seq DESC");
    q.addBindValue(from.toString(Qt::ISODate)+" 00:00:00");
    q.addBindValue(to.toString(Qt::ISODate)+" 23:59:59");

    q.addBindValue(keyword.isEmpty() ? QStringLiteral("") : keyword);
    q.addBindValue(keyword.isEmpty() ? QStringLiteral("") : keyword);
    return q;
}
