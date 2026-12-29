#include "modules/salary/SalaryRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::salary {

QVector<InvoiceSalaryRecord> SalaryRepository::listBatches(const QString& corpId, const QString& branchId) const {
    return listBatchesPaged(corpId, branchId, -1, 0).items;
}

PagedResult<InvoiceSalaryRecord> SalaryRepository::listBatchesPaged(const QString& corpId, const QString& branchId,
                                                                    int limit, int offset) const {
    PagedResult<InvoiceSalaryRecord> res;
    QString where = u"invoices_salaries s WHERE 1=1"_s;
    QVector<QVariant> params;
    DatabaseManager::appendTenantFilter(where, params, u"s"_s, corpId, branchId);
    DatabaseManager::instance().query(u"SELECT count(*) FROM "_s + where + u";"_s, params,
                                      [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql =
        u"SELECT s.id, s.corporation_id, s.branch_id, s.batch_number, s.period_month, s.period_year, "
        "s.period_label, COALESCE(s.source_filename,''), s.total_employees, s.total_gross, s.total_deductions, "
        "s.total_tax, s.total_ppn, s.total_take_home, s.status, COALESCE(s.created_by,''), s.created_at FROM "_s +
        where + u" ORDER BY s.period_year DESC, s.period_month DESC, s.created_at DESC"_s;
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
        InvoiceSalaryRecord r;
        r.id = DatabaseManager::colText(s, 0);
        r.corporationId = DatabaseManager::colText(s, 1);
        r.branchId = DatabaseManager::colText(s, 2);
        r.batchNumber = DatabaseManager::colText(s, 3);
        r.periodMonth = DatabaseManager::colInt(s, 4);
        r.periodYear = DatabaseManager::colInt(s, 5);
        r.periodLabel = DatabaseManager::colText(s, 6);
        r.sourceFilename = DatabaseManager::colText(s, 7);
        r.totalEmployees = DatabaseManager::colInt(s, 8);
        r.totalGross = DatabaseManager::colDouble(s, 9);
        r.totalDeductions = DatabaseManager::colDouble(s, 10);
        r.totalTax = DatabaseManager::colDouble(s, 11);
        r.totalPpn = DatabaseManager::colDouble(s, 12);
        r.totalTakeHome = DatabaseManager::colDouble(s, 13);
        r.status = DatabaseManager::colText(s, 14);
        r.createdBy = DatabaseManager::colText(s, 15);
        r.createdAt = DatabaseManager::colText(s, 16);
        res.items.append(r);
    });
    return res;
}

bool SalaryRepository::getBatchById(const QString& batchId, InvoiceSalaryRecord& outBatch) const {
    bool found = false;
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, batch_number, period_month, period_year, period_label, "
        "COALESCE(source_filename,''), total_employees, total_gross, total_deductions, total_tax, total_ppn, "
        "total_take_home, status, COALESCE(created_by,''), created_at "
        "FROM invoices_salaries WHERE id=? LIMIT 1;"_s,
        {batchId}, [&](sqlite3_stmt* s) {
            found = true;
            outBatch.id = DatabaseManager::colText(s, 0);
            outBatch.corporationId = DatabaseManager::colText(s, 1);
            outBatch.branchId = DatabaseManager::colText(s, 2);
            outBatch.batchNumber = DatabaseManager::colText(s, 3);
            outBatch.periodMonth = DatabaseManager::colInt(s, 4);
            outBatch.periodYear = DatabaseManager::colInt(s, 5);
            outBatch.periodLabel = DatabaseManager::colText(s, 6);
            outBatch.sourceFilename = DatabaseManager::colText(s, 7);
            outBatch.totalEmployees = DatabaseManager::colInt(s, 8);
            outBatch.totalGross = DatabaseManager::colDouble(s, 9);
            outBatch.totalDeductions = DatabaseManager::colDouble(s, 10);
            outBatch.totalTax = DatabaseManager::colDouble(s, 11);
            outBatch.totalPpn = DatabaseManager::colDouble(s, 12);
            outBatch.totalTakeHome = DatabaseManager::colDouble(s, 13);
            outBatch.status = DatabaseManager::colText(s, 14);
            outBatch.createdBy = DatabaseManager::colText(s, 15);
            outBatch.createdAt = DatabaseManager::colText(s, 16);
        });
    return found;
}

