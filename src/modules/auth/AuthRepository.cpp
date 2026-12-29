#include "modules/auth/AuthRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::auth {

bool AuthRepository::findByUsernameOrEmail(const QString& identifier, AccountRecord& outAccount,
                                           QString& outPasswordHash) const {
    bool found = false;
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, COALESCE(department_id,''), COALESCE(division_id,''), "
        "COALESCE(job_title_id,''), employee_code, username, full_name, COALESCE(email,''), "
        "COALESCE(birth_date,''), is_active, password_hash "
        "FROM accounts WHERE (lower(username)=lower(?) OR lower(email)=lower(?)) AND is_active=1 LIMIT 1;"_s,
        {identifier.trimmed(), identifier.trimmed()}, [&](sqlite3_stmt* s) {
            found = true;
            outAccount.id = DatabaseManager::colText(s, 0);
            outAccount.corporationId = DatabaseManager::colText(s, 1);
            outAccount.branchId = DatabaseManager::colText(s, 2);
            outAccount.departmentId = DatabaseManager::colText(s, 3);
            outAccount.divisionId = DatabaseManager::colText(s, 4);
            outAccount.jobTitleId = DatabaseManager::colText(s, 5);
            outAccount.employeeCode = DatabaseManager::colText(s, 6);
            outAccount.username = DatabaseManager::colText(s, 7);
            outAccount.fullName = DatabaseManager::colText(s, 8);
            outAccount.email = DatabaseManager::colText(s, 9);
            outAccount.birthDate = DatabaseManager::colText(s, 10);
            outAccount.isActive = DatabaseManager::colInt(s, 11) == 1;
            outPasswordHash = DatabaseManager::colText(s, 12);
        });
    return found;
}

QVector<AccountRecord> AuthRepository::listAccounts(const QString& corpId, const QString& branchId) const {
    QVector<AccountRecord> rows;
    QString sql =
        u"SELECT a.id, a.corporation_id, a.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "COALESCE(a.department_id,''), COALESCE(a.division_id,''), COALESCE(a.job_title_id,''), "
        "a.employee_code, a.username, a.full_name, COALESCE(a.email,''), COALESCE(a.birth_date,''), a.is_active, "
        "COALESCE(d.name,''), COALESCE(v.name,''), COALESCE(j.name,'') "
        "FROM accounts a "
        "LEFT JOIN corporations c ON c.id = a.corporation_id "
        "LEFT JOIN branches b ON b.id = a.branch_id "
        "LEFT JOIN accounts_departments d ON d.id = a.department_id "
        "LEFT JOIN accounts_divisions v ON v.id = a.division_id "
        "LEFT JOIN accounts_job_titles j ON j.id = a.job_title_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"a"_s, corpId, branchId);
    sql += u" ORDER BY a.employee_code ASC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        AccountRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.corporationName = DatabaseManager::colText(s, 3);
        r.branchName = DatabaseManager::colText(s, 4);
        r.departmentId = DatabaseManager::colText(s, 5);
        r.divisionId = DatabaseManager::colText(s, 6);
        r.jobTitleId = DatabaseManager::colText(s, 7);
        r.employeeCode = DatabaseManager::colText(s, 8);
        r.username = DatabaseManager::colText(s, 9);
        r.fullName = DatabaseManager::colText(s, 10);
        r.email = DatabaseManager::colText(s, 11);
        r.birthDate = DatabaseManager::colText(s, 12);
        r.isActive = DatabaseManager::colInt(s, 13) == 1;
        r.departmentName = DatabaseManager::colText(s, 14);
        r.divisionName = DatabaseManager::colText(s, 15);
        r.jobTitleName = DatabaseManager::colText(s, 16);
        rows.append(r);
    });
    for (auto& r : rows) {
        DatabaseManager::instance().query(
            u"SELECT r.name FROM accounts_role ar JOIN accounts_permissions_role r ON r.id = ar.role_id "
            "WHERE ar.account_id = ? ORDER BY r.name;"_s,
            {r.id}, [&](sqlite3_stmt* s) { r.roleNames.append(DatabaseManager::colText(s, 0)); });
    }
    return rows;
}

