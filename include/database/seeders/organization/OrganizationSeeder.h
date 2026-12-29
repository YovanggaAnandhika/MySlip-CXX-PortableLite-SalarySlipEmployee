#pragma once

#include "database/DatabaseManager.h"

namespace salaryreport::database::seeders::organization {

struct OrgSeedIds {
    QString corpId;
    QString branchId;
    QStringList deptIds;
    QStringList divIds;
    QStringList jobIds;
    QStringList divNames;
};

class OrganizationSeeder {
public:
    static DbResult seedBase(OrgSeedIds& outIds);
    static DbResult seedDemo(OrgSeedIds& outIds);
};

} // namespace salaryreport::database::seeders::organization
