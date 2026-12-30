#include "modules/organization/OrganizationRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::organization {

namespace {
int countTable(const QString& whereSql, const QVector<QVariant>& params) {
    int total = 0;
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + whereSql, params,
                                      [&](sqlite3_stmt* s) { total = DatabaseManager::colInt(s, 0); });
    return total;
}
} // namespace

QVector<CorporationRecord> OrganizationRepository::listCorporations() const {
    return listCorporationsPaged(-1, 0).items;
}

PagedResult<CorporationRecord> OrganizationRepository::listCorporationsPaged(int limit, int offset) const {
    PagedResult<CorporationRecord> res;
    res.totalCount = countTable(u"corporations"_s, {});
    QString sql =
        u"SELECT id, code, name, COALESCE(npwp,''), COALESCE(address,''), COALESCE(phone,''), COALESCE(email,''), "
        "COALESCE(logo_base64,''), is_active FROM corporations ORDER BY code ASC"_s;
    QVector<QVariant> params;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        CorporationRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.code = DatabaseManager::colText(s, 1);
        r.name = DatabaseManager::colText(s, 2);
        r.npwp = DatabaseManager::colText(s, 3);
        r.address = DatabaseManager::colText(s, 4);
        r.phone = DatabaseManager::colText(s, 5);
        r.email = DatabaseManager::colText(s, 6);
        r.logoBase64 = DatabaseManager::colText(s, 7);
        r.isActive = DatabaseManager::colInt(s, 8) == 1;
        res.items.append(r);
    });
    return res;
}

database::DbResult OrganizationRepository::upsertCorporation(CorporationRecord& corp) {
    if (corp.id.isEmpty()) corp.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO corporations(id, code, name, npwp, address, phone, email, logo_base64, is_active) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET code=excluded.code, name=excluded.name, npwp=excluded.npwp, "
        "address=excluded.address, phone=excluded.phone, email=excluded.email, logo_base64=excluded.logo_base64, "
        "is_active=excluded.is_active, updated_at=datetime('now');"_s,
        {corp.id, corp.code.trimmed().toUpper(), corp.name.trimmed(), corp.npwp.trimmed(), corp.address.trimmed(),
         corp.phone.trimmed(), corp.email.trimmed(), corp.logoBase64.trimmed(), corp.isActive ? 1 : 0});
}

database::DbResult OrganizationRepository::deleteCorporation(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM corporations WHERE id=?;"_s, {id});
}

QVector<BranchRecord> OrganizationRepository::listBranches(const QString& corpId) const {
    return listBranchesPaged(corpId, -1, 0).items;
}

PagedResult<BranchRecord> OrganizationRepository::listBranchesPaged(const QString& corpId, int limit, int offset) const {
    PagedResult<BranchRecord> res;
    QString where = u"branches b WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"b"_s, corpId, QString());
    res.totalCount = countTable(where, params);

    QString sql =
        u"SELECT b.id, b.corporation_id, b.code, b.name, COALESCE(b.address,''), "
        "COALESCE(b.phone,''), COALESCE(b.email,''), b.is_head_office, b.is_active FROM "_s +
        where + u" ORDER BY b.is_head_office DESC, b.code ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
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
        res.items.append(r);
    });
    return res;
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
    return listDepartmentsPaged(corpId, branchId, -1, 0).items;
}

PagedResult<DepartmentRecord> OrganizationRepository::listDepartmentsPaged(const QString& corpId, const QString& branchId,
                                                                           int limit, int offset) const {
    PagedResult<DepartmentRecord> res;
    QString where = u"accounts_departments d WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"d"_s, corpId, branchId);
    res.totalCount = countTable(where, params);

    QString sql = u"SELECT d.id, d.corporation_id, d.branch_id, d.code, d.name, COALESCE(d.description,''), d.is_active FROM "_s +
                  where + u" ORDER BY d.code ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        DepartmentRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.code = DatabaseManager::colText(s, 3);
        r.name = DatabaseManager::colText(s, 4);
        r.description = DatabaseManager::colText(s, 5);
        r.isActive = DatabaseManager::colInt(s, 6) == 1;
        res.items.append(r);
    });
    return res;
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
    return listDivisionsPaged(corpId, branchId, -1, 0).items;
}

PagedResult<DivisionRecord> OrganizationRepository::listDivisionsPaged(const QString& corpId, const QString& branchId,
                                                                     int limit, int offset) const {
    PagedResult<DivisionRecord> res;
    QString where = u"accounts_divisions v WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"v"_s, corpId, branchId);
    res.totalCount = countTable(where, params);

    QString sql =
        u"SELECT v.id, v.corporation_id, v.branch_id, COALESCE(v.department_id,''), v.code, v.name, "
        "COALESCE(v.description,''), v.is_active FROM "_s +
        where + u" ORDER BY v.code ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        DivisionRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.departmentId = DatabaseManager::colText(s, 3);
        r.code = DatabaseManager::colText(s, 4);
        r.name = DatabaseManager::colText(s, 5);
        r.description = DatabaseManager::colText(s, 6);
        r.isActive = DatabaseManager::colInt(s, 7) == 1;
        res.items.append(r);
    });
    return res;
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
    return listJobTitlesPaged(corpId, branchId, -1, 0).items;
}

PagedResult<JobTitleRecord> OrganizationRepository::listJobTitlesPaged(const QString& corpId, const QString& branchId,
                                                                     int limit, int offset) const {
    PagedResult<JobTitleRecord> res;
    QString where = u"accounts_job_titles j WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"j"_s, corpId, branchId);
    res.totalCount = countTable(where, params);

    QString sql =
        u"SELECT j.id, j.corporation_id, j.branch_id, COALESCE(j.division_id,''), j.code, j.name, "
        "COALESCE(j.level,''), COALESCE(j.description,''), j.is_active FROM "_s +
        where + u" ORDER BY j.code ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        JobTitleRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.divisionId = DatabaseManager::colText(s, 3);
        r.code = DatabaseManager::colText(s, 4);
        r.name = DatabaseManager::colText(s, 5);
        r.level = DatabaseManager::colText(s, 6);
        r.description = DatabaseManager::colText(s, 7);
        r.isActive = DatabaseManager::colInt(s, 8) == 1;
        res.items.append(r);
    });
    return res;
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