database::DbResult AuthRepository::createAccount(const AccountRecord& acc, const QString& passwordHash,
                                                 const QStringList& roleIds) {
    auto& db = DatabaseManager::instance();
    return db.transaction([&]() -> database::DbResult {
        const QString id = acc.id.isEmpty() ? core::PasswordHasher::generateUuid() : acc.id;
        auto r = db.execPrepared(
            u"INSERT INTO accounts(id, corporation_id, branch_id, department_id, division_id, job_title_id, "
            "employee_code, username, full_name, email, birth_date, password_hash, is_active) "
            "VALUES(?, ?, ?, NULLIF(?,''), NULLIF(?,''), NULLIF(?,''), ?, ?, ?, ?, ?, ?, ?);"_s,
            {id, acc.corporationId, acc.branchId, acc.departmentId, acc.divisionId, acc.jobTitleId,
             acc.employeeCode.trimmed(), acc.username.trimmed(), acc.fullName.trimmed(), acc.email.trimmed(),
             acc.birthDate.trimmed(), passwordHash, acc.isActive ? 1 : 0});
        if (!r.ok) return r;

        for (const QString& rid : roleIds) {
            auto rr = db.execPrepared(
                u"INSERT OR IGNORE INTO accounts_role(account_id, role_id, corporation_id, branch_id) "
                "VALUES(?, ?, ?, ?);"_s,
                {id, rid, acc.corporationId, acc.branchId});
            if (!rr.ok) return rr;
        }
        return {true, {}};
    });
}

database::DbResult AuthRepository::updateAccount(const AccountRecord& acc, const QString& newPasswordHashIfAny,
                                                 const QStringList& roleIds) {
    auto& db = DatabaseManager::instance();
    return db.transaction([&]() -> database::DbResult {
        auto r = db.execPrepared(
            u"UPDATE accounts SET department_id=NULLIF(?,''), division_id=NULLIF(?,''), job_title_id=NULLIF(?,''), "
            "employee_code=?, username=?, full_name=?, email=?, birth_date=?, is_active=?, updated_at=datetime('now') "
            "WHERE id=?;"_s,
            {acc.departmentId, acc.divisionId, acc.jobTitleId, acc.employeeCode.trimmed(), acc.username.trimmed(),
             acc.fullName.trimmed(), acc.email.trimmed(), acc.birthDate.trimmed(), acc.isActive ? 1 : 0, acc.id});
        if (!r.ok) return r;

        if (!newPasswordHashIfAny.isEmpty()) {
            auto rp = db.execPrepared(u"UPDATE accounts SET password_hash=? WHERE id=?;"_s, {newPasswordHashIfAny, acc.id});
            if (!rp.ok) return rp;
        }

        auto del = db.execPrepared(u"DELETE FROM accounts_role WHERE account_id=?;"_s, {acc.id});
        if (!del.ok) return del;
        for (const QString& rid : roleIds) {
            auto rr = db.execPrepared(
                u"INSERT OR IGNORE INTO accounts_role(account_id, role_id, corporation_id, branch_id) "
                "VALUES(?, ?, ?, ?);"_s,
                {acc.id, rid, acc.corporationId, acc.branchId});
            if (!rr.ok) return rr;
        }
        return {true, {}};
    });
}

database::DbResult AuthRepository::deleteAccount(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM accounts WHERE id=?;"_s, {id});
}

QVector<RoleRecord> AuthRepository::listRoles(const QString& corpId, const QString& branchId) const {
    QVector<RoleRecord> rows;
    QString sql =
        u"SELECT r.id, r.corporation_id, r.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "r.code, r.name, COALESCE(r.description,''), r.is_system "
        "FROM accounts_permissions_role r "
        "LEFT JOIN corporations c ON c.id = r.corporation_id "
        "LEFT JOIN branches b ON b.id = r.branch_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"r"_s, corpId, branchId);
    sql += u" ORDER BY r.is_system DESC, r.name ASC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        RoleRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.corporationName = DatabaseManager::colText(s, 3);
        r.branchName = DatabaseManager::colText(s, 4);
        r.code = DatabaseManager::colText(s, 5);
        r.name = DatabaseManager::colText(s, 6);
        r.description = DatabaseManager::colText(s, 7);
        r.isSystem = DatabaseManager::colInt(s, 8) == 1;
        rows.append(r);
    });
    return rows;
}

