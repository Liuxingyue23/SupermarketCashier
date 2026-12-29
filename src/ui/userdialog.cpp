#include "userdialog.h"
#include "../data/databasemanager.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
QString roleName(const User &user)
{
    return user.isAdministrator() ? "管理员" : "收银员";
}

enum class Operation { Create, Reset, Role };

bool editUser(QWidget *parent, const User &actor, const User &target, Operation operation)
{
    QDialog form(parent);
    const bool create=operation==Operation::Create;
    const bool reset=operation==Operation::Reset;
    form.setWindowTitle(create ? "创建账号" : reset ? "重置密码" : "修改权限");
    form.setMinimumWidth(400);
    auto *layout=new QVBoxLayout(&form);
    auto *fields=new QFormLayout;
    layout->addLayout(fields);
    auto *name=new QLineEdit(target.username());
    name->setObjectName("accountName");
    name->setReadOnly(!create);
    fields->addRow("用户名",name);
    auto *role=new QComboBox(&form);
    role->setObjectName("accountRole");
    role->addItems({"收银员","管理员"});
    role->setCurrentIndex(target.isAdministrator()?1:0);
    if (!reset) fields->addRow("角色",role);
    else role->hide();
    auto *password=new QLineEdit(&form);
    auto *confirm=new QLineEdit(&form);
    password->setObjectName("newPassword");
    confirm->setObjectName("confirmPassword");
    password->setPlaceholderText("至少 8 位");
    for (auto *line:{password,confirm}) line->setEchoMode(QLineEdit::Password);
    if (create || reset) {
        fields->addRow("新密码",password);
        fields->addRow("确认密码",confirm);
    } else {
        password->hide();
        confirm->hide();
    }
    auto *hint=new QLabel(create ? "管理员可以管理账号、库存和退款，请谨慎授权。" :
        "保存后，该账号需重新登录。");
    hint->setWordWrap(true);
    hint->setTextFormat(Qt::PlainText);
    layout->addWidget(hint);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
    auto *save=buttons->button(QDialogButtonBox::Save);
    save->setObjectName("saveAccount");
    save->setText(create ? "创建" : reset ? "确认重置" : "保存权限");
    buttons->button(QDialogButtonBox::Cancel)->setText("取消");
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&form,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&form,[&](){
        auto &db=DatabaseManager::instance();
        const auto selected=role->currentIndex()==1 ? UserRole::Administrator : UserRole::Cashier;
        hint->setStyleSheet("color:#ab3929;");
        if (name->text().trimmed().isEmpty()) {hint->setText("请输入用户名。");return;}
        if (create || reset) {
            if (password->text().trimmed().size()<8) {hint->setText("密码至少 8 位。");return;}
            if (password->text()!=confirm->text()) {hint->setText("两次输入的密码不一致。");return;}
        } else if (selected==target.role()) {hint->setText("请先选择新角色。");return;}
        bool ok=false;
        if (create)
            ok=db.createAccount(actor,User(0,name->text().trimmed(),password->text(),selected,AccountStatus::Enabled));
        else if (reset) ok=db.resetPassword(actor,target,password->text());
        else ok=db.setRole(actor,target,selected);
        if (!ok) {hint->setText(db.lastError());return;}
        form.accept();
    });
    return form.exec()==QDialog::Accepted;
}
}

