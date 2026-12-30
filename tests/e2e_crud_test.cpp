#include "core/crypto/PasswordHasher.h"
#include "database/DatabaseManager.h"
#include "database/MigrationRunner.h"
#include "database/seeders/SeederRunner.h"
#include "modules/auth/AccountSpreadsheetImporter.h"
#include "modules/auth/AuthRepository.h"
#include "modules/auth/AuthService.h"
#include "modules/common/LookupRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "modules/organization/OrganizationRepository.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/salary/SalaryXlsxCodec.h"

#include <QTemporaryDir>
#include <QThread>
#include <QtTest/QtTest>
#include <atomic>

using namespace Qt::StringLiterals;
using namespace salaryreport;

class E2ECrudTest final : public QObject {
    Q_OBJECT

private slots:
    void testOrganizationCrudAndPaged() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"crud_org.db"_s), u"CrudPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);

        modules::organization::OrganizationRepository orgRepo;
        modules::organization::CorporationRecord corp;
        corp.code = u"E2EC"_s;
        corp.name = u"PT E2E Nusantara"_s;
        QVERIFY(orgRepo.upsertCorporation(corp).ok);

        modules::organization::BranchRecord br;
        br.corporationId = corp.id;
        br.code = u"CAB1"_s;
        br.name = u"Cabang E2E"_s;
        QVERIFY(orgRepo.upsertBranch(br).ok);

        modules::organization::DepartmentRecord dept;
        dept.corporationId = corp.id;
        dept.branchId = br.id;
        dept.code = u"ENG"_s;
        dept.name = u"Engineering"_s;
        QVERIFY(orgRepo.upsertDepartment(dept).ok);

        modules::organization::DivisionRecord div;
        div.corporationId = corp.id;
        div.branchId = br.id;
        div.departmentId = dept.id;
        div.code = u"DEV"_s;
        div.name = u"Software Dev"_s;
        QVERIFY(orgRepo.upsertDivision(div).ok);

        modules::organization::JobTitleRecord job;
        job.corporationId = corp.id;
        job.branchId = br.id;
        job.divisionId = div.id;
        job.code = u"SWE"_s;
        job.name = u"Engineer"_s;
        QVERIFY(orgRepo.upsertJobTitle(job).ok);

        const auto pagedDepts = orgRepo.listDepartmentsPaged(QString(), QString(), 10, 0);
        QCOMPARE(pagedDepts.totalCount, 1);
        QCOMPARE(pagedDepts.items.first().code, u"ENG"_s);

        modules::common::LookupRepository lookup;
        QCOMPARE(lookup.resolveCorporationNames({corp.id}).value(corp.id), u"PT E2E Nusantara"_s);
        QCOMPARE(lookup.resolveBranchNames({br.id}).value(br.id), u"Cabang E2E"_s);
        QCOMPARE(lookup.resolveDepartmentNames({dept.id}).value(dept.id), u"Engineering"_s);
        QCOMPARE(lookup.resolveDivisionNames({div.id}).value(div.id), u"Software Dev"_s);
        QCOMPARE(lookup.resolveJobTitleNames({job.id}).value(job.id), u"Engineer"_s);

        QVERIFY(orgRepo.deleteJobTitle(job.id).ok);
        QVERIFY(orgRepo.deleteDivision(div.id).ok);
        QVERIFY(orgRepo.deleteDepartment(dept.id).ok);
        QVERIFY(orgRepo.deleteBranch(br.id).ok);
        QVERIFY(orgRepo.deleteCorporation(corp.id).ok);
        QCOMPARE(orgRepo.listCorporations().size(), 0);
        db.close();
    }

    void testAuthRbacJunctionCrudAndPaged() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"crud_auth.db"_s), u"CrudAuth123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        modules::auth::AuthRepository authRepo;
        const auto page1 = authRepo.listAccountsPaged(QString(), QString(), 20, 0);
        QCOMPARE(page1.totalCount, 41);
        QCOMPARE(page1.items.size(), 20);
        const auto page3 = authRepo.listAccountsPaged(QString(), QString(), 20, 40);
        QCOMPARE(page3.items.size(), 1);

        const auto corps = modules::organization::OrganizationRepository().listCorporations();
        const auto branches = modules::organization::OrganizationRepository().listBranches(corps.first().id);
        const QString corpId = corps.first().id;
        const QString branchId = branches.first().id;

        modules::auth::PermissionListItem perm;
        perm.id = core::PasswordHasher::generateUuid();
        perm.corporationId = corpId;
        perm.branchId = branchId;
        perm.groupCode = u"E2E"_s;
        perm.code = u"e2e.test"_s;
        perm.name = u"E2E Permission"_s;
        QVERIFY(authRepo.upsertPermission(perm).ok);

        modules::auth::RoleRecord role;
        role.id = core::PasswordHasher::generateUuid();
        role.corporationId = corpId;
        role.branchId = branchId;
        role.code = u"E2E_ROLE"_s;
        role.name = u"E2E Role"_s;
        QVERIFY(authRepo.upsertRole(role, {perm.id}).ok);

        const QString accId = page1.items.first().id;
        QVERIFY(authRepo.upsertAccountRole(QString(), QString(), accId, role.id, corpId, branchId).ok);
        const auto junctions = authRepo.listAccountRoleJunctions(corpId, branchId);
        bool foundJunction = false;
        for (const auto& j : junctions) {
            if (j.accountId == accId && j.roleId == role.id) foundJunction = true;
        }
        QVERIFY(foundJunction);

        QVERIFY(authRepo.deleteAccountRole(accId, role.id).ok);
        QVERIFY(authRepo.deleteRole(role.id).ok);
        QVERIFY(authRepo.deletePermission(perm.id).ok);
        db.close();
    }

    void testSessionDeletedOnLogout() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"crud_session.db"_s), u"SessPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        modules::auth::AuthService auth;
        const auto login = auth.login(u"admin"_s, u"admin123"_s);
        QVERIFY2(login.ok, qPrintable(login.error));
        QVERIFY(!login.session.token.isEmpty());

        const QString tokenHash = core::PasswordHasher::sha256Hex(login.session.token);
        int cntBefore = 0;
        db.query(u"SELECT count(*) FROM accounts_sessions WHERE token_hash=?;"_s, {tokenHash},
                 [&](sqlite3_stmt* s) { cntBefore = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(cntBefore, 1);

        auth.logout();

        int cntAfter = -1;
        db.query(u"SELECT count(*) FROM accounts_sessions WHERE token_hash=?;"_s, {tokenHash},
                 [&](sqlite3_stmt* s) { cntAfter = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(cntAfter, 0);
        QVERIFY(!modules::auth::AuthService::currentSession().loggedIn);
        db.close();
    }

    void testAtomicTransactionRollbackAndConcurrency() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"atomic_tx.db"_s), u"AtomicPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);

        modules::organization::OrganizationRepository orgRepo;
        modules::organization::CorporationRecord c1;
        c1.code = u"ATOMIC1"_s;
        c1.name = u"PT Atomic Satu"_s;
        QVERIFY(orgRepo.upsertCorporation(c1).ok);

        // Simulated mid-transaction failure must rollback completely
        const auto failedTx = db.transaction([&]() -> database::DbResult {
            modules::organization::CorporationRecord c2;
            c2.code = u"ROLLBACK"_s;
            c2.name = u"PT Must Rollback"_s;
            auto r = orgRepo.upsertCorporation(c2);
            if (!r.ok) return r;
            return {false, u"Simulated failure"_s};
        });
        QVERIFY(!failedTx.ok);
        QCOMPARE(orgRepo.listCorporations().size(), 1);

        // Nested savepoint rollback inside an outer commit must preserve outer insert only
        const auto nestedTx = db.transaction([&]() -> database::DbResult {
            modules::organization::CorporationRecord cOuter;
            cOuter.code = u"OUTER"_s;
            cOuter.name = u"PT Outer Commit"_s;
            auto rOuter = orgRepo.upsertCorporation(cOuter);
            if (!rOuter.ok) return rOuter;

            const auto innerFail = db.transaction([&]() -> database::DbResult {
                modules::organization::CorporationRecord cInner;
                cInner.code = u"INNER_RB"_s;
                cInner.name = u"PT Inner Rollback"_s;
                auto rInner = orgRepo.upsertCorporation(cInner);
                if (!rInner.ok) return rInner;
                return {false, u"Inner abort"_s};
            });
            Q_UNUSED(innerFail);
            return {true, {}};
        });
        QVERIFY(nestedTx.ok);
        QCOMPARE(orgRepo.listCorporations().size(), 2);

        // Concurrent multi-thread transactions must serialize cleanly without race condition
        QVector<QThread*> workers;
        std::atomic<int> okCount{0};
        for (int t = 0; t < 6; ++t) {
            auto* th = QThread::create([t, &db, &orgRepo, &okCount]() {
                const auto r = db.transaction([t, &orgRepo]() -> database::DbResult {
                    modules::organization::CorporationRecord c;
                    c.code = u"THR%1"_s.arg(t);
                    c.name = u"PT Thread %1"_s.arg(t);
                    return orgRepo.upsertCorporation(c);
                });
                if (r.ok) okCount.fetch_add(1, std::memory_order_relaxed);
            });
            workers.append(th);
            th->start();
        }
        for (auto* th : workers) {
            th->wait();
            delete th;
        }
        QCOMPARE(okCount.load(), 6);
        QCOMPARE(orgRepo.listCorporations().size(), 8);
        db.close();
    }

    void testManualSalaryBatchAndItemCrud() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"crud_salary_manual.db"_s), u"CrudPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);

        modules::organization::OrganizationRepository orgRepo;
        modules::organization::CorporationRecord corp;
        corp.code = u"MANC"_s;
        corp.name = u"PT Manual Salary"_s;
        QVERIFY(orgRepo.upsertCorporation(corp).ok);

        modules::organization::BranchRecord br;
        br.corporationId = corp.id;
        br.code = u"HQ"_s;
        br.name = u"Kantor Pusat"_s;
        QVERIFY(orgRepo.upsertBranch(br).ok);

        modules::salary::SalaryRepository salRepo;
        modules::salary::InvoiceSalaryRecord batch;
        batch.corporationId = corp.id;
        batch.branchId = br.id;
        batch.batchNumber = u"SAL/2026/12/MANUAL"_s;
        batch.periodMonth = 12;
        batch.periodYear = 2026;
        batch.periodLabel = u"Desember 2026"_s;
        QVERIFY(salRepo.saveBatchHeader(batch).ok);
        QVERIFY(!batch.id.isEmpty());

        batch.batchNumber = u"SAL/2026/12/MANUAL-REV"_s;
        QVERIFY(salRepo.saveBatchHeader(batch).ok);

        modules::salary::InvoiceSalaryRecord loadedBatch;
        QVERIFY(salRepo.getBatchById(batch.id, loadedBatch));
        QCOMPARE(loadedBatch.batchNumber, u"SAL/2026/12/MANUAL-REV"_s);
        QCOMPARE(loadedBatch.totalEmployees, 0);

        modules::salary::InvoiceSalaryItemRecord item1;
        item1.employeeCode = u"EMP-001"_s;
        item1.employeeName = u"Budi Manual"_s;
        item1.employeeEmail = u"budi@example.com"_s;
        item1.divisionName = u"IT"_s;
        item1.attendanceDays = 22.0;
        item1.components.append({{}, {}, {}, {}, {}, u"GP"_s, u"Gaji Pokok"_s, u"EARNING"_s, 5000000.0, u"INPUT_MANUAL"_s});
        item1.components.append({{}, {}, {}, {}, {}, u"POTONGAN"_s, u"Potongan"_s, u"DEDUCTION"_s, 200000.0, u"INPUT_MANUAL"_s});
        item1.taxes.append({{}, {}, {}, {}, {}, u"PPH21"_s, u"PPh 21"_s, 0.0, 5000000.0, 100000.0, u"INPUT_MANUAL"_s});
        QVERIFY(salRepo.upsertManualBatchItem(batch.id, item1).ok);
        QVERIFY(!item1.id.isEmpty());
        QCOMPARE(item1.takeHomePay, 4700000.0);

        modules::salary::InvoiceSalaryItemRecord item2;
        item2.employeeCode = u"EMP-002"_s;
        item2.employeeName = u"Sari Manual"_s;
        item2.grossTotal = 3000000.0;
        item2.deductionTotal = 0.0;
        item2.taxTotal = 50000.0;
        item2.ppnTotal = 0.0;
        QVERIFY(salRepo.upsertManualBatchItem(batch.id, item2).ok);

        QVERIFY(salRepo.getBatchById(batch.id, loadedBatch));
        QCOMPARE(loadedBatch.totalEmployees, 2);
        QCOMPARE(loadedBatch.totalGross, 8000000.0);
        QCOMPARE(loadedBatch.totalDeductions, 200000.0);
        QCOMPARE(loadedBatch.totalTax, 150000.0);
        QCOMPARE(loadedBatch.totalTakeHome, 7650000.0);

        // Edit item1 and verify batch totals update atomically
        item1.components[0].amount = 6000000.0;
        QVERIFY(salRepo.upsertManualBatchItem(batch.id, item1).ok);
        QVERIFY(salRepo.getBatchById(batch.id, loadedBatch));
        QCOMPARE(loadedBatch.totalEmployees, 2);
        QCOMPARE(loadedBatch.totalGross, 9000000.0);
        QCOMPARE(loadedBatch.totalTakeHome, 8650000.0);

        db.close();
    }

    void testAccountExcelExportAndImportAutoCreateOrg() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"crud_acc_xlsx.db"_s), u"CrudPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedBase(u"admin"_s, u"Admin123!"_s).ok);

        modules::organization::OrganizationRepository orgRepo;
        const auto corps = orgRepo.listCorporations();
        QVERIFY(!corps.isEmpty());
        const QString corpId = corps.first().id;
        const auto branches = orgRepo.listBranches(corpId);
        QVERIFY(!branches.isEmpty());
        const QString branchId = branches.first().id;

        const QString xlsxPath = tmp.filePath(u"karyawan_import.xlsx"_s);
        const QVector<QStringList> sampleRows = {
            {u"EMP-101"_s, u"andi_101"_s, u"Andi Pratama"_s, u"andi@example.com"_s, u"1994-03-21"_s,
             u"Riset & Inovasi"_s, u"AI Engineering"_s, u"ML Engineer"_s, u"EMPLOYEE"_s, u"Secret123!"_s, u"YA"_s},
            {u"EMP-102"_s, u""_s, u"Siti Rahma"_s, u"siti@example.com"_s, u"15/08/1996"_s,
             u"Riset & Inovasi"_s, u"Data Platform"_s, u"Data Analyst"_s, u"EMPLOYEE"_s, u""_s, u"YA"_s},
        };
        QString writeErr;
        QVERIFY(modules::salary::SalaryXlsxCodec::writeTemplateXlsx(
            xlsxPath, modules::auth::AccountSpreadsheetImporter::standardHeaders(), sampleRows, &writeErr));

        const auto parsed = modules::auth::AccountSpreadsheetImporter::parseExcelFile(xlsxPath);
        QVERIFY(parsed.ok);
        QCOMPARE(parsed.rows.size(), 2);
        QCOMPARE(parsed.rows[1].username, u"emp-102"_s);
        QCOMPARE(parsed.rows[1].birthDate, u"1996-08-15"_s);

        modules::auth::AuthRepository authRepo;
        const auto sum = authRepo.importAccountsAtomic(corpId, branchId, parsed.rows);
        QVERIFY(sum.ok);
        QCOMPARE(sum.insertedCount, 2);
        QCOMPARE(sum.updatedCount, 0);
        QCOMPARE(sum.createdDepartments, 1);
        QCOMPARE(sum.createdDivisions, 2);
        QCOMPARE(sum.createdJobTitles, 2);

        QCOMPARE(orgRepo.listDepartments(corpId, branchId).size(), 1);
        QCOMPARE(orgRepo.listDivisions(corpId, branchId).size(), 2);
        QCOMPARE(orgRepo.listJobTitles(corpId, branchId).size(), 2);

        // Re-import with update + existing org should not duplicate Dept/Div/Job
        auto rows2 = parsed.rows;
        rows2[0].fullName = u"Andi Pratama Updated"_s;
        const auto sum2 = authRepo.importAccountsAtomic(corpId, branchId, rows2);
        QVERIFY(sum2.ok);
        QCOMPARE(sum2.insertedCount, 0);
        QCOMPARE(sum2.updatedCount, 2);
        QCOMPARE(sum2.createdDepartments, 0);
        QCOMPARE(sum2.createdDivisions, 0);
        QCOMPARE(sum2.createdJobTitles, 0);

        db.close();
    }
};

QTEST_MAIN(E2ECrudTest)
#include "e2e_crud_test.moc"
