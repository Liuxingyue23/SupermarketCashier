#pragma once
#include "../models/user.h"
#include <QSqlDatabase>
#include <QList>

class UserRepository
{
public:
    bool authenticateUser(
        const QString &username,
        const QString &password,
        User &user);

    bool sessionValid(const User &actor, bool administrator = false) const;
    bool listAccounts(const User &actor, QList<User> &accounts);
    bool createAccount(const User &actor, const User &account);
    bool resetPassword(const User &actor, const User &target, const QString &password);
    bool setRole(const User &actor, const User &target, UserRole role);
    bool setEnabled(const User &actor, const User &target, bool enabled);

    bool needsSetup() const;
    bool setupAdmin(const QString &password);
    bool changePassword(const User &user, const QString &password);
    bool addUser(const User &user);
    bool deleteUser(int userId);
    bool deleteUserByName(const QString &username);

    QString lastError() const;

protected:
    bool createUserTable();
    bool migratePasswords();

    QSqlDatabase m_db;
    QString m_lastError;

private:
    enum class Field { Password, Role, Status };
    bool editAccount(const User &actor, const User &target, Field field, const QString &value);
    bool insertAccount(const User &user, const User *actor);
};
