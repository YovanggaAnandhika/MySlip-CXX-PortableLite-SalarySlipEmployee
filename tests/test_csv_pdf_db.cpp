#include "core/crypto/PasswordHasher.h"
#include "database/DatabaseManager.h"
#include "database/MigrationRunner.h"
#include "database/seeders/SeederRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/common/LookupRepository.h"
#include "modules/organization/OrganizationRepository.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryCsvParser.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/smtp/SmtpConfigRepository.h"
#include "modules/smtp/SmtpService.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"

#include <QFile>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTextStream>
#include <QWidget>
#include <QtTest/QtTest>
#include <qpdf/QPDF.hh>
#include <sqlite3.h>

using namespace Qt::StringLiterals;
using namespace salaryreport;

class SalaryReportTest : public QObject {
    Q_OBJECT
private slots:
    void testEncryptedDbCsvImportAndPdfPassword() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString dbPath = tmp.filePath(u"test_enc.db"_s);

        auto& db = database::DatabaseManager::instance();
        const auto openRes = db.open(dbPath, u"SuperSecretKey123!"_s);
        QVERIFY2(openRes.ok, qPrintable(openRes.error));

        const auto migRes = database::MigrationRunner::runMigrations();
        QVERIFY2(migRes.ok, qPrintable(migRes.error));

        // Wrong passphrase must fail
        db.close();
        const auto badRes = db.open(dbPath, u"WrongPassword"_s);
        QVERIFY(!badRes.ok);

        // Reopen with correct passphrase
        QVERIFY(db.open(dbPath, u"SuperSecretKey123!"_s).ok);

        modules::organization::OrganizationRepository orgRepo;
        modules::organization::CorporationRecord corp;
        corp.code = u"HGS"_s;
        corp.name = u"PT HGS Indonesia"_s;
        QVERIFY(orgRepo.upsertCorporation(corp).ok);

        modules::organization::BranchRecord branch;
        branch.corporationId = corp.id;
        branch.code = u"HO"_s;
        branch.name = u"Kantor Pusat"_s;
        branch.isHeadOffice = true;
        QVERIFY(orgRepo.upsertBranch(branch).ok);

        QVERIFY(database::MigrationRunner::seedDefaults(corp.id, branch.id).ok);

        modules::auth::AuthRepository authRepo;
        modules::auth::AccountRecord acc;
        acc.corporationId = corp.id;
        acc.branchId = branch.id;
        acc.employeeCode = u"HGS-034"_s;
        acc.username = u"yovangga"_s;
        acc.fullName = u"Yovangga Anandhika Hadi Putra"_s;
        acc.email = u"yovangga@hgs.co.id"_s;
        acc.birthDate = u"1995-08-17"_s;
        QVERIFY(authRepo.createAccount(acc, core::PasswordHasher::hashPassword(u"pass123"_s), {}).ok);

