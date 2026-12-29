#include "../data/history_repository.h"
#include "historydialog.h"
#include "../data/product_repository.h"
#include <QDateEdit>
#include <QDialog>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>

void showHistory(QWidget *parent, const User &user)
{
    if (!user.isEnabled()) return;
    QDialog dialog(parent);
    dialog.setWindowTitle("历史订单与库存流水");
    dialog.resize(980, 660);
    auto *layout = new QVBoxLayout(&dialog);
    auto *filters = new QHBoxLayout;
    layout->addLayout(filters);
    auto *from = new QDateEdit(QDate::currentDate().addDays(-6));
    auto *to = new QDateEdit(QDate::currentDate());
    auto *search = new QLineEdit;
    search->setPlaceholderText("订单号 / 流水中的商品编号或名称");
    auto *refresh = new QPushButton("查询");
    for (auto *date : {from, to})
    {
        date->setCalendarPopup(true);
        date->setDisplayFormat("yyyy-MM-dd");
        filters->addWidget(date);
    }
    filters->addWidget(search);
    filters->addWidget(refresh);
    auto *tabs = new QTabWidget;
    layout->addWidget(tabs);
    auto *orders = new QTableView(tabs);
    auto *log = new QTableView(tabs);
    tabs->addTab(orders, "销售订单");
    if (user.isAdministrator()) tabs->addTab(log, "库存流水");
    else log->hide();
    for (auto *table : {orders,log})
    {
        table->setModel(new QSqlQueryModel(table));
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table->horizontalHeader()->setStretchLastSection(true);
    }
    auto *preview = new QPlainTextEdit;
    preview->setReadOnly(true);
    layout->addWidget(preview);
    auto *actions = new QHBoxLayout;
    layout->addLayout(actions);
    auto *print = new QPushButton("重打小票");
    auto *refund = new QPushButton("整单退款并回补库存");
    actions->addStretch();
    actions->addWidget(print);
    actions->addWidget(refund);
    auto showReceipt = [&]() {
        preview->clear();
        print->setEnabled(false);
        refund->setEnabled(false);
        const int row = orders->currentIndex().row();
        if (row < 0) return;
        auto cell = [&](int column) { return orders->model()->index(row,column).data().toString(); };
        auto items = HistoryRepository::orderItems(cell(0));
        if (!items.exec()) { preview->setPlainText(items.lastError().text()); return; }
        QString text = "快乐购超市   #"+cell(0)+"   "+cell(1)+"   收银员 "+cell(2)+"   "+cell(6)+"\n";
        while (items.next())
            text += QString("%1    %2 × %3    %4 元\n").arg(items.value(0).toString(),
                items.value(1).toString(),items.value(2).toString(),items.value(3).toString());
        text += "合计 "+cell(3)+" 元    实收 "+cell(4)+" 元    找零 "+cell(5)+" 元";
        if (!cell(7).isEmpty()) text += "\n退款记录  "+cell(7);
        preview->setPlainText(text);
        print->setEnabled(true);
        refund->setEnabled(user.isAdministrator() && cell(6)=="已完成");
    };
    auto reload = [&]() {
        const bool sales = tabs->currentWidget()==orders;
        preview->setVisible(sales);
        print->setVisible(sales);
        refund->setVisible(sales && user.isAdministrator());
        if (from->date()>to->date())
        {
            QMessageBox::warning(&dialog,"日期错误","开始日期不能晚于结束日期");
            return;
        }
        auto q = HistoryRepository::history(sales,from->date(),to->date(),search->text().trimmed());
        auto *view = sales ? orders : log;
        auto *model = static_cast<QSqlQueryModel *>(view->model());
        model->clear();
        if (!q.exec()) { QMessageBox::warning(&dialog,"查询失败",q.lastError().text()); return; }
        model->setQuery(std::move(q));
        if (sales) { orders->selectRow(0); showReceipt(); }
    };
    QObject::connect(orders->selectionModel(), &QItemSelectionModel::currentRowChanged, &dialog, showReceipt);
    QObject::connect(refresh, &QPushButton::clicked, &dialog, reload);
    QObject::connect(search, &QLineEdit::returnPressed, &dialog, reload);
    QObject::connect(tabs, &QTabWidget::currentChanged, &dialog, reload);
    QObject::connect(print, &QPushButton::clicked, &dialog, [&]() {
        QPrinter printer;
        QPrintDialog printDialog(&printer, &dialog);
        if (printDialog.exec()==QDialog::Accepted) preview->print(&printer);
    });
    QObject::connect(refund, &QPushButton::clicked, &dialog, [&]() {
        const int row = orders->currentIndex().row();
        if (row < 0 || !user.isAdministrator()) return;
        const auto id = orders->model()->index(row,0).data().toLongLong();
        const auto amount = orders->model()->index(row,3).data().toString();
        bool ok;
        const auto reason = QInputDialog::getText(&dialog,"整单退款",
            QString("订单 #%1，金额 %2 元。仅登记退款并回补库存，款项需线下退回。\n输入退款原因后确认：")
                .arg(id).arg(amount),QLineEdit::Normal,{},&ok);
        if (!ok) return;
        QString error;
        if (!ProductRepository::refundSale(id,user,reason,&error))
            QMessageBox::warning(&dialog,"退款未完成",error);
        else
            QMessageBox::information(&dialog,"退款已登记","已回补库存，请核对线下退款。");
        reload();
    });
    reload();
    dialog.exec();
}
