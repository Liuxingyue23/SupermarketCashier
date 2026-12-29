#pragma once
#include <QDate>
#include <QSet>
#include <QStringList>

struct Report {
    QString title;
    QStringList headers;
    QList<QStringList> rows;
    QString error;
    QSet<int> numericColumns;
};
namespace Reports {
enum Kind { Cash, Sales, Refunds, Ranking, Categories, Cashiers, Hours, Inventory, Slow, Warnings, Archive, Trend, Summary };
QStringList names();
Report read(Kind kind, QDate from, QDate to);
bool csv(const Report &data, const QString &path);
}
