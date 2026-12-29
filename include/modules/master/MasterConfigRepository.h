#pragma once

#include "database/DatabaseManager.h"
#include "modules/common/PagedResult.h"
#include "modules/master/MasterConfigModels.h"

namespace salaryreport::modules::master {

class MasterConfigRepository {
public:
    QVector<SalaryComponentRecord> listSalaryComponents(const QString& corpId, const QString& branchId) const;
    PagedResult<SalaryComponentRecord> listSalaryComponentsPaged(const QString& corpId, const QString& branchId,
                                                                 int limit, int offset) const;
    database::DbResult upsertSalaryComponent(SalaryComponentRecord& comp);
    database::DbResult deleteSalaryComponent(const QString& id);

    QVector<TaxConfigRecord> listTaxConfigs(const QString& corpId, const QString& branchId) const;
    PagedResult<TaxConfigRecord> listTaxConfigsPaged(const QString& corpId, const QString& branchId, int limit,
                                                     int offset) const;
    database::DbResult upsertTaxConfig(TaxConfigRecord& tax);
    database::DbResult deleteTaxConfig(const QString& id);

    QVector<CsvColumnMappingRecord> listCsvMappings(const QString& corpId, const QString& branchId,
                                                    const QString& profileName = QString()) const;
    PagedResult<CsvColumnMappingRecord> listCsvMappingsPaged(const QString& corpId, const QString& branchId,
                                                           const QString& profileName, int limit, int offset) const;
    database::DbResult upsertCsvMapping(CsvColumnMappingRecord& map);
    database::DbResult deleteCsvMapping(const QString& id);
};

} // namespace salaryreport::modules::master