        const QString csvPath = tmp.filePath(u"gaji_desember.csv"_s);
        {
            QFile f(csvPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream out(&f);
            out << "No,ID,Nama,Divisi,GP,Jabatan,Kendaraan,Lain2,Uang lembur,Tunjangan Kehadiran,THR,Bonus,Hadir,Mkn/Trans,Total,Denda,BPJSTK,BPJS Kesehatan,PPH 21,Take Home\n";
            out << "35,HGS-034,Yovangga Anandhika Hadi Putra,IT,2.560.000,500.000,550.000,1.000.000,150.000,500.000,,,25,1.000.000,6.260.000,93.500,124.445,41.482,33.424,5.967.149\n";
        }

        const auto parsed = modules::salary::SalaryCsvParser::parseFile(csvPath, corp.id, branch.id, u"Default"_s, 11.0);
        QVERIFY2(parsed.ok, qPrintable(parsed.error));
        QCOMPARE(parsed.items.size(), 1);

        const auto& item = parsed.items[0];
        QCOMPARE(item.employeeCode, u"HGS-034"_s);
        QCOMPARE(item.employeeEmail, u"yovangga@hgs.co.id"_s);
        QCOMPARE(item.birthDate, u"1995-08-17"_s);
        QCOMPARE(qRound64(item.grossTotal), 6260000);
        QCOMPARE(qRound64(item.takeHomePay), 5967149);
        QVERIFY(item.components.size() >= 8);
        QVERIFY(item.taxes.size() >= 4); // BPJSTK, BPJS_KES, PPH21, PPN

        modules::salary::InvoiceSalaryRecord batch;
        batch.corporationId = corp.id;
        batch.branchId = branch.id;
        batch.batchNumber = u"SAL/2026/12/001"_s;
        batch.periodMonth = 12;
        batch.periodYear = 2026;
        batch.periodLabel = u"Desember 2026"_s;
        auto itemsCopy = parsed.items;
        QVERIFY(modules::salary::SalaryRepository().createBatchWithItems(batch, itemsCopy).ok);

        modules::salary::InvoiceSalaryItemRecord loaded;
        QVERIFY(modules::salary::SalaryRepository().getItemWithChildren(itemsCopy[0].id, loaded));
        QCOMPARE(loaded.components.size(), item.components.size());
        QCOMPARE(loaded.taxes.size(), item.taxes.size());

        // Test Preview Image rendering (blank & slip A4)
        const QImage blankPreview = modules::salary::PdfSlipGenerator::renderBlankPreviewImage(corp.name, branch.name);
        QVERIFY(!blankPreview.isNull());
        QCOMPARE(blankPreview.width(), 2480);
        QCOMPARE(blankPreview.height(), 3508);

        const QImage slipPreview =
            modules::salary::PdfSlipGenerator::renderSlipPreviewImage(batch, loaded, corp.name, branch.name);
        QVERIFY(!slipPreview.isNull());
        QCOMPARE(slipPreview.width(), 2480);
        QCOMPARE(slipPreview.height(), 3508);

        // Test defaultSlipFilename pattern
        modules::salary::InvoiceSalaryRecord fnBatch;
        fnBatch.periodLabel = u"Desember 2026"_s;
        modules::salary::InvoiceSalaryItemRecord fnItem;
        fnItem.employeeCode = u"HGS-001"_s;
        fnItem.employeeName = u"Yovangga Anandhika"_s;
        QCOMPARE(modules::salary::PdfSlipGenerator::defaultSlipFilename(fnBatch, fnItem),
                 u"SlipGaji-HGS001-YovanggaAnandhika-Desember_2026.pdf"_s);

        // Test defaultSaveFilePath never points to "/"
        const QString defPath = views::ui_utils::defaultSaveFilePath(u"SlipGaji_HGS-034_Desember_2026.pdf"_s);
        QVERIFY(!defPath.startsWith(u"//"_s));
        QVERIFY(QFileInfo(defPath).absolutePath() != u"/"_s);
        QVERIFY(defPath.endsWith(u"/SlipGaji_HGS-034_Desember_2026.pdf"_s));

        // Guard against root directory write failure
        QString pdfErr;
        QVERIFY(!modules::salary::PdfSlipGenerator::generateEncryptedSlipPdf(
            batch, loaded, corp.name, branch.name, u"/SlipGaji_InvalidRoot.pdf"_s, &pdfErr));
        QVERIFY(!pdfErr.isEmpty());

        // Test Blank Template PDF
        const QString blankPdf = tmp.filePath(u"blank.pdf"_s);
        pdfErr.clear();
        QVERIFY2(modules::salary::PdfSlipGenerator::generateBlankTemplatePdf(blankPdf, corp.name, branch.name, &pdfErr),
                 qPrintable(pdfErr));
        QVERIFY(QFile::exists(blankPdf));

        // Test Encrypted Slip PDF with DDMMYYYY password ("17081995")
        const QString encPdf = tmp.filePath(u"slip_enc.pdf"_s);
        QVERIFY2(modules::salary::PdfSlipGenerator::generateEncryptedSlipPdf(batch, loaded, corp.name, branch.name,
                                                                               encPdf, &pdfErr),
                 qPrintable(pdfErr));
        QVERIFY(QFile::exists(encPdf));

        // Verify password protection via QPDF
        bool failedWithoutPw = false;
        try {
            QPDF checkNoPw;
            checkNoPw.processFile(encPdf.toUtf8().constData(), "");
        } catch (...) {
            failedWithoutPw = true;
        }
        QVERIFY(failedWithoutPw);

        QPDF checkWithPw;
        checkWithPw.processFile(encPdf.toUtf8().constData(), "17081995");
        QVERIFY(checkWithPw.isEncrypted());

        db.close();
    }

    void testFullDemoSeeder40EmployeesAllTables() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString dbPath = tmp.filePath(u"test_demo.db"_s);

        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(dbPath, u"DemoSecret123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        const QStringList allTables = {
            u"corporations"_s,
            u"branches"_s,
            u"accounts_departments"_s,
            u"accounts_divisions"_s,
            u"accounts_job_titles"_s,
            u"accounts"_s,
            u"accounts_permissions_role"_s,
            u"accounts_role"_s,
            u"accounts_permissions_lists"_s,
            u"accounts_role_permissions"_s,
            u"accounts_sessions"_s,
            u"salary_components"_s,
            u"tax_configs"_s,
            u"csv_column_mappings"_s,
            u"invoices_salaries"_s,
            u"invoices_salaries_items"_s,
            u"invoices_salaries_item_components"_s,
            u"invoices_salaries_item_taxes"_s,
            u"smtp_configs"_s,
            u"app_settings"_s,
        };

