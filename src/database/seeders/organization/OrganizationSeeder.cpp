#include "database/seeders/organization/OrganizationSeeder.h"

#include "core/crypto/PasswordHasher.h"

#include <QFile>
#include <sqlite3.h>

using namespace Qt::StringLiterals;

namespace salaryreport::database::seeders::organization {

DbResult OrganizationSeeder::seedBase(OrgSeedIds& outIds) {
    auto& db = DatabaseManager::instance();

    // Reuse any existing corporation/branch, or create a minimal neutral root for FK integrity
    db.query(u"SELECT id FROM corporations LIMIT 1;"_s, {},
             [&](sqlite3_stmt* s) { outIds.corpId = DatabaseManager::colText(s, 0); });
    if (outIds.corpId.isEmpty()) {
        outIds.corpId = core::PasswordHasher::generateUuid();
        auto r = db.execPrepared(
            u"INSERT INTO corporations(id, code, name) VALUES(?, 'DEFAULT', 'Default');"_s,
            {outIds.corpId});
        if (!r.ok) return r;
    }

    db.query(u"SELECT id FROM branches WHERE corporation_id=? LIMIT 1;"_s, {outIds.corpId},
             [&](sqlite3_stmt* s) { outIds.branchId = DatabaseManager::colText(s, 0); });
    if (outIds.branchId.isEmpty()) {
        outIds.branchId = core::PasswordHasher::generateUuid();
        auto r = db.execPrepared(
            u"INSERT INTO branches(id, corporation_id, code, name, is_head_office) VALUES(?, ?, 'HO', 'Pusat', 1);"_s,
            {outIds.branchId, outIds.corpId});
        if (!r.ok) return r;
    }

    return {true, {}};
}

DbResult OrganizationSeeder::seedDemo(OrgSeedIds& outIds) {
    auto& db = DatabaseManager::instance();

    db.query(u"SELECT id FROM corporations WHERE code='HGS' LIMIT 1;"_s, {},
             [&](sqlite3_stmt* s) { outIds.corpId = DatabaseManager::colText(s, 0); });
    if (outIds.corpId.isEmpty()) {
        outIds.corpId = core::PasswordHasher::generateUuid();
        QString logoB64;
        QFile logoFile(u":/icons/hgs_logo.png"_s);
        if (logoFile.open(QIODevice::ReadOnly)) {
            logoB64 = QString::fromLatin1(logoFile.readAll().toBase64());
        }
        auto r = db.execPrepared(
            u"INSERT INTO corporations(id, code, name, npwp, address, phone, email, logo_base64) "
            "VALUES(?, 'HGS', 'PT HGS Indonesia', '01.234.567.8-901.000', 'Jl. Sudirman Kav. 52, Jakarta', "
            "'021-5550100', 'hrd@hgs.co.id', ?);"_s,
            {outIds.corpId, logoB64});
        if (!r.ok) return r;
    }

    db.query(u"SELECT id FROM branches WHERE corporation_id=? AND code='HO' LIMIT 1;"_s, {outIds.corpId},
             [&](sqlite3_stmt* s) { outIds.branchId = DatabaseManager::colText(s, 0); });
    if (outIds.branchId.isEmpty()) {
        outIds.branchId = core::PasswordHasher::generateUuid();
        auto r = db.execPrepared(
            u"INSERT INTO branches(id, corporation_id, code, name, address, phone, email, is_head_office) "
            "VALUES(?, ?, 'HO', 'Kantor Pusat', 'Jl. Sudirman Kav. 52, Jakarta', '021-5550100', 'ho@hgs.co.id', 1);"_s,
            {outIds.branchId, outIds.corpId});
        if (!r.ok) return r;
    }

    // Extra branch + extra corporation
    auto rB2 = db.execPrepared(
        u"INSERT OR IGNORE INTO branches(id, corporation_id, code, name, address, phone, email, is_head_office) "
        "VALUES(?, ?, 'SBY', 'Cabang Surabaya', 'Jl. Basuki Rahmat No. 88, Surabaya', '031-5550200', 'sby@hgs.co.id', 0);"_s,
        {core::PasswordHasher::generateUuid(), outIds.corpId});
    if (!rB2.ok) return rB2;

    const QString corp2Id = core::PasswordHasher::generateUuid();
    auto rC2 = db.execPrepared(
        u"INSERT OR IGNORE INTO corporations(id, code, name, npwp, address, phone, email) "
        "VALUES(?, 'DKA', 'PT DKA Teknologi Nusantara', '02.345.678.9-012.000', 'Jl. HR Rasuna Said, Jakarta', '021-5550900', 'hrd@dka.co.id');"_s,
        {corp2Id});
    if (!rC2.ok) return rC2;

    QString actualCorp2Id;
    db.query(u"SELECT id FROM corporations WHERE code='DKA' LIMIT 1;"_s, {},
             [&](sqlite3_stmt* s) { actualCorp2Id = DatabaseManager::colText(s, 0); });
    if (!actualCorp2Id.isEmpty()) {
        db.execPrepared(
            u"INSERT OR IGNORE INTO branches(id, corporation_id, code, name, is_head_office) VALUES(?, ?, 'HO', 'Kantor Pusat DKA', 1);"_s,
            {core::PasswordHasher::generateUuid(), actualCorp2Id});
    }

    // Departments
    struct DeptSeed {
        const char* code;
        const char* name;
        const char* desc;
    };
    const DeptSeed depts[] = {
        {"TECH", "Teknologi & Produk", "Divisi pengembangan sistem dan infrastruktur"},
        {"FIN", "Keuangan & Akuntansi", "Pengelolaan anggaran, pajak, dan payroll"},
        {"HRGA", "HR & General Affairs", "Sumber daya manusia dan operasional kantor"},
        {"OPS", "Operasional & Bisnis", "Layanan pelanggan, penjualan, dan logistik"},
    };
    outIds.deptIds.clear();
    for (const auto& d : depts) {
        auto r = db.execPrepared(
            u"INSERT OR IGNORE INTO accounts_departments(id, corporation_id, branch_id, code, name, description) "
            "VALUES(?, ?, ?, ?, ?, ?);"_s,
            {core::PasswordHasher::generateUuid(), outIds.corpId, outIds.branchId, QString::fromLatin1(d.code),
             QString::fromUtf8(d.name), QString::fromUtf8(d.desc)});
        if (!r.ok) return r;
        QString did;
        db.query(u"SELECT id FROM accounts_departments WHERE corporation_id=? AND branch_id=? AND code=?;"_s,
                 {outIds.corpId, outIds.branchId, QString::fromLatin1(d.code)},
                 [&](sqlite3_stmt* s) { did = DatabaseManager::colText(s, 0); });
        outIds.deptIds.append(did);
    }

    // Divisions
    struct DivSeed {
        int deptIdx;
        const char* code;
        const char* name;
        const char* desc;
    };
    const DivSeed divs[] = {
        {0, "IT", "IT", "Software Engineering & Infrastruktur"},
        {1, "FIN", "Finance", "Akuntansi, Treasury & Pajak"},
        {2, "HRD", "HRD", "Recruitment, Payroll & People Ops"},
        {3, "SALES", "Marketing & Sales", "Akuisisi klien dan kemitraan"},
        {3, "OPS", "Operasional", "Dukungan operasional lapangan & logistik"},
    };
    outIds.divIds.clear();
    outIds.divNames.clear();
    for (const auto& v : divs) {
        const QString deptId = outIds.deptIds.value(v.deptIdx);
        auto r = db.execPrepared(
            u"INSERT OR IGNORE INTO accounts_divisions(id, corporation_id, branch_id, department_id, code, name, description) "
            "VALUES(?, ?, ?, ?, ?, ?, ?);"_s,
            {core::PasswordHasher::generateUuid(), outIds.corpId, outIds.branchId, deptId,
             QString::fromLatin1(v.code), QString::fromUtf8(v.name), QString::fromUtf8(v.desc)});
        if (!r.ok) return r;
        QString vid;
        db.query(u"SELECT id FROM accounts_divisions WHERE corporation_id=? AND branch_id=? AND code=?;"_s,
                 {outIds.corpId, outIds.branchId, QString::fromLatin1(v.code)},
                 [&](sqlite3_stmt* s) { vid = DatabaseManager::colText(s, 0); });
        outIds.divIds.append(vid);
        outIds.divNames.append(QString::fromUtf8(v.name));
    }

    // Job Titles
    struct JobSeed {
        int divIdx;
        const char* code;
        const char* name;
        const char* level;
    };
    const JobSeed jobs[] = {
        {0, "SWE", "Software Engineer", "L2"},
        {0, "SYS", "System Administrator", "L2"},
        {1, "FIN_SPV", "Finance & Tax Supervisor", "L3"},
        {2, "HR_PAY", "Payroll & HR Specialist", "L2"},
        {3, "AM", "Account Executive", "L1"},
        {4, "OPS_MGR", "Operations Manager", "L4"},
    };
    outIds.jobIds.clear();
    for (const auto& j : jobs) {
        const QString divId = outIds.divIds.value(j.divIdx);
        auto r = db.execPrepared(
            u"INSERT OR IGNORE INTO accounts_job_titles(id, corporation_id, branch_id, division_id, code, name, level) "
            "VALUES(?, ?, ?, ?, ?, ?, ?);"_s,
            {core::PasswordHasher::generateUuid(), outIds.corpId, outIds.branchId, divId,
             QString::fromLatin1(j.code), QString::fromUtf8(j.name), QString::fromLatin1(j.level)});
        if (!r.ok) return r;
        QString jid;
        db.query(u"SELECT id FROM accounts_job_titles WHERE corporation_id=? AND branch_id=? AND code=?;"_s,
                 {outIds.corpId, outIds.branchId, QString::fromLatin1(j.code)},
                 [&](sqlite3_stmt* s) { jid = DatabaseManager::colText(s, 0); });
        outIds.jobIds.append(jid);
    }

    return {true, {}};
}

} // namespace salaryreport::database::seeders::organization
