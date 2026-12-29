#pragma once

#include "database/DatabaseManager.h"
#include "database/seeders/organization/OrganizationSeeder.h"

namespace salaryreport::database::seeders::auth {

class AuthSeeder {
public:
    static DbResult seed(const QString& corpId, const QString& branchId);
    static DbResult seedBase(const QString& corpId, const QString& branchId, QString& outAdminAccountId);
    static DbResult seedDemo(const organization::OrgSeedIds& org, QString& outAdminAccountId);
};

} // namespace salaryreport::database::seeders::auth
