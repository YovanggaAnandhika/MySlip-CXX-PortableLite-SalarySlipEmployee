#include "core/crypto/PasswordHasher.h"
#include "database/DatabaseManager.h"
#include "database/MigrationRunner.h"
#include "database/seeders/SeederRunner.h"
#include "modules/organization/OrganizationRepository.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryCsvParser.h"
#include "modules/salary/SalaryXlsxCodec.h"
#include "modules/smtp/SmtpConfigRepository.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>
#include <qpdf/QPDF.hh>

using namespace Qt::StringLiterals;
using namespace salaryreport;

class E2EModuleTest final : public QObject {
    Q_OBJECT

private slots:
    void testEncryptedDbAndWrongPassphrase() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString dbPath = tmp.filePath(u"e2e_mod.db"_s);

        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(dbPath, u"ValidPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);
        db.close();

        QVERIFY(!db.open(dbPath, u"WrongPass!"_s).ok);
        QVERIFY(db.open(dbPath, u"ValidPass123!"_s).ok);
        db.close();
    }

    void testXlsxTemplateRoundTripAndParse() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString dbPath = tmp.filePath(u"e2e_xlsx.db"_s);
        const QString xlsxPath = tmp.filePath(u"Template_Upload_Gaji.xlsx"_s);

        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(dbPath, u"XlsxSecret!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        const auto corps = modules::organization::OrganizationRepository().listCorporations();
        QVERIFY(!corps.isEmpty());
        const auto branches = modules::organization::OrganizationRepository().listBranches(corps.first().id);
        QVERIFY(!branches.isEmpty());

        const QStringList headers = {
            u"No"_s,   u"ID"_s,     u"Nama"_s,   u"Divisi"_s,  u"Email"_s,    u"Tgl Lahir"_s,
            u"GP"_s,   u"Jabatan"_s, u"Total"_s,  u"PPH 21"_s,  u"PPN"_s,      u"Take Home"_s,
        };
        const QStringList sample = {
            u"1"_s,       u"HGS-001"_s, u"Adi Pratama Wijaya"_s, u"IT"_s,    u"hgs_001@hgs.co.id"_s, u"1988-01-01"_s,
            u"5000000"_s, u"500000"_s,  u"5500000"_s,            u"100000"_s, u"0"_s,                 u"5400000"_s,
        };

        QString err;
        QVERIFY2(modules::salary::SalaryXlsxCodec::writeTemplateXlsx(xlsxPath, headers, sample, &err), qPrintable(err));

        QVector<QStringList> rows;
        QVERIFY2(modules::salary::SalaryXlsxCodec::readSheetRows(xlsxPath, rows, &err), qPrintable(err));
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows[0].size(), headers.size());

        const auto parsed =
            modules::salary::SalaryCsvParser::parseFile(xlsxPath, corps.first().id, branches.first().id, u"Default"_s);
        QVERIFY2(parsed.ok, qPrintable(parsed.error));
        QCOMPARE(parsed.items.size(), 1);
        QCOMPARE(parsed.items.first().employeeCode, u"HGS-001"_s);
        QCOMPARE(parsed.items.first().takeHomePay, 5400000.0);

        QCOMPARE(modules::salary::SalaryXlsxCodec::excelSerialToIsoDate(32143.0), u"1988-01-01"_s);
        db.close();
    }

    void testPdfEncryptionAndSmtpSecretRoundTrip() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString dbPath = tmp.filePath(u"e2e_pdf_smtp.db"_s);
        const QString pdfPath = tmp.filePath(u"slip_e2e.pdf"_s);

        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(dbPath, u"PdfSmtpSecret!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        modules::salary::InvoiceSalaryRecord batch;
        batch.batchNumber = u"SAL/2026/12/E2E"_s;
        batch.periodLabel = u"Desember 2026"_s;
        modules::salary::InvoiceSalaryItemRecord item;
        item.employeeCode = u"HGS-001"_s;
        item.employeeName = u"Adi Pratama"_s;
        item.birthDate = u"1988-01-01"_s;
        item.grossTotal = 5500000.0;
        item.takeHomePay = 5400000.0;

        QString err;
        QVERIFY2(modules::salary::PdfSlipGenerator::generateEncryptedSlipPdf(
                     batch, item, u"PT HGS Indonesia"_s, u"Kantor Pusat"_s, pdfPath, &err),
                 qPrintable(err));

        QPDF verifier;
        QVERIFY(verifier.isEncrypted(pdfPath.toStdString().c_str()));
        bool wrongRejected = false;
        try {
            verifier.processFile(pdfPath.toStdString().c_str(), "00000000");
        } catch (...) {
            wrongRejected = true;
        }
        QVERIFY(wrongRejected);
        verifier.processFile(pdfPath.toStdString().c_str(), "01011988");
        QVERIFY(!verifier.getAllPages().empty());

        const auto corps = modules::organization::OrganizationRepository().listCorporations();
        const auto branches = modules::organization::OrganizationRepository().listBranches(corps.first().id);
        modules::smtp::SmtpConfigRecord smtp;
        smtp.corporationId = corps.first().id;
        smtp.branchId = branches.first().id;
        smtp.name = u"E2E SMTP"_s;
        smtp.host = u"smtp.example.com"_s;
        smtp.port = 587;
        smtp.fromEmail = u"noreply@example.com"_s;
        smtp.passwordPlain = u"SuperSecretSmtpPass!"_s;
        QVERIFY(modules::smtp::SmtpConfigRepository().upsertConfig(smtp).ok);

        const auto list = modules::smtp::SmtpConfigRepository().listConfigs(corps.first().id, branches.first().id);
        bool foundSecret = false;
        for (const auto& s : list) {
            if (s.id == smtp.id) {
                QCOMPARE(s.passwordPlain, u"SuperSecretSmtpPass!"_s);
                foundSecret = true;
            }
        }
        QVERIFY(foundSecret);
        db.close();
    }
};

QTEST_MAIN(E2EModuleTest)
#include "e2e_module_test.moc"
