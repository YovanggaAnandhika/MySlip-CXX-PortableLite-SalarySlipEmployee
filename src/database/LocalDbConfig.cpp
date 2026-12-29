#include "database/LocalDbConfig.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace salaryreport::database {

QString LocalDbConfig::defaultDbPath() {
#if !defined(SALARYREPORT_DEV_BUILD) && defined(SALARYREPORT_PROJECT_ROOT)
    const QString rootDbDir = QDir(QStringLiteral(SALARYREPORT_PROJECT_ROOT)).filePath(u"database"_s);
    QDir().mkpath(rootDbDir);
    return QDir(rootDbDir).filePath(u"salaryreport_encrypted.db"_s);
#else
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(appData);
    return QDir(appData).filePath(u"salaryreport_debug.db"_s);
#endif
}

LocalDbConfig LocalDbConfig::load() {
    QSettings settings(u"DKA"_s, u"SALARYREPORT"_s);
    LocalDbConfig cfg;
    cfg.sqlitePath = settings.value(u"db/sqlitePath"_s, defaultDbPath()).toString();
    cfg.passphrase = settings.value(u"db/passphrase"_s, QString()).toString();
    cfg.autoMigrate = settings.value(u"db/autoMigrate"_s, true).toBool();
    return cfg;
}

void LocalDbConfig::save(const LocalDbConfig& cfg) {
    QSettings settings(u"DKA"_s, u"SALARYREPORT"_s);
    settings.setValue(u"db/sqlitePath"_s, cfg.sqlitePath.trimmed());
    settings.setValue(u"db/passphrase"_s, cfg.passphrase);
    settings.setValue(u"db/autoMigrate"_s, cfg.autoMigrate);
    settings.sync();
}

} // namespace salaryreport::database
