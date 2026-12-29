#include <QPushButton>
#include <QComboBox>
#include <QFontDatabase>
#include "../src/ui/theme.h"
#include "../src/ui/dashboard.h"
#include <QFile>
#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTableWidget>
#include <QToolButton>
#include <QTimer>
#include <QTabWidget>
#include <QTableView>
#include <QPlainTextEdit>
#include <QDateEdit>
#include <QListWidget>
#include "../src/ui/historydialog.h"
#include "../src/ui/statistics_dialog.h"
#include <QMessageBox>
#include <QInputDialog>
#include <QSqlQuery>

#include "../src/data/databasemanager.h"
#include "../src/ui/cashierwindow.h"
#include "../src/ui/inventory_widget.h"
#include "../src/ui/logindialog.h"

namespace {

bool require(
    bool condition,
    const QString &message)
{
    if (!condition)
    {
        QTextStream(stderr)
            << "FAILED: " << message << Qt::endl;
        return false;
    }

    return true;
}

bool testAccounts(CashierWindow &window, const User &admin, const User &cashier)
{
    auto &db=DatabaseManager::instance();
    auto *action=window.findChild<QAction *>("actionUsers");
    window.setCurrentUser(cashier);
    QList<User> accounts;
    if (!require(action && !action->isEnabled() && !db.listAccounts(cashier,accounts)
                 && !db.setRole(cashier,admin,UserRole::Cashier)
                 && !db.setEnabled(admin,admin,false)
                 && !db.setRole(admin,admin,UserRole::Cashier)
                 && !db.resetPassword(admin,admin,"new-secret")
                 && !db.createAccount(cashier,User(0,"other","some-pass",UserRole::Cashier,AccountStatus::Enabled)),
                 "收银员权限或管理员自我保护失效")) return false;
    window.setCurrentUser(admin);
    if (!action->isEnabled()) return false;
    bool passed=false;
    QTimer::singleShot(0,&window,[&](){
        auto *d=qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!d) return;
        auto *table=d->findChild<QTableWidget *>("accounts");
        auto *toggle=d->findChild<QPushButton *>("toggleAccount");
        auto *reset=d->findChild<QPushButton *>("resetAccount");
        auto *role=d->findChild<QPushButton *>("changeRole");
        auto *create=d->findChild<QPushButton *>("createAccount");
        auto edit=[&](QPushButton *button,QString password,int roleIndex){
            if (!button->isEnabled()) return false;
            bool filled=false;
            QTimer::singleShot(0,d,[&](){
                auto *form=qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!form || form==d) return;
                if (button==create) form->findChild<QLineEdit *>("accountName")->setText("clerk");
                auto *pw=form->findChild<QLineEdit *>("newPassword");
                auto *confirm=form->findChild<QLineEdit *>("confirmPassword");
                auto *save=form->findChild<QPushButton *>("saveAccount");
                form->findChild<QComboBox *>("accountRole")->setCurrentIndex(roleIndex);
                if (button!=role) {
                    pw->setText(password);
                    confirm->setText("mismatch");
                    save->click();
                    if (!form->isVisible()) return;
                    confirm->setText(password);
                }
                save->click();
                filled=form->result()==QDialog::Accepted;
                if (!filled) form->reject();
            });
            button->click();
            return filled;
        };
        auto switchState=[&](){
            QTimer::singleShot(0,d,[](){
                if(auto *box=qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                    box->button(QMessageBox::Yes)->click();
            });
            toggle->click();
        };
        auto check=[&](){
            table->selectRow(0);
            if (reset->isEnabled() || toggle->isEnabled() || role->isEnabled()) return false;
            if (!edit(create,"original-pass",0) || table->rowCount()!=3) return false;
            table->selectRow(2);
            User original,changed;
            if (!db.authenticateUser("clerk","original-pass",original) || original.isAdministrator()
                || !db.listAccounts(admin,accounts) || !accounts.last().password().isEmpty()
                || db.createAccount(admin,User(0,"clerk","duplicate",UserRole::Cashier,AccountStatus::Enabled)))
                return false;
            if (!edit(reset,"updated-pass",0) || db.sessionValid(original)
                || db.setEnabled(admin,original,false)
                || db.authenticateUser("clerk","original-pass",changed)
                || !db.authenticateUser("clerk","updated-pass",changed)) return false;
            if (!edit(role,{},1) || db.sessionValid(changed)
                || !db.authenticateUser("clerk","updated-pass",changed) || !changed.isAdministrator()) return false;
            switchState();
            if (db.sessionValid(changed) || db.authenticateUser("clerk","updated-pass",original)
                || toggle->text()!="启用账号") return false;
            if (qEnvironmentVariableIsSet("CASHIER_PREVIEW"))
                d->grab().save(QFileInfo(qEnvironmentVariable("CASHIER_PREVIEW")).dir().filePath("accounts.png"));
            switchState();
            if (!db.authenticateUser("clerk","updated-pass",original) || db.sessionValid(changed)) return false;
            return edit(role,{},0) && !db.listAccounts(original,accounts)
                && db.authenticateUser("clerk","updated-pass",changed) && !changed.isAdministrator();
        };
        passed=check();
        d->accept();
    });
    action->trigger();
    return require(passed,"界面账号管理或会话撤销失败："+db.lastError());
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
#ifdef Q_OS_WIN
    if (application.platformName()=="offscreen") {
        const auto fonts=qEnvironmentVariable("WINDIR")+"/Fonts/";
        for (auto file:{"msyh.ttc","msyhbd.ttc","segoeui.ttf"})
            QFontDatabase::addApplicationFont(fonts+file);
    }
#endif
    if (qEnvironmentVariableIsSet("CASHIER_PREVIEW")) qputenv("CASHIER_ICON_ONLY","1");
    applyTheme(application);
    QTemporaryDir temporaryDirectory;

