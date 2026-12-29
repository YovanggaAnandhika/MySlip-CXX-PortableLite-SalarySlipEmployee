#pragma once

#include "database/DatabaseManager.h"
#include "modules/master/MasterConfigModels.h"

namespace salaryreport::modules::master {

class MasterConfigRepository {
public:
    QVector<SalaryComponentRecord> listSalaryComponents(const QString& corpId, const QString& branchId) const;
    database::DbResult upsertSalaryComponent(SalaryComponentRecord& comp);
    database::DbResult deleteSalaryComponent(const QString& id);

    QVector<TaxConfigRecord> listTaxConfigs(const QString& corpId, const QString& branchId) const;
    database::DbResult upsertTaxConfig(TaxConfigRecord& tax);
    database::DbResult deleteTaxConfig(const QString& id);

    QVector<CsvColumnMappingRecord> listCsvMappings(const QString& corpId, const QString& branchId,
                                                    const QString& profileName = QString()) const;
    database::DbResult upsertCsvMapping(CsvColumnMappingRecord& map);
    database::DbResult deleteCsvMapping(const QString& id);
};

} // namespace salaryreport::modules::master
