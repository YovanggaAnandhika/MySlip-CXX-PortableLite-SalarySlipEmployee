#include "modules/organization/OrganizationRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::organization {

QVector<CorporationRecord> OrganizationRepository::listCorporations() const {
    QVector<CorporationRecord> rows;
    DatabaseManager::instance().query(
        u"SELECT id, code, name, COALESCE(npwp,''), COALESCE(address,''), COALESCE(phone,''), COALESCE(email,''), is_active "
        "FROM corporations ORDER BY code ASC;"_s,
        {}, [&](sqlite3_stmt* s) {
            CorporationRecord r;
            r.id = DatabaseManager::colText(s, 0);
            r.code = DatabaseManager::colText(s, 1);
            r.name = DatabaseManager::colText(s, 2);
            r.npwp = DatabaseManager::colText(s, 3);
            r.address = DatabaseManager::colText(s, 4);
            r.phone = DatabaseManager::colText(s, 5);
            r.email = DatabaseManager::colText(s, 6);
            r.isActive = DatabaseManager::colInt(s, 7) == 1;
            rows.append(r);
        });
    return rows;
}

database::DbResult OrganizationRepository::upsertCorporation(CorporationRecord& corp) {
    if (corp.id.isEmpty()) corp.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO corporations(id, code, name, npwp, address, phone, email, is_active) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET code=excluded.code, name=excluded.name, npwp=excluded.npwp, "
        "address=excluded.address, phone=excluded.phone, email=excluded.email, is_active=excluded.is_active, "
        "updated_at=datetime('now');"_s,
        {corp.id, corp.code.trimmed().toUpper(), corp.name.trimmed(), corp.npwp.trimmed(), corp.address.trimmed(),
         corp.phone.trimmed(), corp.email.trimmed(), corp.isActive ? 1 : 0});
}

database::DbResult OrganizationRepository::deleteCorporation(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM corporations WHERE id=?;"_s, {id});
}

QVector<BranchRecord> OrganizationRepository::listBranches(const QString& corpId) const {
    QVector<BranchRecord> rows;
    QString sql =
        u"SELECT b.id, b.corporation_id, COALESCE(c.name,''), b.code, b.name, COALESCE(b.address,''), "
        "COALESCE(b.phone,''), COALESCE(b.email,''), b.is_head_office, b.is_active "
        "FROM branches b LEFT JOIN corporations c ON c.id = b.corporation_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"b"_s, corpId, QString());
    sql += u" ORDER BY c.name ASC, b.is_head_office DESC, b.code ASC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        BranchRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.corporationName = DatabaseManager::colText(s, 2);
        r.code = DatabaseManager::colText(s, 3);
        r.name = DatabaseManager::colText(s, 4);
        r.address = DatabaseManager::colText(s, 5);
        r.phone = DatabaseManager::colText(s, 6);
        r.email = DatabaseManager::colText(s, 7);
        r.isHeadOffice = DatabaseManager::colInt(s, 8) == 1;
        r.isActive = DatabaseManager::colInt(s, 9) == 1;
        rows.append(r);
    });
    return rows;
}

database::DbResult OrganizationRepository::upsertBranch(BranchRecord& branch) {
    if (branch.id.isEmpty()) branch.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO branches(id, corporation_id, code, name, address, phone, email, is_head_office, is_active) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET code=excluded.code, name=excluded.name, address=excluded.address, "
        "phone=excluded.phone, email=excluded.email, is_head_office=excluded.is_head_office, "
        "is_active=excluded.is_active, updated_at=datetime('now');"_s,
        {branch.id, branch.corporationId, branch.code.trimmed().toUpper(), branch.name.trimmed(),
         branch.address.trimmed(), branch.phone.trimmed(), branch.email.trimmed(), branch.isHeadOffice ? 1 : 0,
         branch.isActive ? 1 : 0});
}

database::DbResult OrganizationRepository::deleteBranch(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM branches WHERE id=?;"_s, {id});
}

QVector<DepartmentRecord> OrganizationRepository::listDepartments(const QString& corpId, const QString& branchId) const {
    QVector<DepartmentRecord> rows;
    QString sql =
        u"SELECT d.id, d.corporation_id, d.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "d.code, d.name, COALESCE(d.description,''), d.is_active "
        "FROM accounts_departments d "
        "LEFT JOIN corporations c ON c.id = d.corporation_id "
        "LEFT JOIN branches b ON b.id = d.branch_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"d"_s, corpId, branchId);
    sql += u" ORDER BY d.code ASC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        DepartmentRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.corporationName = DatabaseManager::colText(s, 3);
        r.branchName = DatabaseManager::colText(s, 4);
        r.code = DatabaseManager::colText(s, 5);
        r.name = DatabaseManager::colText(s, 6);
        r.description = DatabaseManager::colText(s, 7);
        r.isActive = DatabaseManager::colInt(s, 8) == 1;
        rows.append(r);
    });
    return rows;
}

