#include "database/seeders/smtp/SmtpSeeder.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;

namespace salaryreport::database::seeders::smtp {

DbResult SmtpSeeder::seedDemo(const QString& corpId, const QString& branchId) {
    auto& db = DatabaseManager::instance();
    int existing = 0;
    db.query(u"SELECT count(*) FROM smtp_configs WHERE corporation_id=? AND branch_id=?;"_s, {corpId, branchId},
             [&](sqlite3_stmt* s) { existing = DatabaseManager::colInt(s, 0); });
    if (existing > 0) return {true, {}};

    const QString encPass = core::PasswordHasher::encryptSecret(u"demo_smtp_password"_s, db.passphrase());
    auto r1 = db.execPrepared(
        u"INSERT INTO smtp_configs(id, corporation_id, branch_id, name, host, port, encryption, username, "
        "password_encrypted, from_name, from_email, reply_to, is_default, is_active) "
        "VALUES(?, ?, ?, 'SMTP HRD Utama', 'smtp.gmail.com', 587, 'STARTTLS', 'hrd@hgs.co.id', ?, "
        "'HRD Payroll PT. HND Gemilang Solusindo', 'hrd@hgs.co.id', 'hrd@hgs.co.id', 1, 1);"_s,
        {core::PasswordHasher::generateUuid(), corpId, branchId, encPass});
    if (!r1.ok) return r1;

    return db.execPrepared(
        u"INSERT INTO smtp_configs(id, corporation_id, branch_id, name, host, port, encryption, username, "
        "password_encrypted, from_name, from_email, reply_to, is_default, is_active) "
        "VALUES(?, ?, ?, 'Mailtrap Sandbox Testing', 'sandbox.smtp.mailtrap.io', 587, 'STARTTLS', 'demo_user', ?, "
        "'Payroll Sandbox', 'noreply@hgs.co.id', '', 0, 1);"_s,
        {core::PasswordHasher::generateUuid(), corpId, branchId, encPass});
}

} // namespace salaryreport::database::seeders::smtp
