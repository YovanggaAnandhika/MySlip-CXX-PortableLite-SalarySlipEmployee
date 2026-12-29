#include "database/seeders/SeederRunner.h"

#include "database/DatabaseManager.h"
#include "database/seeders/auth/AuthSeeder.h"
#include "database/seeders/master/MasterPayrollSeeder.h"
#include "database/seeders/organization/OrganizationSeeder.h"
#include "database/seeders/salary/SalarySeeder.h"
#include "database/seeders/smtp/SmtpSeeder.h"

#include <QPair>
#include <QVector>
#include <sqlite3.h>

using namespace Qt::StringLiterals;

namespace salaryreport::database::seeders {

DbResult SeederRunner::seedDefaults(const QString& corpId, const QString& branchId) {
    auto r1 = auth::AuthSeeder::seed(corpId, branchId);
    if (!r1.ok) return r1;
    return master::MasterPayrollSeeder::seed(corpId, branchId);
}

DbResult SeederRunner::seedBase(const QString& adminUsername, const QString& adminPassword) {
    organization::OrgSeedIds org;
    auto rOrg = organization::OrganizationSeeder::seedBase(org);
    if (!rOrg.ok) return rOrg;

    QString adminId;
    auto rAuth = auth::AuthSeeder::seedBase(org.corpId, org.branchId, adminId, adminUsername, adminPassword);
    if (!rAuth.ok) return rAuth;

    QVector<QPair<QString, QString>> allBranches;
    DatabaseManager::instance().query(u"SELECT corporation_id, id FROM branches;"_s, {}, [&](sqlite3_stmt* s) {
        allBranches.append({DatabaseManager::colText(s, 0), DatabaseManager::colText(s, 1)});
    });
    for (const auto& br : allBranches) {
        auto rMst = master::MasterPayrollSeeder::seed(br.first, br.second);
        if (!rMst.ok) return rMst;
    }

    return DatabaseManager::instance().execPrepared(
        u"INSERT OR REPLACE INTO app_settings(key, value, updated_at) VALUES('initial_setup_done', '1', datetime('now'));"_s,
        {});
}

DbResult SeederRunner::seedDemo(const QString& adminUsername, const QString& adminPassword) {
    organization::OrgSeedIds org;
    auto rOrg = organization::OrganizationSeeder::seedDemo(org);
    if (!rOrg.ok) return rOrg;

    QString adminId;
    auto rAuth = auth::AuthSeeder::seedDemo(org, adminId, adminUsername, adminPassword);
    if (!rAuth.ok) return rAuth;

    QVector<QPair<QString, QString>> allBranches;
    DatabaseManager::instance().query(u"SELECT corporation_id, id FROM branches;"_s, {}, [&](sqlite3_stmt* s) {
        allBranches.append({DatabaseManager::colText(s, 0), DatabaseManager::colText(s, 1)});
    });
    for (const auto& br : allBranches) {
        auto rMst = master::MasterPayrollSeeder::seed(br.first, br.second);
        if (!rMst.ok) return rMst;
    }

    auto rSmtp = smtp::SmtpSeeder::seedDemo(org.corpId, org.branchId);
    if (!rSmtp.ok) return rSmtp;

    auto rSal = salary::SalarySeeder::seedDemo(org.corpId, org.branchId, adminId);
    if (!rSal.ok) return rSal;

    return DatabaseManager::instance().execPrepared(
        u"INSERT OR REPLACE INTO app_settings(key, value, updated_at) VALUES('initial_setup_done', '1', datetime('now'));"_s,
        {});
}

} // namespace salaryreport::database::seeders
