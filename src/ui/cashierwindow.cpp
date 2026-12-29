#include <QApplication>
#include "userdialog.h"
#include "dashboard.h"
#include <QHeaderView>
#include <QShortcut>
#include <QTimer>
#include <QScrollBar>
#include "cashierwindow.h"
#include "ui_cashierwindow.h"

#include "inventory_widget.h"
#include "logindialog.h"
#include "historydialog.h"
#include "statistics_dialog.h"
#include "../data/product_repository.h"

#include <algorithm>
#include <QAbstractItemView>
#include <QDateTime>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QIcon>
#include <QPainter>
#include <QInputDialog>
#include <QLabel>
#include <QLayoutItem>
#include <QMessageBox>
#include <QTableWidgetItem>
#include <QToolButton>
#include <QStatusBar>

#include "../services/checkoutservice.h"
#include "../data/databasemanager.h"
using CheckoutService::money;

CashierWindow::CashierWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::CashierWindow)
{
    ui->setupUi(this);
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows); //点击时能一次选中整行，为后续删除商品做铺垫
    ui->tableWidget->setSelectionMode(QAbstractItemView::SingleSelection);

    userStatusLabel = new QLabel(this);
    userStatusLabel->setObjectName("userStatusLabel");

    connect(ui->actionInventoryManagement,&QAction::triggered,this,&CashierWindow::onInventoryManagementTriggered);
    connect(ui->actionStatistics,&QAction::triggered,this,&CashierWindow::onStatisticsTriggered);
    connect(ui->actionLogout,&QAction::triggered,this,&CashierWindow::onLogoutTriggered);
    connect(ui->actionExit,&QAction::triggered,this,&QWidget::close);

    historyAction=ui->menuCashier->addAction("历史订单与库存流水", this, [this]() {
        if (!DatabaseManager::instance().sessionValid(curUser)) return;
        showHistory(this, curUser);
        loadData();
        loadProduct();
        if (statisticsDialog) QMetaObject::invokeMethod(statisticsDialog, "on_refreshBtn_clicked");
    });
    ui->menuCashier->addAction("修改密码", this, [this]() {
        auto &db = DatabaseManager::instance();
        bool ok;
        const auto old = QInputDialog::getText(this, "修改密码", "当前密码", QLineEdit::Password, {}, &ok);
        if (!ok) return;
        User verified;
        if (!db.authenticateUser(curUser.username(), old, verified) || verified.userId() != curUser.userId())
        {
            QMessageBox::warning(this, "修改失败", "当前账号验证失败");
            return;
        }
        const auto password = QInputDialog::getText(this, "修改密码", "新密码（至少 8 位）", QLineEdit::Password, {}, &ok);
        if (!ok) return;
        const auto confirm = QInputDialog::getText(this, "修改密码", "再次输入新密码", QLineEdit::Password, {}, &ok);
        if (!ok) return;
        if (password != confirm || !db.changePassword(verified, password))
            QMessageBox::warning(this, "修改失败", password != confirm ? "两次密码不一致" : db.lastError());
        else {
            User updated;
            if (db.authenticateUser(curUser.username(),password,updated)) setCurrentUser(updated);
            QMessageBox::information(this, "修改密码", "密码已更新");
        }
    });

    dashboardAction = ui->menuCashier->addAction("经营看板",this,[this](){
        if (!DatabaseManager::instance().sessionValid(curUser,true)) return;
        showDashboard(this);
        loadData();
        loadProduct();
    });
    usersAction=ui->menuCashier->addAction("用户管理",this,[this](){
        showUserDialog(this,curUser);
    });
    usersAction->setObjectName("actionUsers");
    setupWorkspace();
    auto *watch=new QTimer(this);
    connect(watch,&QTimer::timeout,this,[this](){
        if (!curUser.isEnabled() || DatabaseManager::instance().sessionValid(curUser)) return;
        if (auto *modal=QApplication::activeModalWidget()) {
            if (isAncestorOf(modal)) modal->close();
            return;
        }
        if (inventoryWindow) inventoryWindow->close();
        statusBar()->showMessage("账号状态已变更，请重新登录",10000);
        onLogoutTriggered();
    });
    watch->start(2000);
    statusBar()->addPermanentWidget(userStatusLabel);
    updateUserStatus();

    loadData();
    loadProduct();
}