database::DbResult AuthRepository::upsertRole(const RoleRecord& role, const QStringList& permissionIds) {
    auto& db = DatabaseManager::instance();
    return db.transaction([&]() -> database::DbResult {
        const QString id = role.id.isEmpty() ? core::PasswordHasher::generateUuid() : role.id;
        auto r = db.execPrepared(
            u"INSERT INTO accounts_permissions_role(id, corporation_id, branch_id, code, name, description, is_system) "
            "VALUES(?, ?, ?, ?, ?, ?, ?) "
            "ON CONFLICT(id) DO UPDATE SET code=excluded.code, name=excluded.name, "
            "description=excluded.description, updated_at=datetime('now');"_s,
            {id, role.corporationId, role.branchId, role.code.trimmed().toUpper(), role.name.trimmed(),
             role.description.trimmed(), role.isSystem ? 1 : 0});
        if (!r.ok) return r;

        auto del = db.execPrepared(u"DELETE FROM accounts_role_permissions WHERE role_id=?;"_s, {id});
        if (!del.ok) return del;
        for (const QString& pid : permissionIds) {
            auto rp = db.execPrepared(
                u"INSERT OR IGNORE INTO accounts_role_permissions(role_id, permission_id, corporation_id, branch_id) "
                "VALUES(?, ?, ?, ?);"_s,
                {id, pid, role.corporationId, role.branchId});
            if (!rp.ok) return rp;
        }
        return {true, {}};
    });
}

database::DbResult AuthRepository::deleteRole(const QString& id) {
    return DatabaseManager::instance().execPrepared(
        u"DELETE FROM accounts_permissions_role WHERE id=? AND is_system=0;"_s, {id});
}

QVector<AccountRoleJunctionRecord> AuthRepository::listAccountRoleJunctions(const QString& corpId,
                                                                            const QString& branchId) const {
    QVector<AccountRoleJunctionRecord> rows;
    QString sql =
        u"SELECT ar.account_id, ar.role_id, ar.corporation_id, ar.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "a.employee_code, a.full_name, r.code, r.name, ar.created_at "
        "FROM accounts_role ar "
        "JOIN accounts a ON a.id = ar.account_id "
        "JOIN accounts_permissions_role r ON r.id = ar.role_id "
        "LEFT JOIN corporations c ON c.id = ar.corporation_id "
        "LEFT JOIN branches b ON b.id = ar.branch_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"ar"_s, corpId, branchId);
    sql += u" ORDER BY a.employee_code ASC, r.code ASC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        AccountRoleJunctionRecord r;
        r.accountId = DatabaseManager::colText(s, 0);
        r.roleId = DatabaseManager::colText(s, 1);
        r.corporationId = DatabaseManager::colText(s, 2);
        r.branchId = DatabaseManager::colText(s, 3);
        r.corporationName = DatabaseManager::colText(s, 4);
        r.branchName = DatabaseManager::colText(s, 5);
        r.employeeCode = DatabaseManager::colText(s, 6);
        r.accountName = DatabaseManager::colText(s, 7);
        r.roleCode = DatabaseManager::colText(s, 8);
        r.roleName = DatabaseManager::colText(s, 9);
        r.createdAt = DatabaseManager::colText(s, 10);
        rows.append(r);
    });
    return rows;
}

database::DbResult AuthRepository::upsertAccountRole(const QString& oldAccountId, const QString& oldRoleId,
                                                     const QString& newAccountId, const QString& newRoleId,
                                                     const QString& corpId, const QString& branchId) {
    auto& db = DatabaseManager::instance();
    return db.transaction([&]() -> database::DbResult {
        if (!oldAccountId.isEmpty() && !oldRoleId.isEmpty()) {
            auto del = db.execPrepared(u"DELETE FROM accounts_role WHERE account_id=? AND role_id=?;"_s,
                                       {oldAccountId, oldRoleId});
            if (!del.ok) return del;
        }
        return db.execPrepared(
            u"INSERT OR IGNORE INTO accounts_role(account_id, role_id, corporation_id, branch_id) "
            "VALUES(?, ?, ?, ?);"_s,
            {newAccountId, newRoleId, corpId, branchId});
    });
}

