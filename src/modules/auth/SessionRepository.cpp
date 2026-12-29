#include "modules/auth/AuthRepository.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::auth {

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
        "s.terminal_id, COALESCE(s.device_label,''), s.expires_at "
        "FROM accounts_sessions s "
        "JOIN accounts a ON a.id = s.account_id "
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
            outSession.terminalId = DatabaseManager::colText(s, 7);
            outSession.deviceLabel = DatabaseManager::colText(s, 8);
            outSession.expiresAt = DatabaseManager::colText(s, 9);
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

database::DbResult AuthRepository::deleteSession(const QString& tokenHash) {
    return DatabaseManager::instance().execPrepared(
        u"DELETE FROM accounts_sessions WHERE token_hash=?;"_s, {tokenHash});
}

QVector<SessionRecord> AuthRepository::listActiveSessions(const QString& corpId, const QString& branchId) const {
    return listActiveSessionsPaged(corpId, branchId, -1, 0).items;
}

PagedResult<SessionRecord> AuthRepository::listActiveSessionsPaged(const QString& corpId, const QString& branchId,
                                                                   int limit, int offset) const {
    PagedResult<SessionRecord> res;
    QString where = u"accounts_sessions s WHERE s.logout_at IS NULL AND s.revoked_at IS NULL"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"s"_s, corpId, branchId);
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql = u"SELECT s.id, s.corporation_id, s.branch_id, s.account_id, s.terminal_id, "
                  "COALESCE(s.device_label,''), s.expires_at FROM "_s +
                  where + u" ORDER BY s.created_at DESC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        SessionRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.accountId = DatabaseManager::colText(s, 3);
        r.terminalId = DatabaseManager::colText(s, 4);
        r.deviceLabel = DatabaseManager::colText(s, 5);
        r.expiresAt = DatabaseManager::colText(s, 6);
        r.loggedIn = true;
        res.items.append(r);
    });
    return res;
}

} // namespace salaryreport::modules::auth