database::DbResult OrganizationRepository::upsertDepartment(DepartmentRecord& dept) {
    if (dept.id.isEmpty()) dept.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO accounts_departments(id, corporation_id, branch_id, code, name, description, is_active) "
        "VALUES(?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET code=excluded.code, name=excluded.name, "
        "description=excluded.description, is_active=excluded.is_active, updated_at=datetime('now');"_s,
        {dept.id, dept.corporationId, dept.branchId, dept.code.trimmed().toUpper(), dept.name.trimmed(),
         dept.description.trimmed(), dept.isActive ? 1 : 0});
}

database::DbResult OrganizationRepository::deleteDepartment(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM accounts_departments WHERE id=?;"_s, {id});
}

QVector<DivisionRecord> OrganizationRepository::listDivisions(const QString& corpId, const QString& branchId) const {
    QVector<DivisionRecord> rows;
    QString sql =
        u"SELECT v.id, v.corporation_id, v.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "COALESCE(v.department_id,''), COALESCE(d.name,''), v.code, v.name, COALESCE(v.description,''), v.is_active "
        "FROM accounts_divisions v "
        "LEFT JOIN corporations c ON c.id = v.corporation_id "
        "LEFT JOIN branches b ON b.id = v.branch_id "
        "LEFT JOIN accounts_departments d ON d.id = v.department_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"v"_s, corpId, branchId);
    sql += u" ORDER BY v.code ASC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        DivisionRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.corporationName = DatabaseManager::colText(s, 3);
        r.branchName = DatabaseManager::colText(s, 4);
        r.departmentId = DatabaseManager::colText(s, 5);
        r.departmentName = DatabaseManager::colText(s, 6);
        r.code = DatabaseManager::colText(s, 7);
        r.name = DatabaseManager::colText(s, 8);
        r.description = DatabaseManager::colText(s, 9);
        r.isActive = DatabaseManager::colInt(s, 10) == 1;
        rows.append(r);
    });
    return rows;
}

database::DbResult OrganizationRepository::upsertDivision(DivisionRecord& div) {
    if (div.id.isEmpty()) div.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO accounts_divisions(id, corporation_id, branch_id, department_id, code, name, description, is_active) "
        "VALUES(?, ?, ?, NULLIF(?,''), ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET department_id=excluded.department_id, code=excluded.code, "
        "name=excluded.name, description=excluded.description, is_active=excluded.is_active, updated_at=datetime('now');"_s,
        {div.id, div.corporationId, div.branchId, div.departmentId, div.code.trimmed().toUpper(), div.name.trimmed(),
         div.description.trimmed(), div.isActive ? 1 : 0});
}

database::DbResult OrganizationRepository::deleteDivision(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM accounts_divisions WHERE id=?;"_s, {id});
}

QVector<JobTitleRecord> OrganizationRepository::listJobTitles(const QString& corpId, const QString& branchId) const {
    QVector<JobTitleRecord> rows;
    QString sql =
        u"SELECT j.id, j.corporation_id, j.branch_id, COALESCE(c.name,''), COALESCE(b.name,''), "
        "COALESCE(j.division_id,''), COALESCE(v.name,''), j.code, j.name, COALESCE(j.level,''), "
        "COALESCE(j.description,''), j.is_active "
        "FROM accounts_job_titles j "
        "LEFT JOIN corporations c ON c.id = j.corporation_id "
        "LEFT JOIN branches b ON b.id = j.branch_id "
        "LEFT JOIN accounts_divisions v ON v.id = j.division_id WHERE 1=1 "_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(sql, params, u"j"_s, corpId, branchId);
    sql += u" ORDER BY j.code ASC;"_s;
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        JobTitleRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.corporationName = DatabaseManager::colText(s, 3);
        r.branchName = DatabaseManager::colText(s, 4);
        r.divisionId = DatabaseManager::colText(s, 5);
        r.divisionName = DatabaseManager::colText(s, 6);
        r.code = DatabaseManager::colText(s, 7);
        r.name = DatabaseManager::colText(s, 8);
        r.level = DatabaseManager::colText(s, 9);
        r.description = DatabaseManager::colText(s, 10);
        r.isActive = DatabaseManager::colInt(s, 11) == 1;
        rows.append(r);
    });
    return rows;
}

database::DbResult OrganizationRepository::upsertJobTitle(JobTitleRecord& job) {
    if (job.id.isEmpty()) job.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO accounts_job_titles(id, corporation_id, branch_id, division_id, code, name, level, description, is_active) "
        "VALUES(?, ?, ?, NULLIF(?,''), ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET division_id=excluded.division_id, code=excluded.code, "
        "name=excluded.name, level=excluded.level, description=excluded.description, "
        "is_active=excluded.is_active, updated_at=datetime('now');"_s,
        {job.id, job.corporationId, job.branchId, job.divisionId, job.code.trimmed().toUpper(), job.name.trimmed(),
         job.level.trimmed(), job.description.trimmed(), job.isActive ? 1 : 0});
}

database::DbResult OrganizationRepository::deleteJobTitle(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM accounts_job_titles WHERE id=?;"_s, {id});
}

} // namespace salaryreport::modules::organization
