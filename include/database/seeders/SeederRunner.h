#pragma once

#include "database/DatabaseManager.h"

namespace salaryreport::database::seeders {

class SeederRunner {
public:
    static DbResult seedDefaults(const QString& corpId, const QString& branchId);
    static DbResult seedBase(const QString& adminUsername = QStringLiteral("admin"),
                             const QString& adminPassword = QStringLiteral("admin123"));
    static DbResult seedDemo(const QString& adminUsername = QStringLiteral("admin"),
                             const QString& adminPassword = QStringLiteral("admin123"));
};

} // namespace salaryreport::database::seeders
