#include "shoppingcart.h"
#include <algorithm>

bool calculateTotal(const QVector<SaleLine> &lines, qint64 &totalInCent)
{
    totalInCent = 0;
    for (const auto &line : lines)
    {
        if (line.quantity <= 0 || line.priceInCent < 0
            || line.priceInCent > (maxPaymentInCent - totalInCent) / line.quantity)
            return false;
        totalInCent += line.priceInCent * line.quantity;
    }
    return !lines.isEmpty();
}

QString ShoppingCart::add(const SaleLine &item, int stock)
{
    auto next = active;
    auto it = std::find_if(next.begin(), next.end(), [&](const SaleLine &line) {
        return line.id == item.id;
    });
    if (item.quantity <= 0 || stock < item.quantity
        || (it != next.end() && it->quantity > stock - item.quantity))
        return "商品库存不足。";
    if (it == next.end())
        next.append(item);
    else if (it->priceInCent != item.priceInCent || it->name != item.name)
        return "商品已变更，请删除后重新添加。";
    else
        it->quantity += item.quantity;
    qint64 total;
    if (!calculateTotal(next, total)) return "单价无效或订单超过收款上限。";
    active.swap(next);
    return {};
}

QString ShoppingCart::toggleHold()
{
    if (!held.isEmpty() && !active.isEmpty())
        return "请先结算或清空当前购物车，再恢复挂单。";
    if (held.isEmpty() && active.isEmpty())
        return "购物车为空，没有可以挂起的商品。";
    active.swap(held);
    return {};
}
