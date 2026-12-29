#include "user_repository.h"

#include "product_repository.h"

#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QSqlRecord>
#include <QSqlError>
#include <QSqlQuery>

namespace {
QString passwordHash(const QString &password, QByteArray salt = {})
{
    if (salt.isEmpty())
    {
        salt.resize(16);
        for (auto &byte : salt)
            byte = static_cast<char>(QRandomGenerator::system()->generate());
    }
    const auto key = QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256, password.toUtf8(), salt, 600000, 32);
    if (key.size() != 32) return {};
    return "pbkdf2-sha256$600000$" + QString::fromLatin1(salt.toHex())
           + "$" + QString::fromLatin1(key.toHex());
}

bool matches(const QString &password, const QString &stored)
{
    const auto fields = stored.split('$');
    if (fields.size() != 4 || fields[2].size() != 32) return false;
    const auto actual = passwordHash(password, QByteArray::fromHex(fields[2].toLatin1()));
    if (actual.isEmpty() || stored.size() != actual.size()) return false;
    unsigned difference = 0;
    for (int i = 0; i < stored.size(); ++i)
        difference |= stored.at(i).unicode() ^ actual.at(i).unicode();
    return difference == 0;
}
}

bool UserRepository::authenticateUser(
    const QString &username,
    const QString &password,
    User &user)
{
    QSqlQuery query(m_db);
    query.prepare(
        "SELECT user_id, username, password, role, status, session_revision "
        "FROM users "
        "WHERE username = :name");
    query.bindValue(":name", username);
    user = User();

    if (!query.exec())
    {
        m_lastError = query.lastError().text();
        return false;
    }

    if (!query.next() || !matches(password, query.value("password").toString()))
    {
        m_lastError = "用户名或密码错误，请重试！";
        return false;
    }

    const UserRole role =
        query.value("role").toString()
            == "Administrator"
        ? UserRole::Administrator
        : UserRole::Cashier;
    const AccountStatus status =
        query.value("status").toInt() == 1
        ? AccountStatus::Enabled
        : AccountStatus::Disabled;

    if (status == AccountStatus::Disabled)
    {
        m_lastError =
            "该账号已被停用，请联系系统管理员！";
        return false;
    }

    user = User(
        query.value("user_id").toInt(),
        query.value("username").toString(),
        QString(),
        role,
        status, query.value("session_revision").toInt());
    m_lastError.clear();
    return true;
}

namespace {
const QString adminGuard =
    "EXISTS(SELECT 1 FROM users AS actor WHERE actor.user_id=:actor "
    "AND actor.username=:actorName AND actor.session_revision=:revision "
    "AND actor.status=1 AND actor.role='Administrator')";

void bindActor(QSqlQuery &query,const User &actor)
{
    query.bindValue(":actor",actor.userId());
    query.bindValue(":actorName",actor.username());
    query.bindValue(":revision",actor.revision());
}
}

bool UserRepository::sessionValid(const User &actor,bool administrator) const
{
    if (!actor.isEnabled() || (administrator && !actor.isAdministrator())) return false;
    QSqlQuery q(m_db);
    q.prepare("SELECT 1 FROM users WHERE user_id=? AND username=? AND status=1 "
              "AND session_revision=? AND role=?");
    q.addBindValue(actor.userId());
    q.addBindValue(actor.username());
    q.addBindValue(actor.revision());
    q.addBindValue(actor.isAdministrator() ? "Administrator" : "Cashier");
    return q.exec() && q.next();
}

bool UserRepository::listAccounts(const User &actor,QList<User> &accounts)
{
    accounts.clear();
    if (!sessionValid(actor,true)) { m_lastError="管理员权限已失效，请重新登录。"; return false; }
    QSqlQuery q(m_db);
    q.prepare("SELECT user_id,username,role,status,session_revision FROM users WHERE "+adminGuard+" ORDER BY user_id");
    bindActor(q,actor);
    if (!q.exec()) { m_lastError=q.lastError().text(); return false; }
    while (q.next())
        accounts.append(User(q.value(0).toInt(),q.value(1).toString(),{},
            q.value(2).toString()=="Administrator" ? UserRole::Administrator : UserRole::Cashier,
            q.value(3).toInt()==1 ? AccountStatus::Enabled : AccountStatus::Disabled,
            q.value(4).toInt()));
    m_lastError.clear();
    return true;
}

