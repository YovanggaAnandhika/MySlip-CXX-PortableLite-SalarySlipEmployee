#pragma once

#include "database/DatabaseManager.h"
#include "modules/organization/OrganizationModels.h"

namespace salaryreport::modules::organization {

class OrganizationRepository {
public:
    QVector<CorporationRecord> listCorporations() const;
    database::DbResult upsertCorporation(CorporationRecord& corp);
    database::DbResult deleteCorporation(const QString& id);

    QVector<BranchRecord> listBranches(const QString& corpId) const;
    database::DbResult upsertBranch(BranchRecord& branch);
    database::DbResult deleteBranch(const QString& id);

    QVector<DepartmentRecord> listDepartments(const QString& corpId, const QString& branchId) const;
    database::DbResult upsertDepartment(DepartmentRecord& dept);
    database::DbResult deleteDepartment(const QString& id);

    QVector<DivisionRecord> listDivisions(const QString& corpId, const QString& branchId) const;
    database::DbResult upsertDivision(DivisionRecord& div);
    database::DbResult deleteDivision(const QString& id);

    QVector<JobTitleRecord> listJobTitles(const QString& corpId, const QString& branchId) const;
    database::DbResult upsertJobTitle(JobTitleRecord& job);
    database::DbResult deleteJobTitle(const QString& id);
};

} // namespace salaryreport::modules::organization
