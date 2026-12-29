#include "src/ui/theme.h"
#include <QApplication>
#include <QInputDialog>
#include <QLineEdit>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>

#include "src/data/databasemanager.h"
#include "src/ui/cashierwindow.h"
#include "src/ui/logindialog.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    applyTheme(app);

    DatabaseManager &database =
        DatabaseManager::instance();

    if (!database.initDatabase(QDir(QCoreApplication::applicationDirPath()).filePath("goods.db")))
    {
        QMessageBox::critical(
            nullptr,
            "数据库错误",
            database.lastError());
        return 1;
    }

    const QString productResourceDatabase =
        QDir(QCoreApplication::applicationDirPath())
            .filePath("data/default_goods.db");

    if (QFileInfo::exists(productResourceDatabase)
        && !database.importProductsFromDatabase(
            productResourceDatabase))
    {
        QMessageBox::warning(
            nullptr,
            "商品资源导入提示",
            database.lastError());
    }

    while (database.needsSetup())
    {
        bool ok;
        const auto password = QInputDialog::getText(nullptr, "首次运行",
            "请为管理员 admin 设置密码（至少 8 位）", QLineEdit::Password, {}, &ok);
        if (!ok) return 0;
        const auto confirm = QInputDialog::getText(nullptr, "首次运行",
            "请再次输入管理员密码", QLineEdit::Password, {}, &ok);
        if (!ok) return 0;
        if (password != confirm || !database.setupAdmin(password))
            QMessageBox::warning(nullptr, "初始化失败",
                password != confirm ? "两次密码不一致" : database.lastError());
    }

    LoginDialog loginDialog;

    if (loginDialog.exec() != QDialog::Accepted)
    {
        return 0;
    }

    CashierWindow cashierWindow;
    cashierWindow.setCurrentUser(
        loginDialog.authenticatedUser());
    cashierWindow.show();

    return app.exec();
}
