#pragma once

#include "database/DatabaseManager.h"

namespace salaryreport::database::seeders {

class SeederRunner {
public:
    static DbResult seedDefaults(const QString& corpId, const QString& branchId);
    static DbResult seedBase();
    static DbResult seedDemo();
};

} // namespace salaryreport::database::seeders