bool UserRepository::createAccount(const User &actor,const User &account)
{
    if (!sessionValid(actor,true)) { m_lastError="仅管理员能够创建账号。"; return false; }
    return insertAccount(account,&actor);
}

bool UserRepository::addUser(const User &user)
{
    return insertAccount(user,nullptr);
}

bool UserRepository::insertAccount(const User &user,const User *actor)
{
    QSqlQuery query(m_db);
    QString sql="INSERT INTO users(username,password,role,status) SELECT :name,:password,:role,:status";
    if (actor) sql+=" WHERE "+adminGuard;
    query.prepare(sql);
    if (actor) bindActor(query,*actor);
    query.bindValue(":name",user.username().trimmed());
    if (user.password().trimmed().size()<8 || user.username().trimmed().isEmpty())
    {
        m_lastError="用户名不能为空，密码至少 8 位";
        return false;
    }
    const auto hash = passwordHash(user.password());
    if (user.password().isEmpty() || hash.isEmpty() || user.username().trimmed().isEmpty())
    {
        m_lastError = "用户名或密码为空，或密码摘要生成失败。";
        return false;
    }
    query.bindValue(":password", hash);
    query.bindValue(
        ":role",
        user.role() == UserRole::Administrator
        ? "Administrator"
        : "Cashier");
    query.bindValue(
        ":status",
        user.status() == AccountStatus::Enabled
        ? 1
        : 0);

    if (!query.exec() || query.numRowsAffected()!=1)
    {
        m_lastError = query.lastError().text().contains("UNIQUE") ?
            "用户名已存在，请更换用户名。" : "账号创建失败，请检查管理员权限。";
        return false;
    }

    m_lastError.clear();
    return true;
}

bool UserRepository::deleteUser(int userId)
{
    QSqlQuery query(m_db);
    query.prepare(
        "DELETE FROM users WHERE user_id = :id");
    query.bindValue(":id", userId);

    if (!query.exec())
    {
        m_lastError = query.lastError().text();
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        m_lastError = "未找到需要删除的用户。";
        return false;
    }

    m_lastError.clear();
    return true;
}

bool UserRepository::deleteUserByName(
    const QString &username)
{
    QSqlQuery query(m_db);
    query.prepare(
        "DELETE FROM users WHERE username = :name");
    query.bindValue(":name", username);

    if (!query.exec())
    {
        m_lastError = query.lastError().text();
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        m_lastError = "未找到需要删除的用户。";
        return false;
    }

    m_lastError.clear();
    return true;
}

QString UserRepository::lastError() const
{
    return m_lastError;
}

bool UserRepository::createUserTable()
{
    QSqlQuery query(m_db);

    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS users("
            "user_id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "username TEXT UNIQUE NOT NULL,"
            "password TEXT NOT NULL,"
            "role TEXT NOT NULL,"
            "status INTEGER NOT NULL)"))
    {
        m_lastError = query.lastError().text();
        return false;
    }

    return true;
}

