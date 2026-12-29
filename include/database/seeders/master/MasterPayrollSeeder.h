#pragma once

#include "database/DatabaseManager.h"

namespace salaryreport::database::seeders::master {

class MasterPayrollSeeder {
public:
    static DbResult seed(const QString& corpId, const QString& branchId);
};

} // namespace salaryreport::database::seeders::master