CashierWindow::~CashierWindow()
{
    if(!inventoryWindow.isNull())
    {
        disconnect(inventoryWindow,nullptr,this,nullptr);
        delete inventoryWindow.data();
        inventoryWindow = nullptr;
    }
    if(!statisticsDialog.isNull())
    {
        delete statisticsDialog.data();
        statisticsDialog = nullptr;
    }
    delete ui;
}

//加载数据
void CashierWindow::loadData()
{
    std::vector<Product> products;
    QString errorMessage;
    if(!ProductRepository::loadOnSaleProducts(&products,&errorMessage))
    {
        QMessageBox::critical(this,"数据库错误",errorMessage);
        return;
    }

    productHash.clear();
    for(const Product &product : products)
    {
        CashierProduct p;
        p.id = product.productId();
        p.barcode = product.barcode();
        p.imagePath = product.imagePath();
        p.category = product.category();
        p.name = product.name();
        p.priceInCent = product.priceInCent();
        p.quantity = product.stock();
        productHash.insert(p.barcode,p);
    }
}

void CashierWindow::setCurrentUser(const User &user)
{
    curUser = user;
    updateUserStatus();
}

const User &CashierWindow::currentUser() const
{
    return curUser;
}

//按钮点击
void CashierWindow::on_SearchandAdd_clicked()
{
    //输入
    QString inputBarcode = ui->priceInput->text().trimmed();
    if(inputBarcode.isEmpty())
    {
        QMessageBox::information(this,"提示","请输入商品条形码");
        return;
    }

    //查找商品
    if(!productHash.contains(inputBarcode)) {
        QStringList matches;
        for(const auto &p:std::as_const(productHash))
            if(p.name.contains(inputBarcode,Qt::CaseInsensitive)) matches<<p.barcode;
        if(matches.size()==1) inputBarcode=matches.first();
    }
    if(!productHash.contains(inputBarcode))
    {
        statusBar()->showMessage("请在商品区选择商品，或输入完整条形码",3000);
        return;
    }
    const auto product = productHash.value(inputBarcode);
    const auto error = cart.add({product.id, product.name, product.priceInCent, 1}, product.quantity);
    if (!error.isEmpty())
    {
        QMessageBox::warning(this, "无法添加商品", error);
        return;
    }
    renderCart();
    ui->priceInput->clear();
    ui->priceInput->setFocus();
}