    if (!require(
            temporaryDirectory.isValid(),
            "无法创建临时测试目录。")
        || !require(
            QDir::setCurrent(temporaryDirectory.path()),
            "无法切换到临时测试目录。"))
    {
        return 1;
    }

    DatabaseManager &database =
        DatabaseManager::instance();

    if (!require(
            database.initDatabase("goods.db"),
            database.lastError()))
    {
        return 1;
    }

    const QString resourceDatabasePath =
        QDir(QCoreApplication::applicationDirPath())
            .filePath("data/default_goods.db");

    if (!require(
            database.importProductsFromDatabase(
                resourceDatabasePath),
            database.lastError()))
    {
        return 1;
    }

    if (!database.addUser(User(0, "boss", "boss1234", UserRole::Administrator, AccountStatus::Enabled))
        || !database.addUser(User(0, "people", "people123", UserRole::Cashier, AccountStatus::Enabled)))
        return 1;
    QSqlQuery categories("SELECT COUNT(DISTINCT category) FROM products");
    if(!categories.next() || categories.value(0).toInt()!=8) return 1;
    categories.finish();
    LoginDialog administratorLogin;
    QLineEdit *administratorNameEdit =
        administratorLogin.findChild<QLineEdit *>(
            "usernameEdit");
    QLineEdit *administratorPasswordEdit =
        administratorLogin.findChild<QLineEdit *>(
            "passwordEdit");

    if (!require(
            administratorNameEdit != nullptr
                && administratorPasswordEdit != nullptr,
            "登录窗口缺少用户名或密码输入框。"))
    {
        return 1;
    }

    administratorNameEdit->setText("boss");
    administratorPasswordEdit->setText("boss1234");
    QMetaObject::invokeMethod(
        &administratorLogin,
        "on_loginBtn_clicked",
        Qt::DirectConnection);

    if (!require(
            administratorLogin.result()
                == QDialog::Accepted,
            "预留管理员账号必须能通过登录窗口。"))
    {
        return 1;
    }

    const User administrator =
        administratorLogin.authenticatedUser();

    LoginDialog cashierLogin;
    QLineEdit *cashierNameEdit =
        cashierLogin.findChild<QLineEdit *>(
            "usernameEdit");
    QLineEdit *cashierPasswordEdit =
        cashierLogin.findChild<QLineEdit *>(
            "passwordEdit");
    cashierNameEdit->setText("people");
    cashierPasswordEdit->setText("people123");
    QMetaObject::invokeMethod(
        &cashierLogin,
        "on_loginBtn_clicked",
        Qt::DirectConnection);

    if (!require(
            cashierLogin.result() == QDialog::Accepted,
            "预留收银员账号必须能通过登录窗口。"))
    {
        return 1;
    }

    const User cashier =
        cashierLogin.authenticatedUser();

