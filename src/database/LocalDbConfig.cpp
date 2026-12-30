#include "database/LocalDbConfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>

using namespace Qt::StringLiterals;

namespace salaryreport::database {

QString LocalDbConfig::defaultDbPath() {
#ifdef Q_OS_WIN
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString baseDir =
        appDir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                         : QDir(appDir).filePath(u"database"_s);
#else
    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
    QDir().mkpath(baseDir);
    const QString shortId = QUuid::createUuid().toString(QUuid::Id128).left(12);
    return QDir(baseDir).filePath(u"myslip-%1.db"_s.arg(shortId));
}

LocalDbConfig LocalDbConfig::load() {
    QSettings settings(u"DKA"_s, u"MySlip"_s);
    LocalDbConfig cfg;
    cfg.sqlitePath = settings.value(u"db/sqlitePath"_s, QString()).toString();
    cfg.passphrase = settings.value(u"db/passphrase"_s, QString()).toString();
    cfg.autoMigrate = settings.value(u"db/autoMigrate"_s, true).toBool();
    return cfg;
}

void LocalDbConfig::save(const LocalDbConfig& cfg) {
    QSettings settings(u"DKA"_s, u"MySlip"_s);
    settings.setValue(u"db/sqlitePath"_s, cfg.sqlitePath.trimmed());
    settings.setValue(u"db/passphrase"_s, cfg.passphrase);
    settings.setValue(u"db/autoMigrate"_s, cfg.autoMigrate);
    settings.sync();
}

void LocalDbConfig::clear() {
    QSettings settings(u"DKA"_s, u"MySlip"_s);
    settings.remove(u"db/sqlitePath"_s);
    settings.remove(u"db/passphrase"_s);
    settings.remove(u"auth/sessionToken"_s);
    settings.sync();
}

} // namespace salaryreport::database
