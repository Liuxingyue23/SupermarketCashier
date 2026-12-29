#include "checkoutservice.h"
#include "../data/product_repository.h"
#include <QDateTime>

QString CheckoutService::money(qint64 cents)
{
    return Money::format(cents);
}

bool CheckoutService::checkout(const ShoppingCart &cart, const User &user, qint64 paid,
                               QString &receipt, QString &error)
{
    qint64 total;
    if (!user.isEnabled() || !calculateTotal(cart.lines(), total))
    {
        error = "请登录并添加有效商品";
        return false;
    }
    qint64 orderId=0;
    if (!OrderRepository::commitSaleWithRecord(cart.lines(), user.userId(), paid, &error, &orderId, {}, {}, user.revision()))
        return false;
    //生成收银小票
    receipt.clear();
    receipt.append("==============================\n");
    receipt.append("             🛒 快乐购超市 收银小票\n");
    receipt.append("==============================\n");
    receipt.append(QString("订单 #%1    收银员 %2\n").arg(orderId).arg(user.username()));
    receipt.append("时间：" + QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss") + "\n");
    receipt.append("----------------------------\n");
    receipt.append("商品名称    数量  单价   小计\n");
    receipt.append("----------------------------\n");

    for (const auto &line : cart.lines())
    {
        receipt.append(QString("%1  x%2  %3  %4\n")
            .arg(line.name.leftJustified(8, ' '))
            .arg(line.quantity, 3)
            .arg(money(line.priceInCent), 6)
            .arg(money(line.priceInCent * line.quantity), 7));
    }

    receipt.append("----------------------------\n");
    receipt.append(QString("合计：     %1 元\n").arg(money(total)));
    receipt.append(QString("实收：     %1 元\n").arg(money(paid)));
    receipt.append(QString("找零：     %1 元\n").arg(money(paid - total)));
    receipt.append("==============================\n");
    receipt.append("       谢谢惠顾，欢迎下次光临   \n");

    return true;
}
