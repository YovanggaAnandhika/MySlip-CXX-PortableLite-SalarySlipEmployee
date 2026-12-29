#pragma once

#include "database/DatabaseManager.h"

namespace salaryreport::database {

class MigrationRunner {
public:
    static DbResult runMigrations();
    static DbResult rollbackLast();
    static DbResult rollbackAll();
    static DbResult seedDefaults(const QString& corpId, const QString& branchId);
    static bool isInitialSetupDone();
    static DbResult markInitialSetupDone();
};

} // namespace salaryreport::database