void CashierWindow::setupWorkspace()
{
    setWindowTitle("快乐购  ·  收银工作台  3.0.1");
    resize(1270,790);
    auto *root=new QHBoxLayout(ui->centralwidget);
    root->setContentsMargins(14,14,14,14);
    root->setSpacing(18);
    auto *rail=new QFrame;
    rail->setObjectName("rail");
    rail->setFixedWidth(150);
    auto *nav=new QVBoxLayout(rail);
    auto *brand=new QLabel("快乐购<small>　3.0.1</small>");
    brand->setStyleSheet("color:white;font-size:21px;font-weight:bold;padding:17px 6px;");
    nav->addWidget(brand);
    auto link=[&](const QString &caption,QAction *action){
        auto *btn=new QPushButton(caption);
        btn->setEnabled(action->isEnabled());
        connect(action,&QAction::changed,btn,[=](){btn->setEnabled(action->isEnabled());});
        connect(btn,&QPushButton::clicked,action,&QAction::trigger);
        nav->addWidget(btn);
    };
    auto *current=new QPushButton("收银台     F5");
    current->setObjectName("current");
    nav->addWidget(current);
    connect(current,&QPushButton::clicked,this,[this](){
        loadData(); loadProduct(); ui->priceInput->setFocus(); statusBar()->showMessage("已刷新商品库存",2400);
    });
    link("库存管理",ui->actionInventoryManagement);
    link("经营看板",dashboardAction);
    link("销售统计",ui->actionStatistics);
    link("订单与流水",historyAction);
    link("用户管理",usersAction);
    nav->addStretch();
    link("退出登录",ui->actionLogout);
    root->addWidget(rail);
    auto *center=new QVBoxLayout;
    auto *right=new QVBoxLayout;
    root->addLayout(center,11);
    root->addLayout(right,10);
    auto heading=[](QString title){
        auto *l=new QLabel(title);
        l->setStyleSheet("font-size:20px;font-weight:bold;padding:8px 0;");
        return l;
    };
    center->addWidget(heading("选择商品"));
    ui->label->hide();
    ui->priceInput->setPlaceholderText("扫码或输入条码 / 名称，回车加入");
    ui->SearchandAdd->setText("加入购物车");
    center->addWidget(ui->priceInput->parentWidget());
    center->addWidget(ui->scrollArea,1);
    ui->scrollArea->setWidgetResizable(true);
    ui->scrollArea->setMinimumWidth(462);
    auto *content=new QVBoxLayout(ui->scrollAreaWidgetContents);
    content->setContentsMargins(0,0,0,0);
    content->addWidget(ui->widget);
    ui->scrollAreaWidgetContents->setStyleSheet("#scrollAreaWidgetContents {background:#f1f5f5;}");
    basketTitle=heading("当前订单");
    right->addWidget(basketTitle);
    right->addWidget(ui->tableWidget,1);
    ui->tableWidget->verticalHeader()->hide();
    ui->tableWidget->verticalHeader()->setDefaultSectionSize(46);
    ui->tableWidget->setColumnHidden(0,true);
    ui->tableWidget->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
    ui->tableWidget->setColumnWidth(2,84);
    ui->tableWidget->setColumnWidth(3,60);
    ui->tableWidget->setColumnWidth(4,95);
    auto *ops=new QHBoxLayout;
    auto *minus=new QPushButton("−  减少");
    auto *plus=new QPushButton("＋  增加");
    connect(minus,&QPushButton::clicked,this,[this](){adjustSelected(-1);});
    connect(plus,&QPushButton::clicked,this,[this](){adjustSelected(1);});
    ops->addWidget(minus);
    ops->addWidget(plus);
    ops->addWidget(ui->deleteItem);
    right->addLayout(ops);
    ui->label_2->setText("应收");
    ui->payButton->setText("付款   F2");
    right->addWidget(ui->label_2->parentWidget());
    right->addWidget(new QLabel("F2  付款    /    F3  挂单或恢复    /    Del  删除选中行"));
    ui->payButton->setShortcut(QKeySequence("F2"));
    ui->Hangup->setShortcut(QKeySequence("F3"));
    current->setShortcut(QKeySequence("F5"));
    auto *del=new QShortcut(QKeySequence::Delete,ui->tableWidget);
    del->setContext(Qt::WidgetShortcut);
    connect(del,&QShortcut::activated,ui->deleteItem,&QPushButton::click);
    auto *timer=new QTimer(this);
    timer->setSingleShot(true);
    connect(ui->priceInput,&QLineEdit::textChanged,timer,[timer](){timer->start(140);});
    connect(timer,&QTimer::timeout,this,&CashierWindow::loadProduct);
    ui->priceInput->setFocus();
}

void CashierWindow::adjustSelected(int delta)
{
    const int row=ui->tableWidget->currentRow();
    if(row<0 || row>=cart.lines().size()) { statusBar()->showMessage("请先选择商品",2500); return; }
    if(delta<0) cart.decrement(row);
    else {
        auto item=cart.lines().at(row);
        item.quantity=1;
        Product product;
        QString error;
        if(ProductRepository::getProductById(item.id,&product,&error)){
            if(product.status()!=ProductStatus::OnSale || product.priceInCent()!=item.priceInCent)
                error="商品已变化，请重新扫码";
            else error=cart.add(item,product.stock());
        }
        if(!error.isEmpty()){ statusBar()->showMessage(error,3500); return; }
    }
    renderCart();
    if (!cart.lines().isEmpty()) ui->tableWidget->selectRow(qMin(row,int(cart.lines().size()-1)));
}

void CashierWindow::on_priceInput_returnPressed()
{
    on_SearchandAdd_clicked();
}