bool UserRepository::migratePasswords()
{
    // 使用单独的版本列，旧密码中即使包含分隔符也能正常迁移。
    if (!m_db.transaction()) { m_lastError = m_db.lastError().text(); return false; }
    QSqlQuery q(m_db);
    auto fail = [&](const QString &error) {
        m_lastError = error;
        m_db.rollback();
        return false;
    };
    if (!m_db.record("users").contains("session_revision")
        && !q.exec("ALTER TABLE users ADD COLUMN session_revision INTEGER NOT NULL DEFAULT 0"))
        return fail(q.lastError().text());
    if (!m_db.record("users").contains("password_version"))
    {
        if (!q.exec("ALTER TABLE users ADD COLUMN password_version INTEGER NOT NULL DEFAULT 1"))
            return fail(q.lastError().text());
        if (!q.exec("SELECT user_id,password FROM users")) return fail(q.lastError().text());
        QList<QPair<int,QString>> rows;
        while (q.next()) rows.append({q.value(0).toInt(), q.value(1).toString()});
        if (q.lastError().isValid()) return fail(q.lastError().text());
        q.finish();
        for (const auto &row : rows)
        {
            const QString hash = passwordHash(row.second);
            if (hash.isEmpty()) return fail("密码迁移失败");
            q.prepare("UPDATE users SET password=? WHERE user_id=?");
            q.addBindValue(hash);
            q.addBindValue(row.first);
            if (!q.exec()) return fail(q.lastError().text());
        }
    }
    if (!q.exec("CREATE TRIGGER IF NOT EXISTS users_revoke_session "
                "AFTER UPDATE OF password,role,status ON users "
                "WHEN NEW.password<>OLD.password OR NEW.role<>OLD.role OR NEW.status<>OLD.status "
                "BEGIN UPDATE users SET session_revision=OLD.session_revision+1 WHERE user_id=NEW.user_id; END"))
        return fail(q.lastError().text());
    if (!m_db.commit()) return fail(m_db.lastError().text());
    return true;
}

bool UserRepository::needsSetup() const
{
    QSqlQuery q("SELECT NOT EXISTS(SELECT 1 FROM users)", m_db);
    return q.next() && q.value(0).toBool();
}

bool UserRepository::setupAdmin(const QString &password)
{
    if (!needsSetup() || password.trimmed().size() < 8)
    {
        m_lastError = "仅空用户库可初始化，密码至少 8 位。";
        return false;
    }
    return addUser(User(0, "admin", password, UserRole::Administrator, AccountStatus::Enabled));
}

bool UserRepository::changePassword(const User &user, const QString &password)
{
    if (!user.isEnabled() || password.trimmed().size() < 8)
    {
        m_lastError = "请登录并设置至少 8 位密码。";
        return false;
    }
    const QString hash = passwordHash(password);
    if (hash.isEmpty()) { m_lastError = "密码摘要生成失败"; return false; }
    QSqlQuery q(m_db);
    q.prepare("UPDATE users SET password=? WHERE user_id=? AND status=1 AND session_revision=?");
    q.addBindValue(hash);
    q.addBindValue(user.userId());
    q.addBindValue(user.revision());
    if (!q.exec() || q.numRowsAffected() != 1)
    {
        m_lastError = "账号不存在或密码更新失败";
        return false;
    }
    return true;
}

bool UserRepository::editAccount(const User &actor,const User &target,Field field,const QString &value)
{
    if (!sessionValid(actor,true) || actor.userId()==target.userId()) {
        m_lastError="仅可管理其他账号。请使用“修改密码”修改当前账号密码。";
        return false;
    }
    QString column, stored=value;
    switch (field) {
    case Field::Password:
        if (value.trimmed().size()<8) { m_lastError="密码至少 8 位。"; return false; }
        column="password";
        stored=passwordHash(value);
        if (stored.isEmpty()) { m_lastError="密码摘要生成失败。"; return false; }
        break;
    case Field::Role: column="role"; break;
    case Field::Status: column="status"; break;
    }
    // 检查操作者和目标的版本，避免两个管理员用旧列表覆盖新权限。
    QSqlQuery q(m_db);
    q.prepare("UPDATE users SET "+column+"=:value WHERE user_id=:target "
              "AND session_revision=:expected AND "+adminGuard);
    bindActor(q,actor);
    q.bindValue(":value",stored);
    q.bindValue(":target",target.userId());
    q.bindValue(":expected",target.revision());
    if (!q.exec() || q.numRowsAffected()!=1) {
        m_lastError="权限或目标账号已变化，请刷新列表后重试。";
        return false;
    }
    m_lastError.clear();
    return true;
}

bool UserRepository::resetPassword(const User &actor,const User &target,const QString &password)
{
    return editAccount(actor,target,Field::Password,password);
}

bool UserRepository::setRole(const User &actor,const User &target,UserRole role)
{
    return editAccount(actor,target,Field::Role,role==UserRole::Administrator?"Administrator":"Cashier");
}

bool UserRepository::setEnabled(const User &actor,const User &target,bool enabled)
{
    return editAccount(actor,target,Field::Status,enabled?"1":"0");
}