database::DbResult SalaryRepository::createBatchWithItems(InvoiceSalaryRecord& batch,
                                                          QVector<InvoiceSalaryItemRecord>& items) {
    auto& db = DatabaseManager::instance();
    return db.transaction([&]() -> database::DbResult {
        if (batch.id.isEmpty()) batch.id = core::PasswordHasher::generateUuid();

        batch.totalEmployees = items.size();
        batch.totalGross = 0.0;
        batch.totalDeductions = 0.0;
        batch.totalTax = 0.0;
        batch.totalPpn = 0.0;
        batch.totalTakeHome = 0.0;
        for (const auto& it : items) {
            batch.totalGross += it.grossTotal;
            batch.totalDeductions += it.deductionTotal;
            batch.totalTax += it.taxTotal;
            batch.totalPpn += it.ppnTotal;
            batch.totalTakeHome += it.takeHomePay;
        }

        auto rb = db.execPrepared(
            u"INSERT INTO invoices_salaries(id, corporation_id, branch_id, batch_number, period_month, period_year, "
            "period_label, source_filename, total_employees, total_gross, total_deductions, total_tax, total_ppn, "
            "total_take_home, status, created_by) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, NULLIF(?,''));"_s,
            {batch.id, batch.corporationId, batch.branchId, batch.batchNumber, batch.periodMonth, batch.periodYear,
             batch.periodLabel, batch.sourceFilename, batch.totalEmployees, batch.totalGross, batch.totalDeductions,
             batch.totalTax, batch.totalPpn, batch.totalTakeHome, batch.status, batch.createdBy});
        if (!rb.ok) return rb;

        for (auto& it : items) {
            if (it.id.isEmpty()) it.id = core::PasswordHasher::generateUuid();
            it.corporationId = batch.corporationId;
            it.branchId = batch.branchId;
            it.invoiceSalaryId = batch.id;

            auto ri = db.execPrepared(
                u"INSERT INTO invoices_salaries_items(id, corporation_id, branch_id, invoice_salary_id, account_id, "
                "row_no, employee_code, employee_name, employee_email, birth_date, division_name, attendance_days, "
                "gross_total, deduction_total, tax_total, ppn_total, take_home_pay, email_status) "
                "VALUES(?, ?, ?, ?, NULLIF(?,''), ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);"_s,
                {it.id, it.corporationId, it.branchId, it.invoiceSalaryId, it.accountId, it.rowNo, it.employeeCode,
                 it.employeeName, it.employeeEmail, it.birthDate, it.divisionName, it.attendanceDays, it.grossTotal,
                 it.deductionTotal, it.taxTotal, it.ppnTotal, it.takeHomePay, it.emailStatus});
            if (!ri.ok) return ri;

            for (auto& comp : it.components) {
                if (comp.id.isEmpty()) comp.id = core::PasswordHasher::generateUuid();
                comp.corporationId = batch.corporationId;
                comp.branchId = batch.branchId;
                comp.salaryItemId = it.id;

                auto rc = db.execPrepared(
                    u"INSERT INTO invoices_salaries_item_components(id, corporation_id, branch_id, salary_item_id, "
                    "component_id, component_code, component_name, category, amount, source_column_name) "
                    "VALUES(?, ?, ?, ?, NULLIF(?,''), ?, ?, ?, ?, ?);"_s,
                    {comp.id, comp.corporationId, comp.branchId, comp.salaryItemId, comp.componentId,
                     comp.componentCode, comp.componentName, comp.category, comp.amount, comp.sourceColumnName});
                if (!rc.ok) return rc;
            }

            for (auto& tax : it.taxes) {
                if (tax.id.isEmpty()) tax.id = core::PasswordHasher::generateUuid();
                tax.corporationId = batch.corporationId;
                tax.branchId = batch.branchId;
                tax.salaryItemId = it.id;

                auto rt = db.execPrepared(
                    u"INSERT INTO invoices_salaries_item_taxes(id, corporation_id, branch_id, salary_item_id, "
                    "tax_config_id, tax_code, tax_name, tax_rate, tax_base_amount, tax_amount, source_column_name) "
                    "VALUES(?, ?, ?, ?, NULLIF(?,''), ?, ?, ?, ?, ?, ?);"_s,
                    {tax.id, tax.corporationId, tax.branchId, tax.salaryItemId, tax.taxConfigId, tax.taxCode,
                     tax.taxName, tax.taxRate, tax.taxBaseAmount, tax.taxAmount, tax.sourceColumnName});
                if (!rt.ok) return rt;
            }
        }
        return {true, {}};
    });
}

database::DbResult SalaryRepository::saveBatchHeader(InvoiceSalaryRecord& batch) {
    auto& db = DatabaseManager::instance();
    return db.transaction([&]() -> database::DbResult {
        if (batch.sourceFilename.trimmed().isEmpty()) {
            batch.sourceFilename = u"INPUT_MANUAL"_s;
        }
        if (batch.status.trimmed().isEmpty()) {
            batch.status = u"DRAFT"_s;
        }
        if (batch.id.trimmed().isEmpty()) {
            batch.id = core::PasswordHasher::generateUuid();
            return db.execPrepared(
                u"INSERT INTO invoices_salaries(id, corporation_id, branch_id, batch_number, period_month, "
                "period_year, period_label, source_filename, total_employees, total_gross, total_deductions, "
                "total_tax, total_ppn, total_take_home, status, created_by) "
                "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, NULLIF(?,''));"_s,
                {batch.id, batch.corporationId, batch.branchId, batch.batchNumber.trimmed(), batch.periodMonth,
                 batch.periodYear, batch.periodLabel.trimmed(), batch.sourceFilename.trimmed(), batch.totalEmployees,
                 batch.totalGross, batch.totalDeductions, batch.totalTax, batch.totalPpn, batch.totalTakeHome,
                 batch.status, batch.createdBy});
        }
        return db.execPrepared(
            u"UPDATE invoices_salaries SET corporation_id=?, branch_id=?, batch_number=?, period_month=?, "
            "period_year=?, period_label=?, source_filename=?, status=?, updated_at=datetime('now') WHERE id=?;"_s,
            {batch.corporationId, batch.branchId, batch.batchNumber.trimmed(), batch.periodMonth, batch.periodYear,
             batch.periodLabel.trimmed(), batch.sourceFilename.trimmed(), batch.status, batch.id});
    });
}

database::DbResult SalaryRepository::deleteBatch(const QString& batchId) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM invoices_salaries WHERE id=?;"_s, {batchId});
}

} // namespace salaryreport::modules::salary