    if (!require(
            !cashier.isAdministrator(),
            "登录窗口返回的 people 必须是收银员。")
        || !require(
            administrator.isAdministrator(),
            "登录窗口返回的 boss 必须是管理员。"))
    {
        return 1;
    }

    const Product barcodeProduct(
        "B001",
        "6901234567890",
        "条形码测试商品",
        "测试分类",
        "件",
        560,
        3,
        1,
        ProductStatus::OnSale);

    if (!require(
            database.addProduct(barcodeProduct),
            database.lastError()))
    {
        return 1;
    }

    CashierWindow window;
    if (application.arguments().contains("accounts")) {
        if (!testAccounts(window,administrator,cashier)) return 1;
        QTextStream(stdout) << "PASS: AccountManagement" << Qt::endl;
        return 0;
    }
    QAction *inventoryAction =
        window.findChild<QAction *>(
            "actionInventoryManagement");
    QLabel *statusLabel =
        window.findChild<QLabel *>(
            "userStatusLabel");
    QLineEdit *barcodeInput =
        window.findChild<QLineEdit *>("priceInput");
    QTableWidget *cartTable =
        window.findChild<QTableWidget *>("tableWidget");
    QToolButton *resourceProductButton = nullptr;

    for (QToolButton *button
         : window.findChildren<QToolButton *>())
    {
        if (button->text() == "农夫山泉矿泉水")
        {
            resourceProductButton = button;
            break;
        }
    }

    if (!require(
            inventoryAction != nullptr,
            "未找到库存管理菜单动作。")
        || !require(
            statusLabel != nullptr,
            "未找到当前用户状态标签。")
        || !require(
            barcodeInput != nullptr
                && cartTable != nullptr,
            "未找到条形码输入框或购物车表格。")
        || !require(
            resourceProductButton != nullptr
                && !resourceProductButton->icon().isNull(),
            "资源商品按钮必须加载与商品编号匹配的图片。"))
    {
        return 1;
    }

    barcodeInput->setText("6901234567890");
    QMetaObject::invokeMethod(
        &window,
        "on_SearchandAdd_clicked",
        Qt::DirectConnection);

    if (!require(
            cartTable->rowCount() == 1,
            "输入有效条形码后必须加入一个购物车项目。")
        || !require(
            cartTable->item(0, 0) != nullptr
                && cartTable->item(0, 0)->text()
                    == "B001",
            "条形码查询后购物车必须保留对应商品编号。"))
    {
        return 1;
    }

    window.setCurrentUser(cashier);
    auto click = [&](const char *slot) {
        QMetaObject::invokeMethod(&window, slot, Qt::DirectConnection);
    };
    click("on_Hangup_clicked");
    if (!require(cartTable->rowCount() == 0, "挂单应暂时移出购物车"))
        return 1;
    for (int i = 0; i < 2; ++i)
    {
        barcodeInput->setText("6901234567890");
        click("on_SearchandAdd_clicked");
    }
    bool warned = false;
    QTimer::singleShot(0, &window, [&]() {
        if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        {
            warned = true;
            box->accept();
        }
    });
    click("on_Hangup_clicked");
    if (!require(warned && cartTable->rowCount() == 1
                 && cartTable->item(0, 3)->text() == "2"
                 && cartTable->editTriggers() == QAbstractItemView::NoEditTriggers,
                 "恢复挂单不能覆盖当前订单，表格必须只读"))
        return 1;

