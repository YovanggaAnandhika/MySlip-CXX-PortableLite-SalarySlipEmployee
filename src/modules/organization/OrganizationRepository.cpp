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
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, code, name, COALESCE(address,''), COALESCE(phone,''), COALESCE(email,''), "
        "is_head_office, is_active FROM branches WHERE corporation_id=? ORDER BY is_head_office DESC, code ASC;"_s,
        {corpId}, [&](sqlite3_stmt* s) {
            BranchRecord r;
            r.id = DatabaseManager::colText(s, 0);
            r.corporationId = DatabaseManager::colText(s, 1);
            r.code = DatabaseManager::colText(s, 2);
            r.name = DatabaseManager::colText(s, 3);
            r.address = DatabaseManager::colText(s, 4);
            r.phone = DatabaseManager::colText(s, 5);
            r.email = DatabaseManager::colText(s, 6);
            r.isHeadOffice = DatabaseManager::colInt(s, 7) == 1;
            r.isActive = DatabaseManager::colInt(s, 8) == 1;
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
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, code, name, COALESCE(description,''), is_active "
        "FROM accounts_departments WHERE corporation_id=? AND branch_id=? ORDER BY code ASC;"_s,
        {corpId, branchId}, [&](sqlite3_stmt* s) {
            DepartmentRecord r;
            r.id = DatabaseManager::colText(s, 0);
            r.corporationId = DatabaseManager::colText(s, 1);
            r.branchId = DatabaseManager::colText(s, 2);
            r.code = DatabaseManager::colText(s, 3);
            r.name = DatabaseManager::colText(s, 4);
            r.description = DatabaseManager::colText(s, 5);
            r.isActive = DatabaseManager::colInt(s, 6) == 1;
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
    DatabaseManager::instance().query(
        u"SELECT v.id, v.corporation_id, v.branch_id, COALESCE(v.department_id,''), COALESCE(d.name,''), "
        "v.code, v.name, COALESCE(v.description,''), v.is_active "
        "FROM accounts_divisions v LEFT JOIN accounts_departments d ON d.id = v.department_id "
        "WHERE v.corporation_id=? AND v.branch_id=? ORDER BY v.code ASC;"_s,
        {corpId, branchId}, [&](sqlite3_stmt* s) {
            DivisionRecord r;
            r.id = DatabaseManager::colText(s, 0);
            r.corporationId = DatabaseManager::colText(s, 1);
            r.branchId = DatabaseManager::colText(s, 2);
            r.departmentId = DatabaseManager::colText(s, 3);
            r.departmentName = DatabaseManager::colText(s, 4);
            r.code = DatabaseManager::colText(s, 5);
            r.name = DatabaseManager::colText(s, 6);
            r.description = DatabaseManager::colText(s, 7);
            r.isActive = DatabaseManager::colInt(s, 8) == 1;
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
    DatabaseManager::instance().query(
        u"SELECT j.id, j.corporation_id, j.branch_id, COALESCE(j.division_id,''), COALESCE(v.name,''), "
        "j.code, j.name, COALESCE(j.level,''), COALESCE(j.description,''), j.is_active "
        "FROM accounts_job_titles j LEFT JOIN accounts_divisions v ON v.id = j.division_id "
        "WHERE j.corporation_id=? AND j.branch_id=? ORDER BY j.code ASC;"_s,
        {corpId, branchId}, [&](sqlite3_stmt* s) {
            JobTitleRecord r;
            r.id = DatabaseManager::colText(s, 0);
            r.corporationId = DatabaseManager::colText(s, 1);
            r.branchId = DatabaseManager::colText(s, 2);
            r.divisionId = DatabaseManager::colText(s, 3);
            r.divisionName = DatabaseManager::colText(s, 4);
            r.code = DatabaseManager::colText(s, 5);
            r.name = DatabaseManager::colText(s, 6);
            r.level = DatabaseManager::colText(s, 7);
            r.description = DatabaseManager::colText(s, 8);
            r.isActive = DatabaseManager::colInt(s, 9) == 1;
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