        for (const QString& tbl : allTables) {
            int cnt = 0;
            QVERIFY(db.query(u"SELECT count(*) FROM %1;"_s.arg(tbl), {},
                             [&](sqlite3_stmt* s) { cnt = database::DatabaseManager::colInt(s, 0); }));
            QVERIFY2(cnt > 0, qPrintable(u"Table %1 has 0 rows!"_s.arg(tbl)));
        }

        int empCount = 0;
        db.query(u"SELECT count(*) FROM accounts WHERE employee_code LIKE 'HGS-%';"_s, {},
                 [&](sqlite3_stmt* s) { empCount = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(empCount, 40);

        int batchCount = 0;
        db.query(u"SELECT count(*) FROM invoices_salaries;"_s, {},
                 [&](sqlite3_stmt* s) { batchCount = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(batchCount, 2);

        int itemCount = 0;
        db.query(u"SELECT count(*) FROM invoices_salaries_items;"_s, {},
                 [&](sqlite3_stmt* s) { itemCount = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(itemCount, 80);

        db.close();
    }

    void testTableNoWrapAndAutoFitWidth() {
        QWidget host;
        auto* tbl = views::ui_utils::createCleanTable(
            {u"ID"_s, u"Nama Karyawan"_s, u"Divisi"_s, u"Email"_s, u"Bruto"_s}, 1, &host);
        QVERIFY(!tbl->wordWrap());
        QCOMPARE(tbl->textElideMode(), Qt::ElideNone);
        QCOMPARE(tbl->horizontalScrollBarPolicy(), Qt::ScrollBarAsNeeded);

        tbl->insertRow(0);
        const QStringList rowVals = {u"HGS-024"_s, u"Xavier Tanuwijaya"_s, u"Marketing & Sales"_s,
                                     u"hgs_024@hgs.co.id"_s, u"Rp 8.985.000"_s};
        for (int c = 0; c < rowVals.size(); ++c) {
            tbl->setItem(0, c, new QTableWidgetItem(rowVals[c]));
        }
        views::ui_utils::fitTableColumnsToContent(tbl);

        const QFontMetrics fm(tbl->font());
        for (int c = 0; c < rowVals.size(); ++c) {
            const int textW = fm.horizontalAdvance(rowVals[c]);
            QVERIFY2(tbl->columnWidth(c) >= textW + 24,
                     qPrintable(u"Col %1 too narrow: %2 vs text %3"_s.arg(c).arg(tbl->columnWidth(c)).arg(textW)));
        }
    }

    void testPaginationBarPaging() {
        views::PaginationBar pg;
        QCOMPARE(pg.currentPage(), 1);
        QCOMPARE(pg.pageSize(), 20);

        const auto r1 = views::ui_utils::computePageRange(&pg, 45);
        QCOMPARE(r1.offset, 0);
        QCOMPARE(r1.end, 20);

        auto navBtns = pg.findChildren<QPushButton*>(u"PaginationNavButton"_s);
        QCOMPARE(navBtns.size(), 4);
        navBtns[2]->click(); // Next
        QCOMPARE(pg.currentPage(), 2);
        QCOMPARE(pg.offset(), 20);
        navBtns[1]->click(); // Previous
        QCOMPARE(pg.currentPage(), 1);
        QCOMPARE(pg.offset(), 0);
    }

    void testAllScopeQueriesAndAppSettingsColumns() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString dbPath = tmp.filePath(u"test_all_scope.db"_s);

        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(dbPath, u"ScopeSecret123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        bool hasCorpCol = false;
        bool hasBranchCol = false;
        db.query(u"PRAGMA table_info(app_settings);"_s, {}, [&](sqlite3_stmt* s) {
            const QString col = database::DatabaseManager::colText(s, 1);
            if (col == u"corporation_id"_s) hasCorpCol = true;
            if (col == u"branch_id"_s) hasBranchCol = true;
        });
        QVERIFY(hasCorpCol);
        QVERIFY(hasBranchCol);

        modules::common::LookupRepository lookup;
        const auto allBranches = modules::organization::OrganizationRepository().listBranches(QString());
        QVERIFY(!allBranches.isEmpty());
        QVERIFY(!lookup.resolveCorporationNames({allBranches.first().corporationId}).value(allBranches.first().corporationId).isEmpty());

        const auto allAccounts = modules::auth::AuthRepository().listAccounts(QString(), QString());
        QCOMPARE(allAccounts.size(), 41);
        QVERIFY(!lookup.resolveCorporationNames({allAccounts.first().corporationId}).value(allAccounts.first().corporationId).isEmpty());
        QVERIFY(!lookup.resolveBranchNames({allAccounts.first().branchId}).value(allAccounts.first().branchId).isEmpty());

        const auto allBatches = modules::salary::SalaryRepository().listBatches(QString(), QString());
        QCOMPARE(allBatches.size(), 2);
        QVERIFY(!lookup.resolveCorporationNames({allBatches.first().corporationId}).value(allBatches.first().corporationId).isEmpty());
        QVERIFY(!lookup.resolveBranchNames({allBatches.first().branchId}).value(allBatches.first().branchId).isEmpty());

        const auto allSmtp = modules::smtp::SmtpConfigRepository().listConfigs(QString(), QString());
        QVERIFY(!allSmtp.isEmpty());
        QVERIFY(!lookup.resolveCorporationNames({allSmtp.first().corporationId}).value(allSmtp.first().corporationId).isEmpty());

        db.close();
    }

    void testCorporationLogoAndSmtpTemplate() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"test_logo_smtp.db"_s), u"TestLogo123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        modules::organization::OrganizationRepository orgRepo;
        const auto corps = orgRepo.listCorporations();
        QVERIFY(!corps.isEmpty());
        modules::organization::CorporationRecord corp;
        for (const auto& c : corps) {
            if (c.code == u"HGS"_s) {
                corp = c;
                break;
            }
        }
        QVERIFY(!corp.id.isEmpty());
        QVERIFY(!corp.logoBase64.isEmpty());

        corp.name = u"PT Logo Custom Mandiri"_s;
        QVERIFY(orgRepo.upsertCorporation(corp).ok);

        const auto branches = orgRepo.listBranches(corp.id);
        QVERIFY(!branches.isEmpty());

        modules::smtp::SmtpConfigRepository smtpRepo;
        modules::smtp::SmtpConfigRecord smtp;
        smtp.corporationId = corp.id;
        smtp.branchId = branches.first().id;
        smtp.name = u"Custom Tpl"_s;
        smtp.host = u"smtp.example.com"_s;
        smtp.fromEmail = u"payroll@example.com"_s;
        smtp.emailSubjectTemplate = u"Slip {{periode}} - {{nama_karyawan}} ({{perusahaan}})"_s;
        smtp.emailBodyTemplate = u"Halo {{nama_karyawan}}, THP Anda {{take_home_pay}} dari {{perusahaan}}."_s;
        QVERIFY(smtpRepo.upsertConfig(smtp).ok);

        const auto loadedSmtp = smtpRepo.listConfigs(corp.id, branches.first().id);
        bool foundTpl = false;
        for (const auto& s : loadedSmtp) {
            if (s.id == smtp.id) {
                foundTpl = true;
                QCOMPARE(s.emailSubjectTemplate, smtp.emailSubjectTemplate);
                QCOMPARE(s.emailBodyTemplate, smtp.emailBodyTemplate);
            }
        }
        QVERIFY(foundTpl);

        const QString renderedSubj = modules::smtp::SmtpService::renderTemplate(
            smtp.emailSubjectTemplate, {{u"periode"_s, u"Desember 2026"_s},
                                        {u"nama_karyawan"_s, u"Budi"_s},
                                        {u"perusahaan"_s, corp.name}});
        QCOMPARE(renderedSubj, u"Slip Desember 2026 - Budi (PT Logo Custom Mandiri)"_s);

        modules::salary::InvoiceSalaryRecord batch;
        batch.corporationId = corp.id;
        batch.branchId = branches.first().id;
        batch.periodLabel = u"Desember 2026"_s;
        modules::salary::InvoiceSalaryItemRecord item;
        item.corporationId = corp.id;
        item.branchId = branches.first().id;
        item.employeeCode = u"EMP-1"_s;
        item.employeeName = u"Budi"_s;
        item.grossTotal = 5000000.0;
        item.takeHomePay = 5000000.0;
        const QImage preview = modules::salary::PdfSlipGenerator::renderSlipPreviewImage(
            batch, item, u"Semua Perusahaan"_s, u"Semua Cabang"_s, modules::salary::PdfPaperSize::A4);
        QVERIFY(!preview.isNull());

        db.close();
    }
};

QTEST_MAIN(SalaryReportTest)
#include "test_csv_pdf_db.moc"
