#ifndef CASHIERWINDOW_H
#define CASHIERWINDOW_H

#include <QHash>
#include <QMainWindow>
#include <QPointer>
#include <QString>
#include <QVector>

#include "../models/user.h"
#include "../data/product_repository.h"

class InventoryWidget;
class QLabel;
class QTableWidgetItem;
class StatisticsDialog;

QT_BEGIN_NAMESPACE
namespace Ui {
class CashierWindow;
}
QT_END_NAMESPACE

class CashierWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit CashierWindow(QWidget *parent = nullptr);
    ~CashierWindow() override;

    void loadData();
    void setCurrentUser(const User &user);
    const User &currentUser() const;

private slots:
    void on_SearchandAdd_clicked();
    void on_priceInput_returnPressed();
    void on_payButton_clicked();
    void on_Hangup_clicked();
    void on_deleteItem_clicked();
    void onInventoryManagementTriggered();
    void onLogoutTriggered();
    void onStatisticsTriggered();

private:

    //商品临时存储（运行时放到内存）的结构体
    struct CashierProduct{
        QString id;
        QString barcode;
        QString imagePath;
        QString category;
        QString name;
        qint64 priceInCent;
        int quantity;
    };

    void loadProduct();
    void setupWorkspace();
    void adjustSelected(int delta);
    QAction *dashboardAction;
    QAction *historyAction;
    QAction *usersAction;
    QLabel *basketTitle;
    void renderCart();
    void updateUserStatus();

    Ui::CashierWindow *ui;

    QHash<QString,CashierProduct> productHash;//商品数据缓存（按条形码索引）

    ShoppingCart cart;

    QPointer<InventoryWidget> inventoryWindow;
    QPointer<StatisticsDialog> statisticsDialog;
    User curUser;
    QLabel *userStatusLabel;
};

#endif // CASHIERWINDOW_H
