#include "reports.h"
#include <QSaveFile>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>

QStringList Reports::names()
{
    return {"每日收支","销售明细","退款记录","商品排行","品类占比","收银员业绩","时段分析",
            "当前库存","滞销与周转","库存预警","已归档","销售趋势","环比"};
}

Report Reports::read(Kind kind, QDate from, QDate to)
{
    Report result;
    result.title=names().value(kind);
    if (!from.isValid() || !to.isValid() || from>to) {
        result.error="日期范围无效";
        return result;
    }
    // 仅使用 QDate 生成边界；日报按资金发生日，经营分析按有效订单日。
    const QString period=" BETWEEN '"+from.toString(Qt::ISODate)+" 00:00:00' AND '"+
                         to.toString(Qt::ISODate)+" 23:59:59'";
    const QString effective=" FROM valid_sales s JOIN order_items i USING(sale_id) WHERE s.sale_time"+period;
    QString sql;
    switch(kind) {
    case Cash:
        sql="WITH flows AS (SELECT date(sale_time) AS d,total_amount AS incoming,0 AS outgoing FROM sales WHERE sale_time"+period+
            " UNION ALL SELECT date(refunded_at),0,total_amount FROM refunds JOIN sales USING(sale_id) WHERE refunded_at"+period+
            ") SELECT d AS 日期,printf('%.2f',sum(incoming)) AS 销售收入,printf('%.2f',sum(outgoing)) AS 退款,"
            "printf('%.2f',sum(incoming-outgoing)) AS 净流入 FROM flows GROUP BY d ORDER BY d DESC";
        break;
    case Sales:
        sql="SELECT s.sale_id AS 单号,s.sale_time AS 时间,s.cashier_id AS 收银员,i.product_name AS 商品,"
            "i.quantity AS 数量,printf('%.2f',i.unit_price) AS 单价,printf('%.2f',i.subtotal) AS 小计,"
            "CASE WHEN r.sale_id IS NULL THEN '有效' ELSE '已退款' END AS 状态 FROM sales s "
            "JOIN order_items i USING(sale_id) LEFT JOIN refunds r USING(sale_id) WHERE s.sale_time"+period+
            " ORDER BY s.sale_id DESC,i.item_id";
        break;
    case Refunds:
        sql="SELECT sale_id AS 单号,sale_time AS 销售时间,refunded_at AS 退款时间,operator_id AS 经办人,"
            "printf('%.2f',total_amount) AS 退款金额,reason AS 原因 FROM refunds JOIN sales USING(sale_id) "
            "WHERE refunded_at"+period+" ORDER BY refunded_at DESC";
        break;
    case Ranking:
        sql="SELECT i.product_id AS 编号,i.product_name AS 商品,SUM(i.quantity) AS 销量,"
            "printf('%.2f',SUM(i.subtotal)/SUM(i.quantity)) AS 加权均价,printf('%.2f',SUM(i.subtotal)) AS 销售额"+
            effective+" GROUP BY i.product_id,i.product_name ORDER BY 3 DESC,1";
        break;
    case Categories:
        sql="WITH c AS (SELECT COALESCE(p.category,'未分类') AS cat,SUM(i.subtotal) AS amt "
            "FROM valid_sales s JOIN order_items i USING(sale_id) LEFT JOIN products p ON p.id=i.product_id WHERE s.sale_time"+
            period+" GROUP BY 1) SELECT cat AS 品类,printf('%.2f',amt) AS 销售额,"
            "printf('%.1f%%',amt*100/(SELECT SUM(amt) FROM c)) AS 占比 FROM c ORDER BY amt DESC";
        break;
    case Cashiers:
    case Hours:
        sql=QString("SELECT ")+(kind==Hours?"substr(sale_time,12,2)||':00' AS 小时":"cashier_id AS 收银员")+
            ",COUNT(*) AS 单量,printf('%.2f',SUM(total_amount)) AS 销售额,printf('%.2f',AVG(total_amount)) AS 客单价 "
            "FROM valid_sales WHERE sale_time"+period+" GROUP BY 1 ORDER BY SUM(total_amount) DESC";
        break;
    case Inventory:
    case Warnings:
    case Archive:
        sql=QString("SELECT id AS 编号,barcode AS 条码,name AS 商品,category AS 类别,printf('%.2f',price) AS 单价,"
            "quantity AS 库存,warning_stock AS 预警值 FROM products WHERE archived=")+(kind==Archive?"1":"0")+
            (kind==Warnings?" AND quantity<=warning_stock":"")+" ORDER BY quantity,id";
        break;
    case Slow:
        sql="WITH sold AS (SELECT i.product_id AS id,sum(i.quantity) AS units"+effective+
            " GROUP BY 1), balances AS (SELECT id,name,COALESCE((SELECT after_qty FROM stock_log WHERE product_id=p.id "
            "AND changed_at<'"+from.toString(Qt::ISODate)+" 00:00:00' ORDER BY seq DESC LIMIT 1),"
            "(SELECT before_qty FROM stock_log WHERE product_id=p.id ORDER BY seq LIMIT 1),quantity) AS opening,"
            "COALESCE((SELECT after_qty FROM stock_log WHERE product_id=p.id AND changed_at<='"+to.toString(Qt::ISODate)+
            " 23:59:59' ORDER BY seq DESC LIMIT 1),(SELECT before_qty FROM stock_log WHERE product_id=p.id ORDER BY seq LIMIT 1),quantity) AS closing "
            "FROM products p WHERE archived=0) SELECT id AS 编号,name AS 商品,ifnull(units,0) AS 销量,opening AS 期初,"
            "closing AS 期末,CASE WHEN opening+closing=0 THEN '—' ELSE printf('%.2f',ifnull(units,0)*2.0/(opening+closing)) END AS 周转次数 "
            "FROM balances LEFT JOIN sold USING(id) ORDER BY 3,5 DESC";
        break;
    case Trend:
        sql="SELECT date(sale_time) AS 日期,ROUND(SUM(total_amount)*100) AS 分 FROM valid_sales WHERE sale_time"+
            period+" GROUP BY 1 ORDER BY 1 DESC";
        break;
    case Summary:
        sql="SELECT COALESCE(ROUND(SUM(i.subtotal)*100),0) AS 销售分,COALESCE(SUM(i.quantity),0) AS 销量,"
            "COUNT(DISTINCT s.sale_id) AS 单量"+effective;
        break;
    }
    // 数值列由固定报表结构决定。商品名、条码、原因等文本永远走文本保护。
    switch (kind) {
    case Cash: result.numericColumns={1,2,3}; break;
    case Sales: result.numericColumns={4,5,6}; break;
    case Refunds: result.numericColumns={4}; break;
    case Ranking: result.numericColumns={2,3,4}; break;
    case Categories: result.numericColumns={1}; break;
    case Cashiers: case Hours: result.numericColumns={1,2,3}; break;
    case Inventory: case Warnings: case Archive: result.numericColumns={4,5,6}; break;
    case Slow: result.numericColumns={2,3,4,5}; break;
    case Trend: result.numericColumns={1}; break;
    case Summary: result.numericColumns={0,1,2}; break;
    }
    QSqlQuery q;
    if (!q.exec(sql)) { result.error=q.lastError().text(); return result; }
    const auto record=q.record();
    for (int i=0; i<record.count(); ++i) result.headers << record.fieldName(i);
    while(q.next()) {
        QStringList row;
        for(int i=0;i<record.count();++i) row<<q.value(i).toString();
        result.rows.append(row);
    }
    if (q.lastError().isValid()) result.error=q.lastError().text();
    return result;
}

bool Reports::csv(const Report &data, const QString &path)
{
    QSaveFile f(path);
    if (!data.error.isEmpty() || !f.open(QIODevice::WriteOnly)) return false;
    f.write("\xef\xbb\xbf");
    static const QRegularExpression number(R"(^-?[0-9]+(?:[.][0-9]+)?$)");
    auto write=[&](QStringList row, bool header) {
        for (int i=0; i<row.size(); ++i) {
            auto &cell=row[i];
            if (!header && data.numericColumns.contains(i) && number.match(cell).hasMatch())
                continue;
            const auto trimmed=cell.trimmed();
            if (!trimmed.isEmpty() && QString("=+-@").contains(trimmed.front()))
                cell.prepend("'");
            cell.replace("\"","\"\"");
            cell="\""+cell+"\"";
        }
        f.write((row.join(',')+"\r\n").toUtf8());
    };
    write(data.headers,true);
    for (const auto &row:data.rows) write(row,false);
    return f.commit();
}
