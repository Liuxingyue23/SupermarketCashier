#pragma once
#include "../data/reports.h"
class QWidget;
void showDashboard(QWidget *parent);
bool exportPdf(const Report &report, const QString &path, QDate from, QDate to);
