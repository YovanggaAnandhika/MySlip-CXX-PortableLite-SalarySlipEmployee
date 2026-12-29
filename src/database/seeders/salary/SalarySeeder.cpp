#include "database/seeders/salary/SalarySeeder.h"

#include "core/crypto/PasswordHasher.h"
#include "modules/auth/AuthRepository.h"
#include "modules/common/LookupRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/salary/SalaryService.h"

#include <QHash>
#include <cmath>
#include <sqlite3.h>

using namespace Qt::StringLiterals;

namespace salaryreport::database::seeders::salary {

DbResult SalarySeeder::seedDemo(const QString& corpId, const QString& branchId, const QString& createdByAccountId) {
    auto& db = DatabaseManager::instance();
    int existingBatches = 0;
    db.query(u"SELECT count(*) FROM invoices_salaries WHERE corporation_id=? AND branch_id=?;"_s, {corpId, branchId},
             [&](sqlite3_stmt* s) { existingBatches = DatabaseManager::colInt(s, 0); });
    if (existingBatches > 0) return {true, {}};

    modules::auth::AuthRepository authRepo;
    const auto accounts = authRepo.listAccounts(corpId, branchId);
    QVector<modules::auth::AccountRecord> employees;
    for (const auto& a : accounts) {
        if (a.employeeCode.startsWith(u"HGS-"_s)) {
            employees.append(a);
        }
    }
    if (employees.isEmpty()) return {true, {}};

    modules::master::MasterConfigRepository mstRepo;
    QHash<QString, modules::master::SalaryComponentRecord> compByCode;
    for (const auto& c : mstRepo.listSalaryComponents(corpId, branchId)) {
        compByCode.insert(c.code, c);
    }
    QHash<QString, modules::master::TaxConfigRecord> taxByCode;
    for (const auto& t : mstRepo.listTaxConfigs(corpId, branchId)) {
        taxByCode.insert(t.code, t);
    }

    auto makeBatch = [&](int month, int year, const QString& batchNo, const QString& fileName,
                         bool markSomeSent) -> DbResult {
        modules::salary::InvoiceSalaryRecord batch;
        batch.corporationId = corpId;
        batch.branchId = branchId;
        batch.batchNumber = batchNo;
        batch.periodMonth = month;
        batch.periodYear = year;
        batch.periodLabel =
            u"%1 %2"_s.arg(modules::salary::SalaryService::monthNameId(month)).arg(year);
        batch.sourceFilename = fileName;
        batch.createdBy = createdByAccountId;
        batch.status = markSomeSent ? u"PARTIAL_SENT"_s : u"DRAFT"_s;

        QVector<modules::salary::InvoiceSalaryItemRecord> items;
        items.reserve(employees.size());

        QStringList divIds;
        for (const auto& emp : employees) {
            if (!emp.divisionId.isEmpty()) divIds.append(emp.divisionId);
        }
        const auto divNames = modules::common::LookupRepository().resolveDivisionNames(divIds);

        for (int i = 0; i < employees.size(); ++i) {
            const auto& emp = employees[i];
            modules::salary::InvoiceSalaryItemRecord it;
            it.corporationId = corpId;
            it.branchId = branchId;
            it.accountId = emp.id;
            it.rowNo = i + 1;
            it.employeeCode = emp.employeeCode;
            it.employeeName = emp.fullName;
            it.employeeEmail = emp.email;
            it.birthDate = emp.birthDate;
            it.divisionName = divNames.value(emp.divisionId, u"IT"_s);
            it.attendanceDays = 22 + (i % 5);

            // Exact numbers from reference attachment for HGS-034, varied realistically for the 40 employees
            double gp = 2560000.0 + ((i % 8) * 350000.0);
            double jab = 500000.0 + ((i % 4) * 250000.0);
            double kend = 550000.0;
            double lain2 = (i % 3 == 0) ? 1000000.0 : 450000.0;
            double lembur = (i % 5) * 75000.0;
            double hadirTunj = 500000.0;
            double thr = (month == 12 && i % 4 == 0) ? 1500000.0 : 0.0;
            double bonus = (month == 12 && i % 6 == 0) ? 750000.0 : 0.0;
            double makan = 1000000.0;
            double denda = (i % 7 == 0) ? 93500.0 : ((i % 4) * 25000.0);

            if (emp.employeeCode == u"HGS-034"_s) {
                it.attendanceDays = 25;
                gp = 2560000.0;
                jab = 500000.0;
                kend = 550000.0;
                lain2 = 1000000.0;
                lembur = 150000.0;
                hadirTunj = 500000.0;
                thr = 0.0;
                bonus = 0.0;
                makan = 1000000.0;
                denda = 93500.0;
            }

            const double gross = gp + jab + kend + lain2 + lembur + hadirTunj + thr + bonus + makan;
            double bpjstk = std::round(gross * 0.02);
            double bpjsKes = std::round(gross * 0.01);
            double pph21 = std::round(gross * 0.005);

            if (emp.employeeCode == u"HGS-034"_s) {
                bpjstk = 124445.0;
                bpjsKes = 41482.0;
                pph21 = 33424.0;
            }

            const double taxSum = bpjstk + bpjsKes + pph21;
            const double thp = gross - denda - taxSum;

            it.grossTotal = gross;
            it.deductionTotal = denda;
            it.taxTotal = taxSum;
            it.ppnTotal = 0.0;
            it.takeHomePay = thp;
            it.emailStatus = (markSomeSent && i < 15) ? u"SENT"_s : u"PENDING"_s;
            if (it.emailStatus == u"SENT"_s) {
                it.emailSentAt = u"2026-12-01 09:00:00"_s;
            }

            auto addComp = [&](const QString& code, const QString& hdr, double amt) {
                const auto c = compByCode.value(code);
                modules::salary::InvoiceSalaryComponentItem ci;
                ci.componentId = c.id;
                ci.componentCode = code;
                ci.componentName = c.name.isEmpty() ? hdr : c.name;
                ci.category = c.category.isEmpty() ? u"EARNING"_s : c.category;
                ci.amount = amt;
                ci.sourceColumnName = hdr;
                it.components.append(ci);
            };
            addComp(u"GP"_s, u"GP"_s, gp);
            addComp(u"JABATAN"_s, u"Jabatan"_s, jab);
            addComp(u"KENDARAAN"_s, u"Kendaraan"_s, kend);
            addComp(u"LAIN2"_s, u"Lain2"_s, lain2);
            addComp(u"LEMBUR"_s, u"Uang lembur"_s, lembur);
            addComp(u"KEHADIRAN"_s, u"Tunjangan Kehadiran"_s, hadirTunj);
            addComp(u"THR"_s, u"THR"_s, thr);
            addComp(u"BONUS"_s, u"Bonus"_s, bonus);
            addComp(u"MAKAN_TRANS"_s, u"Mkn/Trans"_s, makan);
            addComp(u"DENDA"_s, u"Denda"_s, denda);

            auto addTax = [&](const QString& code, const QString& hdr, double amt) {
                const auto t = taxByCode.value(code);
                modules::salary::InvoiceSalaryTaxItem ti;
                ti.taxConfigId = t.id;
                ti.taxCode = code;
                ti.taxName = t.name.isEmpty() ? hdr : t.name;
                ti.taxRate = t.rate;
                ti.taxBaseAmount = gross;
                ti.taxAmount = amt;
                ti.sourceColumnName = hdr;
                it.taxes.append(ti);
            };
            addTax(u"BPJSTK"_s, u"BPJSTK"_s, bpjstk);
            addTax(u"BPJS_KES"_s, u"BPJS Kesehatan"_s, bpjsKes);
            addTax(u"PPH21"_s, u"PPH 21"_s, pph21);

            items.append(it);
        }

        return modules::salary::SalaryRepository().createBatchWithItems(batch, items);
    };

    auto r1 = makeBatch(11, 2026, u"SAL/2026/11/001"_s, u"payroll_november_2026.csv"_s, true);
    if (!r1.ok) return r1;

    return makeBatch(12, 2026, u"SAL/2026/12/001"_s, u"payroll_desember_2026.csv"_s, false);
}

} // namespace salaryreport::database::seeders::salary
