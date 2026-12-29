#include "modules/salary/SalaryRepository.h"

#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::salary {

QVector<InvoiceSalaryRecord> SalaryRepository::listBatches(const QString& corpId, const QString& branchId) const {
    QVector<InvoiceSalaryRecord> rows;
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, batch_number, period_month, period_year, period_label, "
        "COALESCE(source_filename,''), total_employees, total_gross, total_deductions, total_tax, total_ppn, "
        "total_take_home, status, COALESCE(created_by,''), created_at "
        "FROM invoices_salaries WHERE corporation_id=? AND branch_id=? "
        "ORDER BY period_year DESC, period_month DESC, created_at DESC;"_s,
        {corpId, branchId}, [&](sqlite3_stmt* s) {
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
            rows.append(r);
        });
    return rows;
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

database::DbResult SalaryRepository::deleteBatch(const QString& batchId) {
    return DatabaseManager::instance().execPrepared(u"DELETE FROM invoices_salaries WHERE id=?;"_s, {batchId});
}

QVector<InvoiceSalaryItemRecord> SalaryRepository::listBatchItems(const QString& batchId) const {
    QVector<InvoiceSalaryItemRecord> rows;
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, invoice_salary_id, COALESCE(account_id,''), row_no, employee_code, "
        "employee_name, COALESCE(employee_email,''), COALESCE(birth_date,''), COALESCE(division_name,''), "
        "attendance_days, gross_total, deduction_total, tax_total, ppn_total, take_home_pay, email_status, "
        "COALESCE(email_sent_at,''), COALESCE(email_error,''), COALESCE(pdf_downloaded_at,'') "
        "FROM invoices_salaries_items WHERE invoice_salary_id=? ORDER BY row_no ASC, employee_code ASC;"_s,
        {batchId}, [&](sqlite3_stmt* s) {
            InvoiceSalaryItemRecord r;
            r.id = DatabaseManager::colText(s, 0);
            r.corporationId = DatabaseManager::colText(s, 1);
            r.branchId = DatabaseManager::colText(s, 2);
            r.invoiceSalaryId = DatabaseManager::colText(s, 3);
            r.accountId = DatabaseManager::colText(s, 4);
            r.accountMatched = !r.accountId.isEmpty();
            r.rowNo = DatabaseManager::colInt(s, 5);
            r.employeeCode = DatabaseManager::colText(s, 6);
            r.employeeName = DatabaseManager::colText(s, 7);
            r.employeeEmail = DatabaseManager::colText(s, 8);
            r.birthDate = DatabaseManager::colText(s, 9);
            r.divisionName = DatabaseManager::colText(s, 10);
            r.attendanceDays = DatabaseManager::colDouble(s, 11);
            r.grossTotal = DatabaseManager::colDouble(s, 12);
            r.deductionTotal = DatabaseManager::colDouble(s, 13);
            r.taxTotal = DatabaseManager::colDouble(s, 14);
            r.ppnTotal = DatabaseManager::colDouble(s, 15);
            r.takeHomePay = DatabaseManager::colDouble(s, 16);
            r.emailStatus = DatabaseManager::colText(s, 17);
            r.emailSentAt = DatabaseManager::colText(s, 18);
            r.emailError = DatabaseManager::colText(s, 19);
            r.pdfDownloadedAt = DatabaseManager::colText(s, 20);
            rows.append(r);
        });
    return rows;
}

