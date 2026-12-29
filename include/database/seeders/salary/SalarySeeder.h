#pragma once

#include "database/DatabaseManager.h"

namespace salaryreport::database::seeders::salary {

class SalarySeeder {
public:
    static DbResult seedDemo(const QString& corpId, const QString& branchId, const QString& createdByAccountId);
};

} // namespace salaryreport::database::seeders::salary