    // 模拟显示文字失真，收款与小票仍应使用购物车数据。
    window.findChild<QLabel *>("label_totalMoney")->setText("0.01 元");
    cartTable->item(0, 4)->setText("0.01");
    bool receiptOk = false;
    QTimer::singleShot(0, &window, [&]() {
        if (auto *input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget()))
        {
            input->setDoubleValue(12.00);
            input->accept();
            QTimer::singleShot(0, &window, [&]() {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                {
                    receiptOk = box->text().contains("11.20 元") && box->text().contains("0.80 元");
                    box->accept();
                }
            });
        }
    });
    click("on_payButton_clicked");
    QSqlQuery sale("SELECT ROUND(total_amount*100) FROM sales");
    if (!require(receiptOk && sale.next() && sale.value(0).toInt() == 1120
                 && cartTable->rowCount() == 0, "收款与小票必须使用真实金额"))
        return 1;
    click("on_Hangup_clicked");
    if (!require(cartTable->rowCount() == 1 && cartTable->item(0, 3)->text() == "1"
                 && cartTable->item(0, 4)->text() == "5.60", "必须完整恢复原挂单"))
        return 1;

    if (!require(
            !inventoryAction->isEnabled(),
            "收银员的库存管理菜单必须禁用。")
        || !require(
            statusLabel->text().contains("收银员"),
            "收银员登录状态必须显示在收银台。"))
    {
        return 1;
    }

    window.setCurrentUser(administrator);
    if (qEnvironmentVariableIsSet("CASHIER_PREVIEW")) {
        for (auto *button : window.findChildren<QToolButton *>())
            if (button->isEnabled() && !button->icon().isNull()
                && button->toolTip().contains(" · ") && cartTable->rowCount()<5)
                button->click();
        window.show();
        application.processEvents();
        window.grab().save(qEnvironmentVariable("CASHIER_PREVIEW"));
        window.hide();
    }

    if (!require(
            inventoryAction->isEnabled(),
            "管理员的库存管理菜单必须启用。")
        || !require(
            statusLabel->text().contains("管理员"),
            "管理员登录状态必须显示在收银台。"))
    {
        return 1;
    }

    const auto today=QDate::currentDate();
    for(int kind=0;kind<=Reports::Summary;++kind) {
        auto report=Reports::read(Reports::Kind(kind),today,today);
        if(!require(report.error.isEmpty() && !report.headers.isEmpty(),report.title+report.error)) return 1;
        if(kind==Reports::Cash && !require(report.rows.size()==1 && report.rows.first().last()=="11.20"
            && Reports::csv(report,"cash.csv") && exportPdf(report,"cash.pdf",today,today)
            && QFile("cash.csv").size()>20 && QFile("cash.pdf").size()>500,"收支与导出异常")) return 1;
    }
    StatisticsDialog stats;
    auto *start = stats.findChild<QDateEdit *>("dateFromEdit");
    start->setDate(QDate::currentDate().addDays(-5));
    QMetaObject::invokeMethod(&stats,"on_refreshBtn_clicked");
    if (!require(start->date()==QDate::currentDate().addDays(-5)
                 && stats.findChild<QListWidget *>("salesTrend")->itemWidget(
                    stats.findChild<QListWidget *>("salesTrend")->item(0))
                 && stats.findChild<QTableWidget *>("rankingTable")->item(0,4)->text()=="2",
                 "刷新应保留日期并同步趋势和排行")) return 1;

    for (const User &viewer : {cashier, administrator})
    {
        bool verified = false;
        QTimer::singleShot(0, &window, [&]() {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            auto *tabs = dialog->findChild<QTabWidget *>();
            verified = tabs && tabs->count()==(viewer.isAdministrator()?2:1)
                && dialog->findChild<QPlainTextEdit *>()->toPlainText().contains("11.20");
            if (verified && viewer.isAdministrator())
            {
                tabs->setCurrentIndex(1);
                verified = qobject_cast<QTableView *>(tabs->currentWidget())->model()->rowCount()>0;
            }
            dialog->accept();
        });
        showHistory(&window,viewer);
        if (!require(verified,"历史小票或库存流水权限异常")) return 1;
    }

    bool dashboardOk=false;
    QTimer::singleShot(0,&window,[&](){
        auto *d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!d) return;
        auto *picker=d->findChild<QComboBox*>();
        auto *table=d->findChild<QTableWidget*>();
        if (picker && table) {
            picker->setCurrentIndex(Reports::Inventory);
            dashboardOk=table->rowCount()==151;
            if(qEnvironmentVariableIsSet("CASHIER_PREVIEW"))
                d->grab().save(QFileInfo(qEnvironmentVariable("CASHIER_PREVIEW")).dir().filePath("dashboard.png"));
        }
        d->accept();
    });
    showDashboard(&window);
    if(!require(dashboardOk,"经营看板应能切换库存报表")) return 1;
    inventoryAction->trigger();
    application.processEvents();

    InventoryWidget *inventoryWindow =
        window.findChild<InventoryWidget *>();

    if (!require(
            inventoryWindow != nullptr,
            "管理员必须能够打开库存管理窗口。"))
    {
        return 1;
    }

    inventoryWindow->close();
    application.processEvents();

    QTextStream(stdout)
        << "PASS: AuthenticationAndPermissions"
        << Qt::endl;
    return 0;
}
