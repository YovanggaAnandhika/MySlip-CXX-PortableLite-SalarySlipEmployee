#include "modules/smtp/SmtpConfigRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::smtp {

QVector<SmtpConfigRecord> SmtpConfigRepository::listConfigs(const QString& corpId, const QString& branchId) const {
    QVector<SmtpConfigRecord> rows;
    const QString keyMat = DatabaseManager::instance().passphrase();
    QString sql =
        u"SELECT s.id, s.corporation_id, s.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "s.name, s.host, s.port, s.encryption, COALESCE(s.username,''), "
        "COALESCE(s.password_encrypted,''), COALESCE(s.from_name,''), s.from_email, COALESCE(s.reply_to,''), "
        "s.is_default, s.is_active "
        "FROM smtp_configs s "
        "LEFT JOIN corporations c ON c.id = s.corporation_id "
        "LEFT JOIN branches b ON b.id = s.branch_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"s"_s, corpId, branchId);
    sql += u" ORDER BY s.is_default DESC, s.name ASC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        SmtpConfigRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.corporationName = DatabaseManager::colText(s, 3);
        r.branchName = DatabaseManager::colText(s, 4);
        r.name = DatabaseManager::colText(s, 5);
        r.host = DatabaseManager::colText(s, 6);
        r.port = DatabaseManager::colInt(s, 7);
        r.encryption = DatabaseManager::colText(s, 8);
        r.username = DatabaseManager::colText(s, 9);
        r.passwordPlain = core::PasswordHasher::decryptSecret(DatabaseManager::colText(s, 10), keyMat);
        r.fromName = DatabaseManager::colText(s, 11);
        r.fromEmail = DatabaseManager::colText(s, 12);
        r.replyTo = DatabaseManager::colText(s, 13);
        r.isDefault = DatabaseManager::colInt(s, 14) == 1;
        r.isActive = DatabaseManager::colInt(s, 15) == 1;
        rows.append(r);
    });
    return rows;
}

database::DbResult SmtpConfigRepository::upsertConfig(SmtpConfigRecord& cfg) {
    auto& db = DatabaseManager::instance();
    if (cfg.id.isEmpty()) cfg.id = core::PasswordHasher::generateUuid();
    const QString encPass = core::PasswordHasher::encryptSecret(cfg.passwordPlain, db.passphrase());
    return db.transaction([&]() -> database::DbResult {
        if (cfg.isDefault) {
            auto r0 = db.execPrepared(
                u"UPDATE smtp_configs SET is_default=0 WHERE corporation_id=? AND branch_id=?;"_s,
                {cfg.corporationId, cfg.branchId});
            if (!r0.ok) return r0;
        }
        return db.execPrepared(
            u"INSERT INTO smtp_configs(id, corporation_id, branch_id, name, host, port, encryption, username, "
            "password_encrypted, from_name, from_email, reply_to, is_default, is_active) "
            "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
            "ON CONFLICT(id) DO UPDATE SET name=excluded.name, host=excluded.host, port=excluded.port, "
            "encryption=excluded.encryption, username=excluded.username, password_encrypted=excluded.password_encrypted, "
            "from_name=excluded.from_name, from_email=excluded.from_email, reply_to=excluded.reply_to, "
            "is_default=excluded.is_default, is_active=excluded.is_active, updated_at=datetime('now');"_s,
            {cfg.id, cfg.corporationId, cfg.branchId, cfg.name.trimmed(), cfg.host.trimmed(), cfg.port,
             cfg.encryption.trimmed().toUpper(), cfg.username.trimmed(), encPass, cfg.fromName.trimmed(),
             cfg.fromEmail.trimmed(), cfg.replyTo.trimmed(), cfg.isDefault ? 1 : 0, cfg.isActive ? 1 : 0});
    });
}

database::DbResult SmtpConfigRepository::deleteConfig(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM smtp_configs WHERE id=?;"_s, {id});
}

} // namespace salaryreport::modules::smtp
