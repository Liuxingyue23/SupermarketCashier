#include "terminalworker.h"
#include "../data/product_repository.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>

#include <cstdlib>
#include <iostream>
#ifdef Q_OS_WIN
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#include <termios.h>
#endif
#include <string>

#include "../data/databasemanager.h"

namespace {

// 直接在终端输入时隐藏密码。管道和测试重定向不修改终端状态。
class PasswordInput {
#ifdef Q_OS_WIN
    HANDLE handle=GetStdHandle(STD_INPUT_HANDLE);
    DWORD original=0;
#else
    termios original{};
#endif
    bool changed=false;
public:
    bool hide() {
#ifdef Q_OS_WIN
        if (!GetConsoleMode(handle,&original)) return !_isatty(_fileno(stdin));
        changed=SetConsoleMode(handle,original & ~ENABLE_ECHO_INPUT);
#else
        if (!isatty(STDIN_FILENO)) return true;
        if (tcgetattr(STDIN_FILENO,&original)!=0) return false;
        auto hidden=original;
        hidden.c_lflag &= ~(ECHO | ECHONL);
        changed=tcsetattr(STDIN_FILENO,TCSANOW,&hidden)==0;
#endif
        return changed;
    }
    ~PasswordInput() {
        if (!changed) return;
#ifdef Q_OS_WIN
        SetConsoleMode(handle,original);
#else
        tcsetattr(STDIN_FILENO,TCSANOW,&original);
#endif
        std::cout << std::endl;
    }
};

bool readPassword(const char *prompt, std::string &value)
{
    PasswordInput guard;
    if (!guard.hide()) {
        std::cerr<<"无法关闭终端回显，已取消密码输入。"<<std::endl;
        return false;
    }
    std::cout<<prompt<<std::flush;
    return static_cast<bool>(std::getline(std::cin,value));
}

void clearInputBuffer()
{
    std::cin.clear();
    std::cin.ignore(32767, '\n');
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);
    if (application.arguments().contains("--terminal-worker"))
        return terminalWorker(QDir(QCoreApplication::applicationDirPath()).filePath("goods.db"));
#ifdef Q_OS_WIN
    std::system("chcp 65001 > nul");
#endif

    DatabaseManager &database =
        DatabaseManager::instance();

    if (!database.initDatabase(QDir(QCoreApplication::applicationDirPath()).filePath("goods.db")))
    {
        std::cout
            << "数据库初始化失败："
            << database.lastError().toStdString()
            << std::endl;
        return -1;
    }

    const QString productResourceDatabase =
        QDir(QCoreApplication::applicationDirPath())
            .filePath("data/default_goods.db");

    if (QFileInfo::exists(productResourceDatabase)
        && !database.importProductsFromDatabase(
            productResourceDatabase))
    {
        std::cout
            << "商品资源导入失败："
            << database.lastError().toStdString()
            << std::endl;
    }

    std::cout
        << "========================================\n"
        << "       欢迎使用超市库存管理系统\n"
        << "========================================"
        << std::endl;

    if (database.needsSetup())
    {
        std::cout << "首次运行，请为 admin 设置密码（至少 8 位），再次输入以确认：" << std::endl;
        std::string first, second;
        if (!readPassword("管理员密码：",first) || !readPassword("再次输入：",second)
            || first != second
            || !database.setupAdmin(QString::fromStdString(first)))
        {
            std::cerr << "管理员初始化失败，请检查密码。" << std::endl;
            return 1;
        }
    }

    User loggedInUser;
    bool loginSuccess = false;

    while (!loginSuccess)
    {
        std::string username;
        std::string password;

        std::cout << "\n[系统登录]" << std::endl;
        std::cout << "请输入用户名: ";
        if (!(std::cin >> username)) return 1;
        clearInputBuffer();
        if (!readPassword("请输入密码：",password)) return 1;

        if (database.authenticateUser(
                QString::fromStdString(username),
                QString::fromStdString(password),
                loggedInUser))
        {
            if (!loggedInUser.isAdministrator())
            {
                std::cerr << "管理控制台仅允许管理员登录。" << std::endl;
                return 1;
            }
            loginSuccess = true;
            std::cout
                << "\n登录成功！欢迎您，"
                << loggedInUser.username().toStdString()
                << " ["
                << (loggedInUser.isAdministrator()
                        ? "系统管理员"
                        : "收银员")
                << "]"
                << std::endl;
        }
        else
        {
            std::cout
                << "登录失败："
                << database.lastError().toStdString()
                << " 请重新输入！"
                << std::endl;
        }
    }