database::DbResult AuthRepository::deleteAccountRole(const QString& accountId, const QString& roleId) {
    return DatabaseManager::instance().execPrepared(
        u"DELETE FROM accounts_role WHERE account_id=? AND role_id=?;"_s, {accountId, roleId});
}

QVector<PermissionListItem> AuthRepository::listPermissions(const QString& corpId, const QString& branchId) const {
    QVector<PermissionListItem> rows;
    QString sql =
        u"SELECT p.id, p.corporation_id, p.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "p.group_code, p.code, p.name, COALESCE(p.description,'') "
        "FROM accounts_permissions_lists p "
        "LEFT JOIN corporations c ON c.id = p.corporation_id "
        "LEFT JOIN branches b ON b.id = p.branch_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"p"_s, corpId, branchId);
    sql += u" ORDER BY p.group_code, p.code;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        PermissionListItem p;
        p.id = DatabaseManager::colText(s, 0);
        p.corporationId = DatabaseManager::colText(s, 1);
        p.branchId = DatabaseManager::colText(s, 2);
        p.corporationName = DatabaseManager::colText(s, 3);
        p.branchName = DatabaseManager::colText(s, 4);
        p.groupCode = DatabaseManager::colText(s, 5);
        p.code = DatabaseManager::colText(s, 6);
        p.name = DatabaseManager::colText(s, 7);
        p.description = DatabaseManager::colText(s, 8);
        rows.append(p);
    });
    return rows;
}

database::DbResult AuthRepository::upsertPermission(const PermissionListItem& perm) {
    const QString id = perm.id.isEmpty() ? core::PasswordHasher::generateUuid() : perm.id;
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO accounts_permissions_lists(id, corporation_id, branch_id, group_code, code, name, description) "
        "VALUES(?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET group_code=excluded.group_code, code=excluded.code, "
        "name=excluded.name, description=excluded.description;"_s,
        {id, perm.corporationId, perm.branchId, perm.groupCode.trimmed().toUpper(), perm.code.trimmed(),
         perm.name.trimmed(), perm.description.trimmed()});
}

database::DbResult AuthRepository::deletePermission(const QString& id) {
    return DatabaseManager::instance().execPrepared(
        u"DELETE FROM accounts_permissions_lists WHERE id=?;"_s, {id});
}

QSet<QString> AuthRepository::getRolePermissionIds(const QString& roleId) const {
    QSet<QString> ids;
    DatabaseManager::instance().query(
        u"SELECT permission_id FROM accounts_role_permissions WHERE role_id=?;"_s, {roleId},
        [&](sqlite3_stmt* s) { ids.insert(DatabaseManager::colText(s, 0)); });
    return ids;
}

QSet<QString> AuthRepository::getAccountPermissionCodes(const QString& accountId) const {
    QSet<QString> codes;
    DatabaseManager::instance().query(
        u"SELECT DISTINCT p.code FROM accounts_role ar "
        "JOIN accounts_role_permissions rp ON rp.role_id = ar.role_id "
        "JOIN accounts_permissions_lists p ON p.id = rp.permission_id "
        "WHERE ar.account_id = ?;"_s,
        {accountId}, [&](sqlite3_stmt* s) { codes.insert(DatabaseManager::colText(s, 0)); });
    return codes;
}

QStringList AuthRepository::getAccountRoleIds(const QString& accountId) const {
    QStringList ids;
    DatabaseManager::instance().query(
        u"SELECT role_id FROM accounts_role WHERE account_id=?;"_s, {accountId},
        [&](sqlite3_stmt* s) { ids.append(DatabaseManager::colText(s, 0)); });
    return ids;
}

