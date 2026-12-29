#include "modules/master/MasterConfigRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::master {

QVector<SalaryComponentRecord> MasterConfigRepository::listSalaryComponents(const QString& corpId,
                                                                            const QString& branchId) const {
    return listSalaryComponentsPaged(corpId, branchId, -1, 0).items;
}

PagedResult<SalaryComponentRecord> MasterConfigRepository::listSalaryComponentsPaged(const QString& corpId,
                                                                                     const QString& branchId, int limit,
                                                                                     int offset) const {
    PagedResult<SalaryComponentRecord> res;
    QString where = u"salary_components sc WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"sc"_s, corpId, branchId);
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql = u"SELECT sc.id, sc.corporation_id, sc.branch_id, sc.code, sc.name, sc.category, "
                  "sc.is_taxable, sc.sort_order, sc.is_active FROM "_s +
                  where + u" ORDER BY sc.sort_order ASC, sc.code ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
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
        res.items.append(r);
    });
    return res;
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
    return listTaxConfigsPaged(corpId, branchId, -1, 0).items;
}

PagedResult<TaxConfigRecord> MasterConfigRepository::listTaxConfigsPaged(const QString& corpId, const QString& branchId,
                                                                         int limit, int offset) const {
    PagedResult<TaxConfigRecord> res;
    QString where = u"tax_configs t WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"t"_s, corpId, branchId);
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql = u"SELECT t.id, t.corporation_id, t.branch_id, t.code, t.name, t.tax_type, t.rate, "
                  "t.is_deduction_from_thp, t.is_default_active, COALESCE(t.description,'') FROM "_s +
                  where + u" ORDER BY t.code ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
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
        res.items.append(r);
    });
    return res;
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
    return listCsvMappingsPaged(corpId, branchId, profileName, -1, 0).items;
}

PagedResult<CsvColumnMappingRecord> MasterConfigRepository::listCsvMappingsPaged(const QString& corpId,
                                                                                 const QString& branchId,
                                                                                 const QString& profileName, int limit,
                                                                                 int offset) const {
    PagedResult<CsvColumnMappingRecord> res;
    QString where = u"csv_column_mappings m WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"m"_s, corpId, branchId);
    if (!profileName.trimmed().isEmpty()) {
        where += u" AND m.profile_name=?"_s;
        params.append(profileName.trimmed());
    }
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql = u"SELECT m.id, m.corporation_id, m.branch_id, m.profile_name, m.excel_column_header, "
                  "m.target_type, m.target_key, m.is_required, m.is_active, m.sort_order FROM "_s +
                  where + u" ORDER BY m.profile_name ASC, m.sort_order ASC, m.excel_column_header ASC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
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
        res.items.append(r);
    });
    return res;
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
