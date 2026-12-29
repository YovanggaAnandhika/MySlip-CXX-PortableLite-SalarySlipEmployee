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
    return listAccountsPaged(corpId, branchId, -1, 0).items;
}

PagedResult<AccountRecord> AuthRepository::listAccountsPaged(const QString& corpId, const QString& branchId, int limit,
                                                             int offset) const {
    PagedResult<AccountRecord> res;
    QString where = u"accounts a WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"a"_s, corpId, branchId);
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql =
        u"SELECT a.id, a.corporation_id, a.branch_id, COALESCE(a.department_id,''), COALESCE(a.division_id,''), "
        "COALESCE(a.job_title_id,''), a.employee_code, a.username, a.full_name, COALESCE(a.email,''), "
        "COALESCE(a.birth_date,''), a.is_active FROM "_s +
        where + u" ORDER BY a.employee_code ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        AccountRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.departmentId = DatabaseManager::colText(s, 3);
        r.divisionId = DatabaseManager::colText(s, 4);
        r.jobTitleId = DatabaseManager::colText(s, 5);
        r.employeeCode = DatabaseManager::colText(s, 6);
        r.username = DatabaseManager::colText(s, 7);
        r.fullName = DatabaseManager::colText(s, 8);
        r.email = DatabaseManager::colText(s, 9);
        r.birthDate = DatabaseManager::colText(s, 10);
        r.isActive = DatabaseManager::colInt(s, 11) == 1;
        res.items.append(r);
    });
    return res;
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

database::DbResult AuthRepository::updateSelfProfile(const QString& accountId, const QString& fullName,
                                                     const QString& username, const QString& currentPassword,
                                                     const QString& newPassword) {
    const QString cleanName = fullName.trimmed();
    const QString cleanUser = username.trimmed();
    if (accountId.trimmed().isEmpty()) return {false, u"Akun tidak valid."_s};
    if (cleanName.isEmpty() || cleanUser.isEmpty()) return {false, u"Nama lengkap dan username wajib diisi."_s};

    auto& db = DatabaseManager::instance();
    return db.transaction([&]() -> database::DbResult {
        int dup = 0;
        db.query(u"SELECT count(*) FROM accounts WHERE lower(username)=lower(?) AND id!=?;"_s,
                 {cleanUser, accountId}, [&](sqlite3_stmt* s) { dup = DatabaseManager::colInt(s, 0); });
        if (dup > 0) return {false, u"Username sudah digunakan akun lain."_s};

        if (!newPassword.isEmpty()) {
            if (newPassword.size() < 4) return {false, u"Password baru minimal 4 karakter."_s};
            QString storedHash;
            db.query(u"SELECT password_hash FROM accounts WHERE id=? LIMIT 1;"_s, {accountId},
                     [&](sqlite3_stmt* s) { storedHash = DatabaseManager::colText(s, 0); });
            if (!core::PasswordHasher::verifyPassword(currentPassword, storedHash)) {
                return {false, u"Password lama tidak sesuai."_s};
            }
            const QString newHash = core::PasswordHasher::hashPassword(newPassword);
            return db.execPrepared(
                u"UPDATE accounts SET full_name=?, username=?, password_hash=?, updated_at=datetime('now') WHERE id=?;"_s,
                {cleanName, cleanUser, newHash, accountId});
        }

        return db.execPrepared(
            u"UPDATE accounts SET full_name=?, username=?, updated_at=datetime('now') WHERE id=?;"_s,
            {cleanName, cleanUser, accountId});
    });
}

database::DbResult AuthRepository::deleteAccount(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM accounts WHERE id=?;"_s, {id});
}

} // namespace salaryreport::modules::auth