    int choice = 0;

    while (true)
    {
        std::cout
            << "\n----------------------------------------\n"
            << "  【系统管理菜单】\n"
            << "  1. 查看所有商品 (查)\n"
            << "  2. 录入新商品   (增)\n"
            << "  3. 修改商品库存 (改)\n"
            << "  4. 归档商品\n"
            << "  5. 注册/添加新用户 (增)\n"
            << "  6. 删除用户账号    (删)\n"
            << "  7. 退出系统\n"
            << "----------------------------------------\n"
            << "请选择操作 (1-7): ";

        std::cin >> choice;

        if (std::cin.eof() && std::cin.fail()) return 1;
        if (std::cin.fail())
        {
            clearInputBuffer();
            std::cout
                << "输入无效！请输入 1 至 7 之间的数字。"
                << std::endl;
            continue;
        }

        if (choice == 7)
        {
            std::cout
                << "谢谢使用，系统已安全退出。"
                << std::endl;
            break;
        }

        if (!database.sessionValid(loggedInUser,true)) return 1;
        switch (choice)
        {
        case 1:
        {
            const QList<Product> products =
                database.getAllProducts();

            std::cout
                << "\n[商品列表] 共 "
                << products.size()
                << " 件商品："
                << std::endl;
            std::cout
                << "ID\t条码\t\t名称\t价格(元)\t库存\t更新时间"
                << std::endl;
            std::cout
                << "----------------------------------------------------------------"
                << std::endl;

            for (const Product &product : products)
            {
                std::cout
                    << product.productId().toStdString()
                    << "\t"
                    << product.barcode().toStdString()
                    << "\t"
                    << product.name().toStdString()
                    << "\t"
                    << product.priceInCent() / 100.0
                    << "\t"
                    << product.stock()
                    << "\t"
                    << product.updateTime().toStdString()
                    << std::endl;
            }
            break;
        }

        case 2:
        {
            std::string productId;
            std::string barcode;
            std::string name;
            std::string priceInYuan;
            int stock = 0;
            int warningStock = 0;

            std::cout << "\n[录入新商品]" << std::endl;
            std::cout << "请输入商品ID (如 P001): ";
            std::cin >> productId;
            std::cout << "请输入条形码 (如 690123): ";
            std::cin >> barcode;
            std::cout << "请输入商品名称: ";
            std::cin >> name;
            std::cout << "请输入售价 (元): ";
            std::cin >> priceInYuan;
            std::cout << "请输入初始库存: ";
            std::cin >> stock;
            std::cout << "请输入库存预警线: ";
            std::cin >> warningStock;

            if (std::cin.fail())
            {
                clearInputBuffer();
                std::cout
                    << "输入格式有误，录入取消！"
                    << std::endl;
                break;
            }

            const auto price = Money::parse(QString::fromStdString(priceInYuan));
            if (!price || *price == 0) { std::cerr << "价格无效，最多两位小数。\n"; break; }
            const qint64 priceInCent = *price;
            const QString updateTime =
                QDateTime::currentDateTime().toString(
                    "yyyy-MM-dd hh:mm:ss");
            const Product product(
                QString::fromStdString(productId),
                QString::fromStdString(barcode),
                QString::fromStdString(name),
                priceInCent,
                stock,
                warningStock,
                ProductStatus::Active,
                updateTime);

            if (database.addProduct(product))
            {
                std::cout
                    << "商品 ["
                    << name
                    << "] 录入成功！"
                    << std::endl;
            }
            else
            {
                std::cout
                    << "录入失败："
                    << database.lastError().toStdString()
                    << std::endl;
            }
            break;
        }

        case 3:
        {
            std::string productId;
            int newStock = 0;

            std::cout << "\n[修改商品库存]" << std::endl;
            std::cout << "请输入要修改的商品ID: ";
            std::cin >> productId;
            Product original;
            QString error;
            const auto id = QString::fromStdString(productId);
            if (!ProductRepository::getProductById(id,&original,&error))
            { std::cerr << error.toStdString() << std::endl; break; }
            std::cout << "当前库存 " << original.stock() << "，请输入盘点后的库存数量: ";
            std::cin >> newStock;

            if (std::cin.fail())
            {
                clearInputBuffer();
                std::cout
                    << "输入无效，修改失败！"
                    << std::endl;
                break;
            }

            if (ProductRepository::adjustStock(id, original.stock(), newStock,
                    "控制台盘点 · " + loggedInUser.username(), &error))
            {
                std::cout
                    << "商品 "
                    << productId
                    << " 库存已成功更新为 "
                    << newStock
                    << std::endl;
            }
            else
            {
                std::cout
                    << "更新库存失败："
                    << error.toStdString()
                    << std::endl;
            }
            break;
        }

        case 4:
        {
            std::string productId;
            char confirmation = 'n';

            std::cout << "\n[归档商品数据]" << std::endl;
            std::cout << "请输入要删除的商品ID: ";
            std::cin >> productId;
            std::cout << "确定要删除吗？(y/n): ";
            std::cin >> confirmation;

            if (confirmation == 'y'
                || confirmation == 'Y')
            {
                if (database.deleteProduct(
                        QString::fromStdString(productId)))
                {
                    std::cout
                        << "商品 "
                        << productId
                        << " 已成功从系统删除！"
                        << std::endl;
                }
                else
                {
                    std::cout
                        << "删除失败："
                        << database.lastError().toStdString()
                        << std::endl;
                }
            }
            else
            {
                std::cout << "操作已取消。" << std::endl;
            }
            break;
        }

        case 5:
        {
            std::string username;
            std::string password;
            int roleChoice = 2;

            std::cout
                << "\n[注册/添加新用户]"
                << std::endl;
            std::cout << "请输入新账号的用户名: ";
            if (!(std::cin >> username)) return 1;
            clearInputBuffer();
            if (!readPassword("请输入新账号的密码（至少8位）：",password)) return 1;
            std::cout
                << "选择新账号的角色权限 "
                << "(1. 系统管理员 / 2. 收银员): ";
            std::cin >> roleChoice;

            if (std::cin.fail()
                || (roleChoice != 1
                    && roleChoice != 2))
            {
                clearInputBuffer();
                std::cout
                    << "输入无效，注册取消！"
                    << std::endl;
                break;
            }

            const UserRole role =
                roleChoice == 1
                ? UserRole::Administrator
                : UserRole::Cashier;
            const User newUser(
                0,
                QString::fromStdString(username),
                QString::fromStdString(password),
                role,
                AccountStatus::Enabled);

            if (database.createAccount(loggedInUser,newUser))
            {
                std::cout
                    << "用户 ["
                    << username
                    << "] 注册成功！"
                    << std::endl;
            }
            else
            {
                std::cout
                    << "用户注册失败："
                    << database.lastError().toStdString()
                    << std::endl;
            }
            break;
        }

        case 6:
        {
            std::string username;

            std::cout
                << "\n[删除用户账号]"
                << std::endl;
            std::cout << "请输入要删除的用户名: ";
            std::cin >> username;

            if (username == "admin")
            {
                std::cout
                    << "安全保护：超级管理员账号 "
                    << "[admin] 为系统内置账号，禁止删除！"
                    << std::endl;
                break;
            }

            if (username
                == loggedInUser.username().toStdString())
            {
                std::cout
                    << "安全保护：不能在登录状态下删除"
                    << "自己当前正在使用的账号！"
                    << std::endl;
                break;
            }

            char confirmation = 'n';
            std::cout
                << "确定要永久删除用户账号 ["
                << username
                << "] 吗？(y/n): ";
            std::cin >> confirmation;

            if (confirmation == 'y'
                || confirmation == 'Y')
            {
                if (database.sessionValid(loggedInUser,true) && database.deleteUserByName(
                        QString::fromStdString(username)))
                {
                    std::cout
                        << "用户账号 ["
                        << username
                        << "] 已被成功删除！"
                        << std::endl;
                }
                else
                {
                    std::cout
                        << "删除失败："
                        << database.lastError().toStdString()
                        << std::endl;
                }
            }
            else
            {
                std::cout << "操作已取消。" << std::endl;
            }
            break;
        }

        default:
            std::cout
                << "选项无效，请输入 1 至 7。"
                << std::endl;
            break;
        }
    }

    return 0;
}
