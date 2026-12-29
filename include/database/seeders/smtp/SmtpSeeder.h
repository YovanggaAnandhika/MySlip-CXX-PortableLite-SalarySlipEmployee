#pragma once

#include "database/DatabaseManager.h"

namespace salaryreport::database::seeders::smtp {

class SmtpSeeder {
public:
    static DbResult seedDemo(const QString& corpId, const QString& branchId);
};

} // namespace salaryreport::database::seeders::smtp
