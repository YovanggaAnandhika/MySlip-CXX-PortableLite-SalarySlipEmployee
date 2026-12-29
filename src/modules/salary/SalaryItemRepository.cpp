#include "modules/salary/SalaryRepository.h"
#include "core/crypto/PasswordHasher.h"

#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::salary {

QVector<InvoiceSalaryItemRecord> SalaryRepository::listBatchItems(const QString& batchId) const {
    return listBatchItemsPaged(batchId, -1, 0).items;
}

PagedResult<InvoiceSalaryItemRecord> SalaryRepository::listBatchItemsPaged(const QString& batchId, int limit,
                                                                          int offset) const {
    PagedResult<InvoiceSalaryItemRecord> res;
    DatabaseManager::instance().query(u"SELECT count(*) FROM invoices_salaries_items WHERE invoice_salary_id=?;"_s,
                                      {batchId}, [&](sqlite3_stmt* s) { res.totalCount = DatabaseManager::colInt(s, 0); });

    QString sql =
        u"SELECT i.id, i.corporation_id, i.branch_id, i.invoice_salary_id, COALESCE(i.account_id,''), i.row_no, "
        "i.employee_code, i.employee_name, COALESCE(i.employee_email,''), COALESCE(i.birth_date,''), "
        "COALESCE(i.division_name,''), i.attendance_days, i.gross_total, i.deduction_total, i.tax_total, "
        "i.ppn_total, i.take_home_pay, i.email_status, COALESCE(i.email_sent_at,''), COALESCE(i.email_error,''), "
        "COALESCE(i.pdf_downloaded_at,'') FROM invoices_salaries_items i "
        "WHERE i.invoice_salary_id=? ORDER BY i.row_no ASC, i.employee_code ASC"_s;
    QVector<QVariant> params{batchId};
    if (limit > 0) {
        sql += u" LIMIT ? OFFSET ?"_s;
        params << limit << offset;
    }
    DatabaseManager::instance().query(sql + u";"_s, params, [&](sqlite3_stmt* s) {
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
        res.items.append(r);
    });
    return res;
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

database::DbResult SalaryRepository::upsertManualBatchItem(const QString& batchId, InvoiceSalaryItemRecord& item) {
    auto& db = DatabaseManager::instance();
    return db.transaction([&]() -> database::DbResult {
        QString corpId;
        QString branchId;
        bool batchFound = false;
        db.query(u"SELECT corporation_id, branch_id FROM invoices_salaries WHERE id=? LIMIT 1;"_s, {batchId},
                 [&](sqlite3_stmt* s) {
                     batchFound = true;
                     corpId = DatabaseManager::colText(s, 0);
                     branchId = DatabaseManager::colText(s, 1);
                 });
        if (!batchFound) {
            return {false, u"Batch gaji tidak ditemukan."_s};
        }

        item.corporationId = corpId;
        item.branchId = branchId;
        item.invoiceSalaryId = batchId;
        if (item.emailStatus.trimmed().isEmpty()) {
            item.emailStatus = u"PENDING"_s;
        }

        if (!item.components.isEmpty() || !item.taxes.isEmpty()) {
            double gross = 0.0;
            double ded = 0.0;
            for (const auto& c : item.components) {
                if (c.category.compare(u"DEDUCTION"_s, Qt::CaseInsensitive) == 0) {
                    ded += c.amount;
                } else if (c.category.compare(u"EARNING"_s, Qt::CaseInsensitive) == 0) {
                    gross += c.amount;
                }
            }
            double tax = 0.0;
            double ppn = 0.0;
            for (const auto& t : item.taxes) {
                if (t.taxCode.contains(u"PPN"_s, Qt::CaseInsensitive)) {
                    ppn += t.taxAmount;
                } else {
                    tax += t.taxAmount;
                }
            }
            item.grossTotal = gross;
            item.deductionTotal = ded;
            item.taxTotal = tax;
            item.ppnTotal = ppn;
        }
        item.takeHomePay = item.grossTotal - item.deductionTotal - item.taxTotal - item.ppnTotal;

        const bool isNew = item.id.trimmed().isEmpty();
        if (isNew) {
            item.id = core::PasswordHasher::generateUuid();
            if (item.rowNo <= 0) {
                int maxRow = 0;
                db.query(u"SELECT COALESCE(MAX(row_no), 0) FROM invoices_salaries_items WHERE invoice_salary_id=?;"_s,
                         {batchId}, [&](sqlite3_stmt* s) { maxRow = DatabaseManager::colInt(s, 0); });
                item.rowNo = maxRow + 1;
            }
            auto ri = db.execPrepared(
                u"INSERT INTO invoices_salaries_items(id, corporation_id, branch_id, invoice_salary_id, account_id, "
                "row_no, employee_code, employee_name, employee_email, birth_date, division_name, attendance_days, "
                "gross_total, deduction_total, tax_total, ppn_total, take_home_pay, email_status) "
                "VALUES(?, ?, ?, ?, NULLIF(?,''), ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);"_s,
                {item.id, item.corporationId, item.branchId, item.invoiceSalaryId, item.accountId, item.rowNo,
                 item.employeeCode.trimmed(), item.employeeName.trimmed(), item.employeeEmail.trimmed(),
                 item.birthDate.trimmed(), item.divisionName.trimmed(), item.attendanceDays, item.grossTotal,
                 item.deductionTotal, item.taxTotal, item.ppnTotal, item.takeHomePay, item.emailStatus});
            if (!ri.ok) return ri;
        } else {
            auto ru = db.execPrepared(
                u"UPDATE invoices_salaries_items SET account_id=NULLIF(?,''), employee_code=?, employee_name=?, "
                "employee_email=?, birth_date=?, division_name=?, attendance_days=?, gross_total=?, deduction_total=?, "
                "tax_total=?, ppn_total=?, take_home_pay=?, updated_at=datetime('now') "
                "WHERE id=? AND invoice_salary_id=?;"_s,
                {item.accountId, item.employeeCode.trimmed(), item.employeeName.trimmed(),
                 item.employeeEmail.trimmed(), item.birthDate.trimmed(), item.divisionName.trimmed(),
                 item.attendanceDays, item.grossTotal, item.deductionTotal, item.taxTotal, item.ppnTotal,
                 item.takeHomePay, item.id, batchId});
            if (!ru.ok) return ru;

            auto dc = db.execPrepared(u"DELETE FROM invoices_salaries_item_components WHERE salary_item_id=?;"_s,
                                      {item.id});
            if (!dc.ok) return dc;
            auto dt = db.execPrepared(u"DELETE FROM invoices_salaries_item_taxes WHERE salary_item_id=?;"_s, {item.id});
            if (!dt.ok) return dt;
        }

        for (auto& comp : item.components) {
            if (comp.id.isEmpty()) comp.id = core::PasswordHasher::generateUuid();
            comp.corporationId = item.corporationId;
            comp.branchId = item.branchId;
            comp.salaryItemId = item.id;
            auto rc = db.execPrepared(
                u"INSERT INTO invoices_salaries_item_components(id, corporation_id, branch_id, salary_item_id, "
                "component_id, component_code, component_name, category, amount, source_column_name) "
                "VALUES(?, ?, ?, ?, NULLIF(?,''), ?, ?, ?, ?, ?);"_s,
                {comp.id, comp.corporationId, comp.branchId, comp.salaryItemId, comp.componentId, comp.componentCode,
                 comp.componentName, comp.category, comp.amount, comp.sourceColumnName});
            if (!rc.ok) return rc;
        }

        for (auto& tax : item.taxes) {
            if (tax.id.isEmpty()) tax.id = core::PasswordHasher::generateUuid();
            tax.corporationId = item.corporationId;
            tax.branchId = item.branchId;
            tax.salaryItemId = item.id;
            auto rt = db.execPrepared(
                u"INSERT INTO invoices_salaries_item_taxes(id, corporation_id, branch_id, salary_item_id, "
                "tax_config_id, tax_code, tax_name, tax_rate, tax_base_amount, tax_amount, source_column_name) "
                "VALUES(?, ?, ?, ?, NULLIF(?,''), ?, ?, ?, ?, ?, ?);"_s,
                {tax.id, tax.corporationId, tax.branchId, tax.salaryItemId, tax.taxConfigId, tax.taxCode, tax.taxName,
                 tax.taxRate, tax.taxBaseAmount, tax.taxAmount, tax.sourceColumnName});
            if (!rt.ok) return rt;
        }

        int totalEmp = 0;
        double sumGross = 0.0;
        double sumDed = 0.0;
        double sumTax = 0.0;
        double sumPpn = 0.0;
        double sumThp = 0.0;
        int sentCount = 0;
        db.query(
            u"SELECT count(*), COALESCE(sum(gross_total),0), COALESCE(sum(deduction_total),0), "
            "COALESCE(sum(tax_total),0), COALESCE(sum(ppn_total),0), COALESCE(sum(take_home_pay),0), "
            "COALESCE(sum(CASE WHEN email_status='SENT' THEN 1 ELSE 0 END), 0) "
            "FROM invoices_salaries_items WHERE invoice_salary_id=?;"_s,
            {batchId}, [&](sqlite3_stmt* s) {
                totalEmp = DatabaseManager::colInt(s, 0);
                sumGross = DatabaseManager::colDouble(s, 1);
                sumDed = DatabaseManager::colDouble(s, 2);
                sumTax = DatabaseManager::colDouble(s, 3);
                sumPpn = DatabaseManager::colDouble(s, 4);
                sumThp = DatabaseManager::colDouble(s, 5);
                sentCount = DatabaseManager::colInt(s, 6);
            });
        QString batchStatus = u"DRAFT"_s;
        if (totalEmp > 0 && sentCount == totalEmp) {
            batchStatus = u"SENT_ALL"_s;
        } else if (sentCount > 0) {
            batchStatus = u"PARTIAL_SENT"_s;
        }
        return db.execPrepared(
            u"UPDATE invoices_salaries SET total_employees=?, total_gross=?, total_deductions=?, total_tax=?, "
            "total_ppn=?, total_take_home=?, status=?, updated_at=datetime('now') WHERE id=?;"_s,
            {totalEmp, sumGross, sumDed, sumTax, sumPpn, sumThp, batchStatus, batchId});
    });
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
        st = u"SENT_ALL"_s;
    } else if (sent > 0) {
        st = u"PARTIAL_SENT"_s;
    }
    return DatabaseManager::instance().execPrepared(
        u"UPDATE invoices_salaries SET status=?, updated_at=datetime('now') WHERE id=?;"_s, {st, batchId});
}

} // namespace salaryreport::modules::salary
