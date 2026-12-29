#pragma once
#include <QString>
#include "money.h"
#include <QVector>

struct SaleLine
{
    QString id;
    QString name;
    qint64 priceInCent;
    int quantity;
};

// 与收款输入框的 999999.00 元上限一致。
inline constexpr qint64 maxPaymentInCent = Money::limit;
bool calculateTotal(const QVector<SaleLine> &lines, qint64 &totalInCent);

class ShoppingCart
{
public:
    QString add(const SaleLine &item, int stock);
    QString toggleHold();
    void decrement(int index) { if (--active[index].quantity == 0) removeAt(index); }
    void removeAt(int index) { active.removeAt(index); }
    void clear() { active.clear(); }
    void reset() { active.clear(); held.clear(); }
    bool hasHeld() const { return !held.isEmpty(); }
    const QVector<SaleLine> &lines() const { return active; }

private:
    QVector<SaleLine> active, held;
};