void showUserDialog(QWidget *parent, const User &actor)
{
    auto &db=DatabaseManager::instance();
    if (!db.sessionValid(actor,true)) return;
    QDialog dialog(parent);
    dialog.setWindowTitle("用户管理");
    dialog.resize(820,510);
    auto *layout=new QVBoxLayout(&dialog);
    layout->setContentsMargins(22,20,22,20);
    layout->setSpacing(14);
    auto *toolbar=new QHBoxLayout;
    auto *heading=new QLabel("用户管理");
    heading->setStyleSheet("font-size:22px;font-weight:bold");
    toolbar->addWidget(heading);
    toolbar->addStretch();
    auto *search=new QLineEdit;
    search->setPlaceholderText("搜索用户名");
    search->setClearButtonEnabled(true);
    toolbar->addWidget(search);
    auto *refresh=new QPushButton("刷新");
    auto *create=new QPushButton("＋ 创建账号");
    create->setObjectName("createAccount");
    create->setStyleSheet("background:#08765e;color:white;font-weight:bold;");
    toolbar->addWidget(refresh);
    toolbar->addWidget(create);
    layout->addLayout(toolbar);
    auto *table=new QTableWidget(0,4);
    table->setObjectName("accounts");
    table->setHorizontalHeaderLabels({"编号","用户名","角色","账号状态"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(44);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    layout->addWidget(table);
    auto *note=new QLabel;
    note->setTextFormat(Qt::PlainText);
    note->setWordWrap(true);
    layout->addWidget(note);
    auto *actions=new QHBoxLayout;
    auto *reset=new QPushButton("重置密码");
    auto *role=new QPushButton("修改权限");
    auto *toggle=new QPushButton("停用账号");
    reset->setObjectName("resetAccount");
    role->setObjectName("changeRole");
    toggle->setObjectName("toggleAccount");
    for (auto *button:{reset,role,toggle}) actions->addWidget(button);
    actions->addStretch();
    auto *done=new QPushButton("完成");
    actions->addWidget(done);
    layout->addLayout(actions);
    QList<User> users;
    auto selected=[&]() {
        const int row=table->currentRow();
        return row<0 || row>=users.size() || table->isRowHidden(row) ? User() : users.at(row);
    };
    auto update=[&](){
        const auto user=selected();
        const bool editable=user.userId()>0 && user.userId()!=actor.userId();
        for(auto *button:{reset,role,toggle}) button->setEnabled(editable);
        toggle->setText(user.userId() && !user.isEnabled() ? "启用账号" : "停用账号");
        note->setText(user.userId()==actor.userId() ? "当前登录账号受到保护。请在收银菜单中修改自己的密码。" :
            "选中账号进行管理。停用会阻止登录，历史订单仍会保留。");
    };
    auto filter=[&](){
        for(int row=0;row<users.size();++row)
            table->setRowHidden(row,!users[row].username().contains(search->text().trimmed(),Qt::CaseInsensitive));
        update();
    };
    auto reload=[&](){
        const int id=selected().userId();
        table->setRowCount(0);
        if (!db.listAccounts(actor,users)) {
            update();
            note->setText(db.lastError());
            return;
        }
        table->setRowCount(users.size());
        for(int row=0;row<users.size();++row) {
            const auto &u=users.at(row);
            const QStringList cells{QString::number(u.userId()),u.username()+(u.userId()==actor.userId()?"（当前）":""),
                                    roleName(u),u.isEnabled()?"已启用":"已停用"};
            for(int col=0;col<cells.size();++col) {
                auto *item=new QTableWidgetItem(cells[col]);
                item->setTextAlignment(Qt::AlignCenter);
                if (col==3) item->setForeground(QColor(u.isEnabled()?"#08765e":"#ac3929"));
                table->setItem(row,col,item);
            }
            if (id==u.userId()) table->selectRow(row);
        }
        filter();
    };
    QObject::connect(search,&QLineEdit::textChanged,&dialog,filter);
    QObject::connect(table,&QTableWidget::currentCellChanged,&dialog,update);
    QObject::connect(refresh,&QPushButton::clicked,&dialog,reload);
    QObject::connect(done,&QPushButton::clicked,&dialog,&QDialog::accept);
    QObject::connect(create,&QPushButton::clicked,&dialog,[&](){
        if (editUser(&dialog,actor,User(),Operation::Create)) {
            search->clear();reload();note->setText("账号已创建，可使用新密码登录。");
        }
    });
    for(auto *button:{reset,role})
        QObject::connect(button,&QPushButton::clicked,&dialog,[&,button](){
            if (editUser(&dialog,actor,selected(),button==reset?Operation::Reset:Operation::Role)) {
                reload();note->setText(button==reset?"密码已重置。":"权限已更新，账号需重新登录。");
            }
        });
    QObject::connect(toggle,&QPushButton::clicked,&dialog,[&](){
        const auto target=selected();
        const QString verb=target.isEnabled()?"停用":"启用";
        QMessageBox ask(QMessageBox::Question,"确认操作","确定"+verb+"账号“"+target.username()+"”吗？",
                        QMessageBox::Yes|QMessageBox::Cancel,&dialog);
        ask.setTextFormat(Qt::PlainText);
        ask.setDefaultButton(QMessageBox::Cancel);
        ask.button(QMessageBox::Yes)->setText("确认"+verb);
        ask.button(QMessageBox::Cancel)->setText("取消");
        if (ask.exec()!=QMessageBox::Yes) return;
        const bool ok=db.setEnabled(actor,target,!target.isEnabled());
        const auto message=ok ? "账号已"+verb+"。" : db.lastError();
        reload();note->setText(message);
    });
    reload();
    dialog.exec();
}