database::DbResult AuthRepository::createSession(const SessionRecord& session, const QString& tokenHash) {
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO accounts_sessions(id, corporation_id, branch_id, account_id, token_hash, terminal_id, "
        "device_label, expires_at, last_verified_at) VALUES(?, ?, ?, ?, ?, ?, ?, ?, datetime('now'));"_s,
        {session.id, session.corporationId, session.branchId, session.accountId, tokenHash, session.terminalId,
         session.deviceLabel, session.expiresAt});
}

bool AuthRepository::verifySessionToken(const QString& tokenHash, SessionRecord& outSession) {
    bool found = false;
    DatabaseManager::instance().query(
        u"SELECT s.id, s.corporation_id, s.branch_id, s.account_id, a.username, a.full_name, a.employee_code, "
        "c.name, b.name, s.terminal_id, COALESCE(s.device_label,''), s.expires_at "
        "FROM accounts_sessions s "
        "JOIN accounts a ON a.id = s.account_id "
        "JOIN corporations c ON c.id = s.corporation_id "
        "JOIN branches b ON b.id = s.branch_id "
        "WHERE s.token_hash=? AND s.logout_at IS NULL AND s.revoked_at IS NULL "
        "AND s.expires_at > datetime('now') AND a.is_active = 1 LIMIT 1;"_s,
        {tokenHash}, [&](sqlite3_stmt* s) {
            found = true;
            outSession.id = DatabaseManager::colText(s, 0);
            outSession.corporationId = DatabaseManager::colText(s, 1);
            outSession.branchId = DatabaseManager::colText(s, 2);
            outSession.accountId = DatabaseManager::colText(s, 3);
            outSession.username = DatabaseManager::colText(s, 4);
            outSession.fullName = DatabaseManager::colText(s, 5);
            outSession.employeeCode = DatabaseManager::colText(s, 6);
            outSession.corpName = DatabaseManager::colText(s, 7);
            outSession.branchName = DatabaseManager::colText(s, 8);
            outSession.terminalId = DatabaseManager::colText(s, 9);
            outSession.deviceLabel = DatabaseManager::colText(s, 10);
            outSession.expiresAt = DatabaseManager::colText(s, 11);
            outSession.loggedIn = true;
        });
    if (found) {
        DatabaseManager::instance().execPrepared(
            u"UPDATE accounts_sessions SET last_verified_at=datetime('now') WHERE id=?;"_s, {outSession.id});
        outSession.permissions = getAccountPermissionCodes(outSession.accountId);
    }
    return found;
}

database::DbResult AuthRepository::revokeSession(const QString& tokenHash) {
    return DatabaseManager::instance().execPrepared(
        u"UPDATE accounts_sessions SET logout_at=datetime('now') WHERE token_hash=?;"_s, {tokenHash});
}

QVector<SessionRecord> AuthRepository::listActiveSessions(const QString& corpId, const QString& branchId) const {
    QVector<SessionRecord> rows;
    QString sql =
        u"SELECT s.id, s.corporation_id, s.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "s.account_id, a.username, a.full_name, s.terminal_id, COALESCE(s.device_label,''), s.expires_at "
        "FROM accounts_sessions s "
        "JOIN accounts a ON a.id = s.account_id "
        "LEFT JOIN corporations c ON c.id = s.corporation_id "
        "LEFT JOIN branches b ON b.id = s.branch_id "
        "WHERE s.logout_at IS NULL AND s.revoked_at IS NULL "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"s"_s, corpId, branchId);
    sql += u" ORDER BY s.created_at DESC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        SessionRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.corpName = DatabaseManager::colText(s, 3);
        r.branchName = DatabaseManager::colText(s, 4);
        r.accountId = DatabaseManager::colText(s, 5);
        r.username = DatabaseManager::colText(s, 6);
        r.fullName = DatabaseManager::colText(s, 7);
        r.terminalId = DatabaseManager::colText(s, 8);
        r.deviceLabel = DatabaseManager::colText(s, 9);
        r.expiresAt = DatabaseManager::colText(s, 10);
        r.loggedIn = true;
        rows.append(r);
    });
    return rows;
}

} // namespace salaryreport::modules::auth
