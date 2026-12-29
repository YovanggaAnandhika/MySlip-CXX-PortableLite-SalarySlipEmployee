#include "modules/auth/AuthService.h"

#include "core/crypto/PasswordHasher.h"
#include "database/DatabaseManager.h"

#include <QDateTime>
#include <QHostInfo>
#include <QSettings>
#include <sqlite3.h>

using namespace Qt::StringLiterals;

namespace salaryreport::modules::auth {

namespace {
SessionRecord& globalSession() {
    static SessionRecord s;
    return s;
}
} // namespace

SessionRecord AuthService::currentSession() {
    return globalSession();
}

void AuthService::setCurrentSession(const SessionRecord& session) {
    globalSession() = session;
}

bool AuthService::hasPermission(const QString& permissionCode) {
    const auto& s = globalSession();
    if (!s.loggedIn) return false;
    return s.permissions.contains(permissionCode);
}

LoginOutcome AuthService::login(const QString& usernameOrEmail, const QString& password) {
    if (!database::DatabaseManager::instance().isOpen()) {
        return {false, u"Database SQLite terenkripsi belum dibuka. Periksa Local Config."_s, {}};
    }
    AccountRecord acc;
    QString storedHash;
    if (!repo_.findByUsernameOrEmail(usernameOrEmail, acc, storedHash)) {
        return {false, u"Username atau email tidak ditemukan / tidak aktif."_s, {}};
    }
    if (!core::PasswordHasher::verifyPassword(password, storedHash)) {
        return {false, u"Password salah."_s, {}};
    }

    const QString rawToken = core::PasswordHasher::generateUuid() + core::PasswordHasher::generateUuid();
    const QString tokenHash = core::PasswordHasher::sha256Hex(rawToken);

    SessionRecord sess;
    sess.id = core::PasswordHasher::generateUuid();
    sess.corporationId = acc.corporationId;
    sess.branchId = acc.branchId;
    sess.accountId = acc.id;
    sess.username = acc.username;
    sess.fullName = acc.fullName;
    sess.employeeCode = acc.employeeCode;
    sess.token = rawToken;
    sess.terminalId = QHostInfo::localHostName();
    sess.deviceLabel = QSysInfo::prettyProductName();
    sess.expiresAt = QDateTime::currentDateTimeUtc().addDays(7).toString(Qt::ISODate);
    sess.permissions = repo_.getAccountPermissionCodes(acc.id);
    sess.loggedIn = true;

    database::DatabaseManager::instance().query(
        u"SELECT c.name, b.name FROM corporations c JOIN branches b ON b.corporation_id=c.id "
        "WHERE c.id=? AND b.id=?;"_s,
        {acc.corporationId, acc.branchId}, [&](sqlite3_stmt* s) {
            sess.corpName = database::DatabaseManager::colText(s, 0);
            sess.branchName = database::DatabaseManager::colText(s, 1);
        });

    const auto res = repo_.createSession(sess, tokenHash);
    if (!res.ok) {
        return {false, u"Gagal menyimpan sesi: %1"_s.arg(res.error), {}};
    }

    QSettings settings(u"DKA"_s, u"SALARYREPORT"_s);
    settings.setValue(u"auth/sessionToken"_s, rawToken);
    settings.sync();

    setCurrentSession(sess);
    return {true, {}, sess};
}

bool AuthService::restoreSavedSession(SessionRecord& outSession) {
    if (!database::DatabaseManager::instance().isOpen()) return false;
    QSettings settings(u"DKA"_s, u"SALARYREPORT"_s);
    const QString rawToken = settings.value(u"auth/sessionToken"_s).toString();
    if (rawToken.isEmpty()) return false;

    const QString tokenHash = core::PasswordHasher::sha256Hex(rawToken);
    if (!repo_.verifySessionToken(tokenHash, outSession)) {
        return false;
    }
    outSession.token = rawToken;
    setCurrentSession(outSession);
    return true;
}

void AuthService::logout() {
    QSettings settings(u"DKA"_s, u"SALARYREPORT"_s);
    const QString rawToken = settings.value(u"auth/sessionToken"_s).toString();
    if (!rawToken.isEmpty() && database::DatabaseManager::instance().isOpen()) {
        repo_.revokeSession(core::PasswordHasher::sha256Hex(rawToken));
    }
    settings.remove(u"auth/sessionToken"_s);
    settings.sync();
    setCurrentSession(SessionRecord{});
}

} // namespace salaryreport::modules::auth
