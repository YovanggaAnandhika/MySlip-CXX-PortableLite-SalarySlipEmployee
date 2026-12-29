#include "modules/auth/AuthRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::auth {

QVector<RoleRecord> AuthRepository::listRoles(const QString& corpId, const QString& branchId) const {
    return listRolesPaged(corpId, branchId, -1, 0).items;
}

PagedResult<RoleRecord> AuthRepository::listRolesPaged(const QString& corpId, const QString& branchId, int limit,
                                                       int offset) const {
    PagedResult<RoleRecord> res;
    QString where = u"accounts_permissions_role r WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"r"_s, corpId, branchId);
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql = u"SELECT r.id, r.corporation_id, r.branch_id, r.code, r.name, COALESCE(r.description,''), r.is_system FROM "_s +
                  where + u" ORDER BY r.is_system DESC, r.name ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        RoleRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.code = DatabaseManager::colText(s, 3);
        r.name = DatabaseManager::colText(s, 4);
        r.description = DatabaseManager::colText(s, 5);
        r.isSystem = DatabaseManager::colInt(s, 6) == 1;
        res.items.append(r);
    });
    return res;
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
    return listAccountRoleJunctionsPaged(corpId, branchId, -1, 0).items;
}

PagedResult<AccountRoleJunctionRecord> AuthRepository::listAccountRoleJunctionsPaged(const QString& corpId,
                                                                                     const QString& branchId, int limit,
                                                                                     int offset) const {
    PagedResult<AccountRoleJunctionRecord> res;
    QString where = u"accounts_role ar WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"ar"_s, corpId, branchId);
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql = u"SELECT ar.account_id, ar.role_id, ar.corporation_id, ar.branch_id, ar.created_at FROM "_s +
                  where + u" ORDER BY ar.created_at DESC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        AccountRoleJunctionRecord r;
        r.accountId = DatabaseManager::colText(s, 0);
        r.roleId = DatabaseManager::colText(s, 1);
        r.corporationId = DatabaseManager::colText(s, 2);
        r.branchId = DatabaseManager::colText(s, 3);
        r.createdAt = DatabaseManager::colText(s, 4);
        res.items.append(r);
    });
    return res;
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
    return listPermissionsPaged(corpId, branchId, -1, 0).items;
}

PagedResult<PermissionListItem> AuthRepository::listPermissionsPaged(const QString& corpId, const QString& branchId,
                                                                     int limit, int offset) const {
    PagedResult<PermissionListItem> res;
    QString where = u"accounts_permissions_lists p WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"p"_s, corpId, branchId);
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql = u"SELECT p.id, p.corporation_id, p.branch_id, p.group_code, p.code, p.name, COALESCE(p.description,'') FROM "_s +
                  where + u" ORDER BY p.group_code, p.code"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        PermissionListItem p;
        p.id = DatabaseManager::colText(s, 0);
        p.corporationId = DatabaseManager::colText(s, 1);
        p.branchId = DatabaseManager::colText(s, 2);
        p.groupCode = DatabaseManager::colText(s, 3);
        p.code = DatabaseManager::colText(s, 4);
        p.name = DatabaseManager::colText(s, 5);
        p.description = DatabaseManager::colText(s, 6);
        res.items.append(p);
    });
    return res;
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
    DatabaseManager::instance().query(
        u"SELECT 1 FROM accounts_role ar "
        "JOIN accounts_permissions_role r ON r.id = ar.role_id "
        "WHERE ar.account_id = ? AND r.code = 'SUPER_ADMIN' LIMIT 1;"_s,
        {accountId}, [&](sqlite3_stmt*) { codes.insert(u"*"_s); });
    if (codes.isEmpty()) {
        DatabaseManager::instance().query(
            u"SELECT 1 FROM accounts WHERE id = ? AND employee_code = 'ADMIN-001' LIMIT 1;"_s,
            {accountId}, [&](sqlite3_stmt*) { codes.insert(u"*"_s); });
    }
    return codes;
}

QStringList AuthRepository::getAccountRoleIds(const QString& accountId) const {
    QStringList ids;
    DatabaseManager::instance().query(
        u"SELECT role_id FROM accounts_role WHERE account_id=?;"_s, {accountId},
        [&](sqlite3_stmt* s) { ids.append(DatabaseManager::colText(s, 0)); });
    return ids;
}

} // namespace salaryreport::modules::auth
