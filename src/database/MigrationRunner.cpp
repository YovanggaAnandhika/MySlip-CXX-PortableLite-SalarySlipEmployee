#include "database/MigrationRunner.h"

#include "database/seeders/SeederRunner.h"

#include <QFile>
#include <QStringList>
#include <sqlite3.h>

using namespace Qt::StringLiterals;

static void initSalaryReportResources() {
    Q_INIT_RESOURCE(salaryreport);
}

namespace salaryreport::database {

namespace {
QStringList migrationStems() {
    return {
        u"0001_corporations"_s,
        u"0002_branches"_s,
        u"0003_accounts_departments"_s,
        u"0004_accounts_divisions"_s,
        u"0005_accounts_job_titles"_s,
        u"0006_accounts"_s,
        u"0007_accounts_permissions_role"_s,
        u"0008_accounts_role"_s,
        u"0009_accounts_permissions_lists"_s,
        u"0010_accounts_role_permissions"_s,
        u"0011_accounts_sessions"_s,
        u"0012_salary_components"_s,
        u"0013_tax_configs"_s,
        u"0014_csv_column_mappings"_s,
        u"0015_invoices_salaries"_s,
        u"0016_invoices_salaries_items"_s,
        u"0017_invoices_salaries_item_components"_s,
        u"0018_invoices_salaries_item_taxes"_s,
        u"0019_smtp_configs"_s,
        u"0020_app_settings"_s,
        u"0021_sync_outbox"_s,
    };
}
} // namespace

DbResult MigrationRunner::runMigrations() {
    initSalaryReportResources();
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) {
        return {false, u"Database belum dibuka."_s};
    }

    auto res = db.exec(u"CREATE TABLE IF NOT EXISTS _schema_migrations ("
                       "version TEXT PRIMARY KEY, "
                       "applied_at TEXT NOT NULL DEFAULT (datetime('now')));"_s);
    if (!res.ok) {
        return res;
    }

    for (const QString& stem : migrationStems()) {
        bool alreadyApplied = false;
        db.query(u"SELECT 1 FROM _schema_migrations WHERE version = ?;"_s, {stem},
                 [&alreadyApplied](sqlite3_stmt*) { alreadyApplied = true; });
        if (alreadyApplied) {
            continue;
        }

        const QString path = u":/migrations/%1.up.sql"_s.arg(stem);
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return {false, u"Gagal membaca file migrasi: %1"_s.arg(path)};
        }
        const QString sql = QString::fromUtf8(file.readAll());
        const auto txRes = db.transaction([&]() -> DbResult {
            const auto execRes = db.exec(sql);
            if (!execRes.ok) {
                return {false, u"Error migrasi %1: %2"_s.arg(path, execRes.error)};
            }
            return db.execPrepared(u"INSERT INTO _schema_migrations(version) VALUES(?);"_s, {stem});
        });
        if (!txRes.ok) {
            return txRes;
        }
    }
    return {true, {}};
}

DbResult MigrationRunner::rollbackLast() {
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) return {false, u"Database belum dibuka."_s};

    QString lastStem;
    db.query(u"SELECT version FROM _schema_migrations ORDER BY version DESC LIMIT 1;"_s, {},
             [&](sqlite3_stmt* s) { lastStem = DatabaseManager::colText(s, 0); });
    if (lastStem.isEmpty()) return {true, {}};

    const QString path = u":/migrations/%1.down.sql"_s.arg(lastStem);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {false, u"Gagal membaca file rollback: %1"_s.arg(path)};
    }
    const QString rbSql = QString::fromUtf8(file.readAll());
    return db.transaction([&]() -> DbResult {
        const auto execRes = db.exec(rbSql);
        if (!execRes.ok) return execRes;
        return db.execPrepared(u"DELETE FROM _schema_migrations WHERE version=?;"_s, {lastStem});
    });
}

DbResult MigrationRunner::rollbackAll() {
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) return {false, u"Database belum dibuka."_s};
    const auto stems = migrationStems();
    for (int i = stems.size() - 1; i >= 0; --i) {
        const QString& stem = stems[i];
        bool applied = false;
        db.query(u"SELECT 1 FROM _schema_migrations WHERE version=?;"_s, {stem},
                 [&](sqlite3_stmt*) { applied = true; });
        if (!applied) continue;
        const QString path = u":/migrations/%1.down.sql"_s.arg(stem);
        QFile file(path);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            auto r = db.exec(QString::fromUtf8(file.readAll()));
            if (!r.ok) return r;
        }
        auto d = db.execPrepared(u"DELETE FROM _schema_migrations WHERE version=?;"_s, {stem});
        if (!d.ok) return d;
    }
    return {true, {}};
}

DbResult MigrationRunner::seedDefaults(const QString& corpId, const QString& branchId) {
    return seeders::SeederRunner::seedDefaults(corpId, branchId);
}

bool MigrationRunner::isInitialSetupDone() {
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) return false;
    bool done = false;
    db.query(u"SELECT value FROM app_settings WHERE key='initial_setup_done';"_s, {},
             [&done](sqlite3_stmt* s) { done = (DatabaseManager::colText(s, 0) == u"1"_s); });
    if (!done) {
        int corpCount = 0;
        db.query(u"SELECT count(*) FROM corporations;"_s, {},
                 [&corpCount](sqlite3_stmt* s) { corpCount = DatabaseManager::colInt(s, 0); });
        return corpCount > 0;
    }
    return done;
}

DbResult MigrationRunner::markInitialSetupDone() {
    return DatabaseManager::instance().execPrepared(
        u"INSERT OR REPLACE INTO app_settings(key, value, updated_at) VALUES('initial_setup_done', '1', datetime('now'));"_s,
        {});
}

} // namespace salaryreport::database