bool SalaryRepository::getItemWithChildren(const QString& itemId, InvoiceSalaryItemRecord& outItem) const {
    bool found = false;
    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, invoice_salary_id, COALESCE(account_id,''), row_no, employee_code, "
        "employee_name, COALESCE(employee_email,''), COALESCE(birth_date,''), COALESCE(division_name,''), "
        "attendance_days, gross_total, deduction_total, tax_total, ppn_total, take_home_pay, email_status, "
        "COALESCE(email_sent_at,''), COALESCE(email_error,''), COALESCE(pdf_downloaded_at,'') "
        "FROM invoices_salaries_items WHERE id=? LIMIT 1;"_s,
        {itemId}, [&](sqlite3_stmt* s) {
            found = true;
            outItem.id = DatabaseManager::colText(s, 0);
            outItem.corporationId = DatabaseManager::colText(s, 1);
            outItem.branchId = DatabaseManager::colText(s, 2);
            outItem.invoiceSalaryId = DatabaseManager::colText(s, 3);
            outItem.accountId = DatabaseManager::colText(s, 4);
            outItem.accountMatched = !outItem.accountId.isEmpty();
            outItem.rowNo = DatabaseManager::colInt(s, 5);
            outItem.employeeCode = DatabaseManager::colText(s, 6);
            outItem.employeeName = DatabaseManager::colText(s, 7);
            outItem.employeeEmail = DatabaseManager::colText(s, 8);
            outItem.birthDate = DatabaseManager::colText(s, 9);
            outItem.divisionName = DatabaseManager::colText(s, 10);
            outItem.attendanceDays = DatabaseManager::colDouble(s, 11);
            outItem.grossTotal = DatabaseManager::colDouble(s, 12);
            outItem.deductionTotal = DatabaseManager::colDouble(s, 13);
            outItem.taxTotal = DatabaseManager::colDouble(s, 14);
            outItem.ppnTotal = DatabaseManager::colDouble(s, 15);
            outItem.takeHomePay = DatabaseManager::colDouble(s, 16);
            outItem.emailStatus = DatabaseManager::colText(s, 17);
            outItem.emailSentAt = DatabaseManager::colText(s, 18);
            outItem.emailError = DatabaseManager::colText(s, 19);
            outItem.pdfDownloadedAt = DatabaseManager::colText(s, 20);
        });
    if (!found) return false;

    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, salary_item_id, COALESCE(component_id,''), component_code, "
        "component_name, category, amount, COALESCE(source_column_name,'') "
        "FROM invoices_salaries_item_components WHERE salary_item_id=? ORDER BY category ASC, component_code ASC;"_s,
        {itemId}, [&](sqlite3_stmt* s) {
            InvoiceSalaryComponentItem c;
            c.id = DatabaseManager::colText(s, 0);
            c.corporationId = DatabaseManager::colText(s, 1);
            c.branchId = DatabaseManager::colText(s, 2);
            c.salaryItemId = DatabaseManager::colText(s, 3);
            c.componentId = DatabaseManager::colText(s, 4);
            c.componentCode = DatabaseManager::colText(s, 5);
            c.componentName = DatabaseManager::colText(s, 6);
            c.category = DatabaseManager::colText(s, 7);
            c.amount = DatabaseManager::colDouble(s, 8);
            c.sourceColumnName = DatabaseManager::colText(s, 9);
            outItem.components.append(c);
        });

    DatabaseManager::instance().query(
        u"SELECT id, corporation_id, branch_id, salary_item_id, COALESCE(tax_config_id,''), tax_code, tax_name, "
        "tax_rate, tax_base_amount, tax_amount, COALESCE(source_column_name,'') "
        "FROM invoices_salaries_item_taxes WHERE salary_item_id=? ORDER BY tax_code ASC;"_s,
        {itemId}, [&](sqlite3_stmt* s) {
            InvoiceSalaryTaxItem t;
            t.id = DatabaseManager::colText(s, 0);
            t.corporationId = DatabaseManager::colText(s, 1);
            t.branchId = DatabaseManager::colText(s, 2);
            t.salaryItemId = DatabaseManager::colText(s, 3);
            t.taxConfigId = DatabaseManager::colText(s, 4);
            t.taxCode = DatabaseManager::colText(s, 5);
            t.taxName = DatabaseManager::colText(s, 6);
            t.taxRate = DatabaseManager::colDouble(s, 7);
            t.taxBaseAmount = DatabaseManager::colDouble(s, 8);
            t.taxAmount = DatabaseManager::colDouble(s, 9);
            t.sourceColumnName = DatabaseManager::colText(s, 10);
            outItem.taxes.append(t);
        });

    return true;
}

database::DbResult SalaryRepository::updateItemEmailAddress(const QString& itemId, const QString& email) {
    return DatabaseManager::instance().execPrepared(
        u"UPDATE invoices_salaries_items SET employee_email=?, updated_at=datetime('now') WHERE id=?;"_s,
        {email.trimmed(), itemId});
}

database::DbResult SalaryRepository::updateItemEmailStatus(const QString& itemId, const QString& status,
                                                           const QString& errorMsg) {
    return DatabaseManager::instance().execPrepared(
        u"UPDATE invoices_salaries_items SET email_status=?, email_sent_at=CASE WHEN ?='SENT' THEN datetime('now') ELSE email_sent_at END, "
        "email_error=?, updated_at=datetime('now') WHERE id=?;"_s,
        {status, status, errorMsg, itemId});
}

database::DbResult SalaryRepository::markPdfDownloaded(const QString& itemId) {
    return DatabaseManager::instance().execPrepared(
        u"UPDATE invoices_salaries_items SET pdf_downloaded_at=datetime('now'), updated_at=datetime('now') WHERE id=?;"_s,
        {itemId});
}

database::DbResult SalaryRepository::refreshBatchStatus(const QString& batchId) {
    int total = 0;
    int sent = 0;
    DatabaseManager::instance().query(
        u"SELECT count(*), sum(CASE WHEN email_status='SENT' THEN 1 ELSE 0 END) "
        "FROM invoices_salaries_items WHERE invoice_salary_id=?;"_s,
        {batchId}, [&](sqlite3_stmt* s) {
            total = DatabaseManager::colInt(s, 0);
            sent = DatabaseManager::colInt(s, 1);
        });
    QString st = u"DRAFT"_s;
    if (total > 0 && sent == total) {
        st = u"ALL_SENT"_s;
    } else if (sent > 0) {
        st = u"PARTIAL_SENT"_s;
    }
    return DatabaseManager::instance().execPrepared(
        u"UPDATE invoices_salaries SET status=?, updated_at=datetime('now') WHERE id=?;"_s, {st, batchId});
}

} // namespace salaryreport::modules::salary
