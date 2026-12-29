#include "database/seeders/SeederRunner.h"

#include "database/seeders/auth/AuthSeeder.h"
#include "database/seeders/master/MasterPayrollSeeder.h"
#include "database/seeders/organization/OrganizationSeeder.h"
#include "database/seeders/salary/SalarySeeder.h"
#include "database/seeders/smtp/SmtpSeeder.h"

using namespace Qt::StringLiterals;

namespace salaryreport::database::seeders {

DbResult SeederRunner::seedDefaults(const QString& corpId, const QString& branchId) {
    auto r1 = auth::AuthSeeder::seed(corpId, branchId);
    if (!r1.ok) return r1;
    return master::MasterPayrollSeeder::seed(corpId, branchId);
}

DbResult SeederRunner::seedBase() {
    organization::OrgSeedIds org;
    auto rOrg = organization::OrganizationSeeder::seedBase(org);
    if (!rOrg.ok) return rOrg;

    QString adminId;
    auto rAuth = auth::AuthSeeder::seedBase(org.corpId, org.branchId, adminId);
    if (!rAuth.ok) return rAuth;

    auto rMst = master::MasterPayrollSeeder::seed(org.corpId, org.branchId);
    if (!rMst.ok) return rMst;

    return DatabaseManager::instance().execPrepared(
        u"INSERT OR REPLACE INTO app_settings(key, value, updated_at) VALUES('initial_setup_done', '1', datetime('now'));"_s,
        {});
}

DbResult SeederRunner::seedDemo() {
    organization::OrgSeedIds org;
    auto rOrg = organization::OrganizationSeeder::seedDemo(org);
    if (!rOrg.ok) return rOrg;

    QString adminId;
    auto rAuth = auth::AuthSeeder::seedDemo(org, adminId);
    if (!rAuth.ok) return rAuth;

    auto rMst = master::MasterPayrollSeeder::seed(org.corpId, org.branchId);
    if (!rMst.ok) return rMst;

    auto rSmtp = smtp::SmtpSeeder::seedDemo(org.corpId, org.branchId);
    if (!rSmtp.ok) return rSmtp;

    auto rSal = salary::SalarySeeder::seedDemo(org.corpId, org.branchId, adminId);
    if (!rSal.ok) return rSal;

    return DatabaseManager::instance().execPrepared(
        u"INSERT OR REPLACE INTO app_settings(key, value, updated_at) VALUES('initial_setup_done', '1', datetime('now'));"_s,
        {});
}

} // namespace salaryreport::database::seeders
