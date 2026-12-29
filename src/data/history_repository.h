#pragma once
#include <QSqlQuery>
#include <QDate>

namespace HistoryRepository {
QSqlQuery orderItems(const QString &id);
QSqlQuery history(bool sales,QDate from,QDate to,const QString &keyword);
}
