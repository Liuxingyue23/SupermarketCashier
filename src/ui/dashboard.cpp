#include "dashboard.h"
#include "../data/product_repository.h"
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPdfWriter>
#include <QPushButton>
#include <QSaveFile>
#include <QTableWidget>
#include <QTextDocument>
#include <QVBoxLayout>

bool exportPdf(const Report &report, const QString &path, QDate from, QDate to)
{
    QSaveFile file(path);
    if (!report.error.isEmpty() || !file.open(QIODevice::WriteOnly)) return false;
    {
        QPdfWriter writer(&file);
        writer.setResolution(96);
        writer.setPageOrientation(QPageLayout::Landscape);
        writer.setTitle(report.title);
        QTextDocument doc;
        QString html="<h2 style='color:#12584b'>快乐购 · "+report.title+"</h2><p>"+
            from.toString(Qt::ISODate)+" — "+to.toString(Qt::ISODate)+"　金额单位：元</p>"
            "<table width='100%' cellspacing='0' cellpadding='6' border='1' style='border-collapse:collapse'><thead><tr bgcolor='#dbf0e9'>";
        for (const auto &h:report.headers) html+="<th>"+h.toHtmlEscaped()+"</th>";
        html+="</tr></thead>";
        for (const auto &row:report.rows) {
            html+="<tr>";
            for (auto value:row) html+="<td>"+value.toHtmlEscaped()+"</td>";
            html+="</tr>";
        }
        doc.setHtml(html+"</table>");
        doc.print(&writer);
    }
    return file.size()>0 && file.commit();
}

void showDashboard(QWidget *parent)
{
    QDialog d(parent);
    d.setWindowTitle("经营看板 · 报表中心");
    d.resize(1030,660);
    auto *layout=new QVBoxLayout(&d);
    auto *filter=new QHBoxLayout;
    layout->addLayout(filter);
    auto *type=new QComboBox;
    type->addItems(Reports::names().mid(0,Reports::Archive+1));
    filter->addWidget(type);
    const auto today=QDate::currentDate();
    auto *from=new QDateEdit(today.addDays(-6)), *to=new QDateEdit(today);
    for (auto *date:{from,to}) {
        date->setCalendarPopup(true);
        date->setDisplayFormat("yyyy-MM-dd");
        filter->addWidget(date);
    }
    auto button=[&](const QString &name){ auto *b=new QPushButton(name); filter->addWidget(b); return b; };
    auto *refresh=button("刷新"), *restore=button("恢复选中商品"), *csv=button("导出 CSV"), *pdf=button("导出 PDF");
    auto *cards=new QHBoxLayout;
    layout->addLayout(cards);
    QList<QLabel*> labels;
    for (int i=0;i<4;++i) {
        auto *l=new QLabel;
        l->setStyleSheet("background:#143b38;color:white;border-radius:9px;padding:15px");
        cards->addWidget(l,1);
        labels<<l;
    }
    auto *note=new QLabel;
    layout->addWidget(note);
    auto *table=new QTableWidget;
    layout->addWidget(table);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setAlternatingRowColors(true);
    Report data;
    auto reload=[&]() {
        table->clear();
        table->setRowCount(0);
        csv->setEnabled(false);
        pdf->setEnabled(false);
        const auto kind=Reports::Kind(type->currentIndex());
        restore->setVisible(kind==Reports::Archive);
        const auto a=from->date(), b=to->date();
        for(auto *l:labels) l->clear();
        data=Reports::read(kind,a,b);
        if(!data.error.isEmpty()) {note->setText(data.error); return;}
        const auto current=Reports::read(Reports::Summary,a,b);
        const auto prior=Reports::read(Reports::Summary,a.addDays(-a.daysTo(b)-1),a.addDays(-1));
        const auto cash=Reports::read(Reports::Cash,a,b);
        if(current.rows.isEmpty() || prior.rows.isEmpty() || !cash.error.isEmpty()) {
            note->setText("汇总读取失败，请检查日期及数据库"); return;
        }
        const auto now=current.rows.first(), prev=prior.rows.first();
        auto delta=[&](int i) {
            if(prev[i].toDouble()==0) return QString("上期无基数");
            return QString("环比 %1%").arg((now[i].toDouble()/prev[i].toDouble()-1)*100,0,'f',1);
        };
        qint64 refunds=0, net=0;
        for (const auto &row:cash.rows) {
            refunds+=qRound64(row[2].toDouble()*100);
            net+=qRound64(row[3].toDouble()*100);
        }
        auto card=[&](int i,QString title,QString value,QString detail) {
            labels[i]->setText(title+"<br><span style='font-size:22px'><b>"+value+"</b></span><br>"+detail);
        };
        card(0,"有效销售额","¥"+Money::format(now[0].toLongLong()),delta(0));
        card(1,"销售件数",now[1],delta(1));
        card(2,"有效订单",now[2],"客单价 ¥"+Money::format(qRound64(now[0].toDouble()/qMax(1,now[2].toInt()))));
        card(3,"期间净流入","¥"+Money::format(net),"实际退款 ¥"+Money::format(refunds));
        note->setText(kind==Reports::Slow ? "按销量升序，周转次数为销量除以期初期末平均库存。缺少历史流水时为估计值。" :
            kind==Reports::Inventory || kind==Reports::Warnings || kind==Reports::Archive ?
            "下表为当前库存快照，不受日期筛选影响。上方数字按所选日期计算。" :
            "环比对照前一等长时段。有效销售剔除已退款订单，收支按实际发生日计算。");
        table->setColumnCount(data.headers.size());
        table->setHorizontalHeaderLabels(data.headers);
        table->setRowCount(data.rows.size());
        for(int i=0;i<data.rows.size();++i)
            for(int j=0;j<data.headers.size();++j)
                table->setItem(i,j,new QTableWidgetItem(data.rows[i][j]));
        csv->setEnabled(true);
        pdf->setEnabled(true);
    };
    QObject::connect(type,&QComboBox::currentIndexChanged,&d,reload);
    for(auto *date:{from,to}) QObject::connect(date,&QDateEdit::dateChanged,&d,reload);
    QObject::connect(refresh,&QPushButton::clicked,&d,reload);
    QObject::connect(restore,&QPushButton::clicked,&d,[&](){
        const int row=table->currentRow();
        if(row<0) {note->setText("请先选中已归档商品"); return;}
        QString error;
        if (!ProductRepository::restoreProduct(data.rows[row][0],&error))
            QMessageBox::warning(&d,"恢复失败",error);
        reload();
    });
    for(auto *b:{csv,pdf}) QObject::connect(b,&QPushButton::clicked,&d,[&,b](){
        const bool text=b==csv;
        const auto path=QFileDialog::getSaveFileName(&d,"导出报表",data.title+(text?".csv":".pdf"),
            text?"CSV (*.csv)":"PDF (*.pdf)");
        if(path.isEmpty()) return;
        const bool ok=text?Reports::csv(data,path):exportPdf(data,path,from->date(),to->date());
        note->setText(ok?"已导出到 "+path:"导出失败，请检查文件权限");
    });
    reload();
    d.exec();
}
