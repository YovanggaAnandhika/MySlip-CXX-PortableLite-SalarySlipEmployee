#pragma once

#include "database/DatabaseManager.h"
#include "database/seeders/organization/OrganizationSeeder.h"

namespace salaryreport::database::seeders::auth {

class AuthSeeder {
public:
    static DbResult seed(const QString& corpId, const QString& branchId);
    static DbResult seedBase(const QString& corpId, const QString& branchId, QString& outAdminAccountId,
                             const QString& adminUsername = QStringLiteral("admin"),
                             const QString& adminPassword = QStringLiteral("admin123"));
    static DbResult seedDemo(const organization::OrgSeedIds& org, QString& outAdminAccountId,
                             const QString& adminUsername = QStringLiteral("admin"),
                             const QString& adminPassword = QStringLiteral("admin123"));
};

} // namespace salaryreport::database::seeders::auth