namespace {
QIcon productIcon(const QString &path, const QString &category)
{
    if (!path.isEmpty() && !qEnvironmentVariableIsSet("CASHIER_ICON_ONLY")) {
        const auto file=QDir(QCoreApplication::applicationDirPath()).filePath(path);
        const QPixmap photo(file);
        if (!photo.isNull()) return QIcon(photo);
    }
    static const QHash<QString,QString> colors={
        {"饮料","#167768"},{"方便食品","#b45524"},{"日用清洁","#3163ac"},
        {"乳制品","#477cb1"},{"休闲零食","#a54560"},{"粮油调味","#986622"},
        {"文创周边","#695594"},{"酒类","#824054"}};
    const QColor ink(colors.value(category,"#516b65"));
    QPixmap icon(144,144);
    icon.setDevicePixelRatio(2);
    icon.fill(Qt::transparent);
    QPainter paint(&icon);
    paint.setRenderHint(QPainter::Antialiasing);
    paint.setPen(Qt::NoPen);
    auto fill=ink;
    fill.setAlpha(22);
    paint.setBrush(fill);
    paint.drawRoundedRect(QRectF(2,2,68,68),18,18);
    paint.setPen(QPen(ink,2.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    paint.setBrush(Qt::NoBrush);
    paint.drawRoundedRect(QRectF(18,26,36,31),5,5);
    paint.drawArc(QRectF(27,15,18,22),0,180*16);
    auto font=paint.font();
    font.setPixelSize(16);
    font.setBold(true);
    paint.setFont(font);
    paint.drawText(QRect(18,26,36,31),Qt::AlignCenter,category.isEmpty()?"品":category.left(1));
    paint.end();
    return QIcon(icon);
}
}

void CashierWindow::loadProduct()
{
    auto *grid=qobject_cast<QGridLayout *>(ui->widget->layout());
    if(!grid) grid=new QGridLayout(ui->widget);
    while(auto *item=grid->takeAt(0)) { delete item->widget(); delete item; }
    grid->setContentsMargins(0,0,6,0);
    grid->setSpacing(8);
    grid->setAlignment(Qt::AlignTop);
    auto keys=productHash.keys();
    keys.sort();
    const auto filter=ui->priceInput->text().trimmed();
    int count=0;
    for(const auto &code:keys) {
        const auto p=productHash.value(code);
        if(!code.contains(filter,Qt::CaseInsensitive) && !p.name.contains(filter,Qt::CaseInsensitive)) continue;
        auto *card=new QFrame;
        card->setObjectName("card");
        auto *v=new QVBoxLayout(card);
        v->setContentsMargins(6,7,6,9);
        v->setSpacing(3);
        auto *btn=new QToolButton;
        btn->setText(p.name);
        btn->setToolTip(p.name+" · "+p.barcode);
        btn->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        btn->setFixedHeight(103);
        btn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        btn->setIcon(productIcon(p.imagePath,p.category));
        btn->setIconSize(QSize(72,72));
        btn->setEnabled(p.quantity>0);
        connect(btn,&QToolButton::clicked,this,[this,code](){
            ui->priceInput->setText(code);
            on_SearchandAdd_clicked();
        });
        v->addWidget(btn);
        auto *detail=new QLabel("<b style='color:#08765e'>¥"+money(p.priceInCent)+"</b>　余 "+QString::number(p.quantity));
        detail->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        detail->setAlignment(Qt::AlignCenter);
        detail->setStyleSheet("font-size:12px");
        v->addWidget(detail);
        grid->addWidget(card,count/3,count%3);
        ++count;
    }
    for(int i=0;i<3;i++) grid->setColumnStretch(i,1);
    if(!count) grid->addWidget(new QLabel("未找到匹配的商品"),0,0,1,3);
}

//付款按钮与付款逻辑的实现
void CashierWindow::on_payButton_clicked()
{
    qint64 total;
    if (!calculateTotal(cart.lines(), total))
    {
        QMessageBox::information(this, "提示", "请先添加有效商品。");
        return;
    }

    bool ok;
    const double input = QInputDialog::getDouble(this, "交易结算",
        QString("本次合计：%1 元\n请输入顾客付款金额：").arg(money(total)),
        0.0, 0.0, maxPaymentInCent / 100.0, 2, &ok);
    if (!ok) return;
    const qint64 paid = qRound64(input * 100);
    QString error;
    QString receipt;
    if (!CheckoutService::checkout(cart, curUser, paid, receipt, error))
    {
        QMessageBox::warning(this, "结算失败", error);
        loadData();
        loadProduct();
        return;
    }

    QMessageBox::information(this, "交易成功，小票生成", receipt);
    cart.clear();
    renderCart();
    loadData();
    loadProduct();
}

void CashierWindow::on_Hangup_clicked()
{
    const auto error = cart.toggleHold();
    if (!error.isEmpty())
        QMessageBox::information(this, "挂单提示", error);
    else
        renderCart();
}

//删除购物车内的商品
void CashierWindow::on_deleteItem_clicked()
{
    //记录用户选中的是哪一行
    int currentRow = ui->tableWidget->currentRow();

    //异常查询，没有选中行的情况：
    if(currentRow < 0)
    {
        QMessageBox::information(this,"提示","请先点击表格选中要删除的商品！");
        return;
    }

    cart.removeAt(currentRow);
    renderCart();
}

void CashierWindow::onInventoryManagementTriggered()
{
    if(!DatabaseManager::instance().sessionValid(curUser,true))
    {
        QMessageBox::warning(this,"权限不足","只有管理员账号可以打开库存管理界面。");
        return;
    }

    if(!inventoryWindow.isNull())
    {
        inventoryWindow->show();
        inventoryWindow->raise();
        inventoryWindow->activateWindow();
        return;
    }

    InventoryWidget *w = new InventoryWidget(curUser.username(),this);
    w->setWindowFlag(Qt::Window,true);
    w->setWindowModality(Qt::WindowModal);
    w->setAttribute(Qt::WA_DeleteOnClose,true);
    inventoryWindow = w;

    connect(w,&QObject::destroyed,this,[this](){
        inventoryWindow = nullptr;
        loadData();
        loadProduct();
    });

    w->show();
}

void CashierWindow::onStatisticsTriggered()
{
    if(!curUser.isEnabled())
    {
        QMessageBox::warning(this,"权限不足","请先登录系统。");
        return;
    }

    if(!statisticsDialog.isNull())
    {
        statisticsDialog->show();
        statisticsDialog->raise();
        statisticsDialog->activateWindow();
        return;
    }

    StatisticsDialog *d = new StatisticsDialog(this);
    d->setWindowFlag(Qt::Window,true);
    d->setAttribute(Qt::WA_DeleteOnClose,true);
    statisticsDialog = d;

    connect(d,&QObject::destroyed,this,[this](){
        statisticsDialog = nullptr;
    });

    d->show();
}

void CashierWindow::onLogoutTriggered()
{
    if (statisticsDialog) statisticsDialog->close();
    cart.reset();
    renderCart();
    ui->priceInput->clear();

    curUser = User();
    updateUserStatus();

    LoginDialog loginDialog(this);
    if(loginDialog.exec() != QDialog::Accepted)
    {
        close();
        return;
    }

    setCurrentUser(loginDialog.authenticatedUser());
    loadData();
    loadProduct();
}

void CashierWindow::renderCart()
{
    basketTitle->setText(QString("当前订单   ·   %1 种商品").arg(cart.lines().size()));
    ui->tableWidget->setRowCount(cart.lines().size());
    qint64 total = 0;
    for (int row = 0; row < cart.lines().size(); ++row)
    {
        const auto &line = cart.lines().at(row);
        const qint64 subtotal = line.priceInCent * line.quantity;
        total += subtotal;
        const QStringList cells{line.id, line.name, money(line.priceInCent),
                                QString::number(line.quantity), money(subtotal)};
        for (int col = 0; col < cells.size(); ++col)
            ui->tableWidget->setItem(row, col, new QTableWidgetItem(cells.at(col)));
    }
    ui->label_totalMoney->setText(money(total) + " 元");
    ui->Hangup->setText(!cart.hasHeld() ? "挂起" : "恢复");
}

void CashierWindow::updateUserStatus()
{
    bool loggedIn = curUser.isEnabled() && !curUser.username().isEmpty();
    bool isAdmin = loggedIn && curUser.isAdministrator();

    usersAction->setEnabled(isAdmin);
    dashboardAction->setEnabled(isAdmin);
    ui->actionInventoryManagement->setEnabled(isAdmin);
    ui->actionStatistics->setEnabled(loggedIn);
    ui->actionLogout->setEnabled(loggedIn);

    if(!loggedIn)
    {
        userStatusLabel->setText("未登录");
        return;
    }

    userStatusLabel->setText(QString("已登录 - %1 (%2)")
                                 .arg(curUser.username())
                                 .arg(isAdmin ? "管理员" : "收银员"));
}