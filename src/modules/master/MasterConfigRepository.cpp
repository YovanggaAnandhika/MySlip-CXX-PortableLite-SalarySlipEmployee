#include "modules/master/MasterConfigRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::master {

QVector<SalaryComponentRecord> MasterConfigRepository::listSalaryComponents(const QString& corpId,
                                                                            const QString& branchId) const {
    QVector<SalaryComponentRecord> rows;
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, code, name, category, is_taxable, sort_order, is_active "
        "FROM salary_components WHERE corporation_id=? AND branch_id=? ORDER BY sort_order ASC, code ASC;"_s,
        {corpId, branchId}, [&](sqlite3_stmt* s) {
            SalaryComponentRecord r;
            r.id = DatabaseManager::colText(s, 0);
            r.corporationId = DatabaseManager::colText(s, 1);
            r.branchId = DatabaseManager::colText(s, 2);
            r.code = DatabaseManager::colText(s, 3);
            r.name = DatabaseManager::colText(s, 4);
            r.category = DatabaseManager::colText(s, 5);
            r.isTaxable = DatabaseManager::colInt(s, 6) == 1;
            r.sortOrder = DatabaseManager::colInt(s, 7);
            r.isActive = DatabaseManager::colInt(s, 8) == 1;
            rows.append(r);
        });
    return rows;
}

database::DbResult MasterConfigRepository::upsertSalaryComponent(SalaryComponentRecord& comp) {
    if (comp.id.isEmpty()) comp.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO salary_components(id, corporation_id, branch_id, code, name, category, is_taxable, sort_order, is_active) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET code=excluded.code, name=excluded.name, category=excluded.category, "
        "is_taxable=excluded.is_taxable, sort_order=excluded.sort_order, is_active=excluded.is_active, "
        "updated_at=datetime('now');"_s,
        {comp.id, comp.corporationId, comp.branchId, comp.code.trimmed().toUpper(), comp.name.trimmed(),
         comp.category.trimmed().toUpper(), comp.isTaxable ? 1 : 0, comp.sortOrder, comp.isActive ? 1 : 0});
}

database::DbResult MasterConfigRepository::deleteSalaryComponent(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM salary_components WHERE id=?;"_s, {id});
}

QVector<TaxConfigRecord> MasterConfigRepository::listTaxConfigs(const QString& corpId, const QString& branchId) const {
    QVector<TaxConfigRecord> rows;
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, code, name, tax_type, rate, is_deduction_from_thp, "
        "is_default_active, COALESCE(description,'') FROM tax_configs WHERE corporation_id=? AND branch_id=? "
        "ORDER BY code ASC;"_s,
        {corpId, branchId}, [&](sqlite3_stmt* s) {
            TaxConfigRecord r;
            r.id = DatabaseManager::colText(s, 0);
            r.corporationId = DatabaseManager::colText(s, 1);
            r.branchId = DatabaseManager::colText(s, 2);
            r.code = DatabaseManager::colText(s, 3);
            r.name = DatabaseManager::colText(s, 4);
            r.taxType = DatabaseManager::colText(s, 5);
            r.rate = DatabaseManager::colDouble(s, 6);
            r.isDeductionFromThp = DatabaseManager::colInt(s, 7) == 1;
            r.isDefaultActive = DatabaseManager::colInt(s, 8) == 1;
            r.description = DatabaseManager::colText(s, 9);
            rows.append(r);
        });
    return rows;
}

database::DbResult MasterConfigRepository::upsertTaxConfig(TaxConfigRecord& tax) {
    if (tax.id.isEmpty()) tax.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO tax_configs(id, corporation_id, branch_id, code, name, tax_type, rate, "
        "is_deduction_from_thp, is_default_active, description) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET code=excluded.code, name=excluded.name, tax_type=excluded.tax_type, "
        "rate=excluded.rate, is_deduction_from_thp=excluded.is_deduction_from_thp, "
        "is_default_active=excluded.is_default_active, description=excluded.description, updated_at=datetime('now');"_s,
        {tax.id, tax.corporationId, tax.branchId, tax.code.trimmed().toUpper(), tax.name.trimmed(),
         tax.taxType.trimmed().toUpper(), tax.rate, tax.isDeductionFromThp ? 1 : 0, tax.isDefaultActive ? 1 : 0,
         tax.description.trimmed()});
}

database::DbResult MasterConfigRepository::deleteTaxConfig(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM tax_configs WHERE id=?;"_s, {id});
}

QVector<CsvColumnMappingRecord> MasterConfigRepository::listCsvMappings(const QString& corpId, const QString& branchId,
                                                                        const QString& profileName) const {
    QVector<CsvColumnMappingRecord> rows;
    QString sql =
        u"SELECT id, corporation_id, branch_id, profile_name, excel_column_header, target_type, target_key, "
        "is_required, is_active, sort_order FROM csv_column_mappings WHERE corporation_id=? AND branch_id=? "_s;
    QVector<QVariant> params{corpId, branchId};
    if (!profileName.trimmed().isEmpty()) {
        sql += u"AND profile_name=? "_s;
        params.append(profileName.trimmed());
    }
    sql += u"ORDER BY profile_name ASC, sort_order ASC, excel_column_header ASC;"_s;

    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        CsvColumnMappingRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.profileName = DatabaseManager::colText(s, 3);
        r.excelColumnHeader = DatabaseManager::colText(s, 4);
        r.targetType = DatabaseManager::colText(s, 5);
        r.targetKey = DatabaseManager::colText(s, 6);
        r.isRequired = DatabaseManager::colInt(s, 7) == 1;
        r.isActive = DatabaseManager::colInt(s, 8) == 1;
        r.sortOrder = DatabaseManager::colInt(s, 9);
        rows.append(r);
    });
    return rows;
}

database::DbResult MasterConfigRepository::upsertCsvMapping(CsvColumnMappingRecord& map) {
    if (map.id.isEmpty()) map.id = core::PasswordHasher::generateUuid();
    return DatabaseManager::instance().execPrepared(
        u"INSERT INTO csv_column_mappings(id, corporation_id, branch_id, profile_name, excel_column_header, "
        "target_type, target_key, is_required, is_active, sort_order) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET profile_name=excluded.profile_name, "
        "excel_column_header=excluded.excel_column_header, target_type=excluded.target_type, "
        "target_key=excluded.target_key, is_required=excluded.is_required, is_active=excluded.is_active, "
        "sort_order=excluded.sort_order, updated_at=datetime('now');"_s,
        {map.id, map.corporationId, map.branchId, map.profileName.trimmed(), map.excelColumnHeader.trimmed(),
         map.targetType.trimmed().toUpper(), map.targetKey.trimmed(), map.isRequired ? 1 : 0, map.isActive ? 1 : 0,
         map.sortOrder});
}

database::DbResult MasterConfigRepository::deleteCsvMapping(const QString& id) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM csv_column_mappings WHERE id=?;"_s, {id});
}

} // namespace salaryreport::modules::master
