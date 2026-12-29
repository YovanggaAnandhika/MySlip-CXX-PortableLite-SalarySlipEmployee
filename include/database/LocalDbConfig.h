#pragma once

#include <QString>

namespace salaryreport::database {

struct LocalDbConfig {
    QString sqlitePath;
    QString passphrase;
    bool autoMigrate{true};

    static LocalDbConfig load();
    static void save(const LocalDbConfig& cfg);
    static void clear();
    static QString defaultDbPath();
    bool isConfigured() const { return !sqlitePath.trimmed().isEmpty() && !passphrase.isEmpty(); }
};

} // namespace salaryreport::database
