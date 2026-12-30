#include "views/components/salary/SalaryBatchListPanel.h"

#include "core/async/AsyncTaskRunner.h"
#include "core/crypto/PasswordHasher.h"
#include "modules/auth/AuthRepository.h"
#include "modules/auth/AuthService.h"
#include "modules/common/LookupRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/salary/SalaryService.h"
#include "modules/salary/SalaryXlsxCodec.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/salary/SalaryExcelImportTab.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QDate>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views {

SalaryBatchListPanel::SalaryBatchListPanel(const QString& corpId, const QString& branchId, const QString& corpName,
                                           const QString& branchName, const QString& accountId, ThemeMode mode,
                                           QWidget* parent)
    : QWidget(parent),
      corpId_(corpId),
      branchId_(branchId),
      corpName_(corpName),
      branchName_(branchName),
      accountId_(accountId),
      mode_(mode) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* headerBar = new QWidget(this);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* bar = new QHBoxLayout(headerBar);
    bar->setContentsMargins(20, 12, 20, 12);
    bar->setSpacing(8);
    bar->addWidget(
        createPanelTitleBlock(u"Data Gaji Karyawan"_s,
                              u"Daftar batch gaji bulanan"_s,
                              headerBar),
        1);

    auto* previewBlankBtn = createIconActionBtn(MenuIconKind::Preview, u"Preview Contoh Slip Gaji Kosong"_s, headerBar);
    auto* templateCsvBtn = createIconActionBtn(MenuIconKind::DownloadPdf, u"Unduh Template Format Upload Excel (.xlsx)"_s, headerBar);
    auto* refreshBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang Data"_s, headerBar);
    auto* addManualBtn = createIconActionBtn(MenuIconKind::Add, u"Tambah Group / Batch Gaji Manual"_s, headerBar);
    auto* importBtn = createIconActionBtn(MenuIconKind::UploadCsv, u"Import Excel Gaji Bulanan (.xlsx / .xls)"_s, headerBar, true);

    connect(previewBlankBtn, &QPushButton::clicked, this, &SalaryBatchListPanel::openBlankSlipPreviewRequested);
    connect(templateCsvBtn, &QPushButton::clicked, this, &SalaryBatchListPanel::onDownloadTemplateCsv);
    connect(refreshBtn, &QPushButton::clicked, this, &SalaryBatchListPanel::refresh);
    connect(addManualBtn, &QPushButton::clicked, this, [this]() { openManualBatchFormTab(nullptr); });
    connect(importBtn, &QPushButton::clicked, this, &SalaryBatchListPanel::onImportCsv);

    previewBlankBtn->setVisible(modules::auth::AuthService::hasAnyPermission(
        {u"salary.pdf.preview"_s, u"salary.pdf.download"_s, u"salary.view"_s}));
    templateCsvBtn->setVisible(modules::auth::AuthService::hasPermission(u"salary.import"_s));
    addManualBtn->setVisible(modules::auth::AuthService::hasPermission(u"salary.import"_s));
    importBtn->setVisible(modules::auth::AuthService::hasPermission(u"salary.import"_s));

    bar->addWidget(previewBlankBtn);
    bar->addWidget(templateCsvBtn);
    bar->addWidget(refreshBtn);
    bar->addWidget(addManualBtn);
    bar->addWidget(importBtn);
    root->addWidget(headerBar);

    pagination_ = new PaginationBar(this);
    connect(pagination_, &PaginationBar::pageChanged, this, [this](int, int) { refresh(); });

    table_ = createCleanTable({u"No. Batch"_s, u"Perusahaan"_s, u"Cabang"_s, u"Periode Bulan"_s, u"File Sumber"_s,
                               u"Karyawan"_s, u"Total Bruto"_s, u"Total PPN"_s, u"Total Take Home"_s, u"Status"_s},
                              4, this);
    root->addWidget(createTableSearchBar(table_, this, pagination_, [this]() { refresh(); }));

    connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row < 0) return;
        const QString batchId = table_->item(row, 0)->data(Qt::UserRole).toString();
        const QString label = table_->item(row, 3)->text();
        if (!batchId.isEmpty()) emit openBatchRequested(batchId, label);
    });

    attachTableContextMenu(
        table_,
        {.onAdd = [this]() { openManualBatchFormTab(nullptr); },
         .onEdit =
             [this](int row) {
                 if (row < 0 || row >= batches_.size()) return;
                 openManualBatchFormTab(&batches_[row]);
             },
         .onDelete =
             [this](int row) {
                 if (row < 0) return;
                 const QString batchId = table_->item(row, 0)->data(Qt::UserRole).toString();
                 const QString label = table_->item(row, 3)->text();
                 if (FramelessModalDialog::confirm(u"Hapus Batch Gaji"_s,
                                                   u"Hapus batch %1 (%2) beserta seluruh itemnya?"_s.arg(
                                                       table_->item(row, 0)->text(), label),
                                                   mode_, this, true)) {
                     modules::salary::SalaryRepository().deleteBatch(batchId);
                     refresh();
                 }
             },
         .onRefresh = [this]() { refresh(); },
         .openLabel = u"Buka Detail Slip Gaji"_s,
         .onOpen =
             [this](int row) {
                 if (row < 0) return;
                 const QString batchId = table_->item(row, 0)->data(Qt::UserRole).toString();
                 const QString label = table_->item(row, 3)->text();
                 if (!batchId.isEmpty()) emit openBatchRequested(batchId, label);
             },
         .onDeleteAll =
             [this]() {
                 if (!FramelessModalDialog::confirm(
                         u"Hapus Semua Batch Gaji"_s,
                         u"Seluruh batch gaji dan rincian slip pada scope aktif akan dihapus permanen. Lanjutkan?"_s,
                         mode_, this, true)) {
                     return;
                 }
                 auto& db = database::DatabaseManager::instance();
                 QString sql = u"DELETE FROM invoices_salaries WHERE 1=1"_s;
                 QVector<QVariant> params;
                 database::DatabaseManager::appendTenantFilter(sql, params, QString(), corpId_, branchId_);
                 sql += u";"_s;
                 db.execPrepared(sql, params);
                 refresh();
             },
         .deleteAllPermission = u"salary.delete_all"_s,
         .addPermissions = {u"salary.import"_s},
         .editPermissions = {u"salary.import"_s},
         .deletePermissions = {u"salary.delete"_s}});

    root->addWidget(table_, 1);
    root->addWidget(pagination_);
    refresh();
}

void SalaryBatchListPanel::setTenantContext(const QString& corpId, const QString& branchId, const QString& corpName,
                                            const QString& branchName) {
    corpId_ = corpId;
    branchId_ = branchId;
    corpName_ = corpName;
    branchName_ = branchName;
    refresh();
}

void SalaryBatchListPanel::refresh() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct BatchPageBundle {
        modules::PagedResult<modules::salary::InvoiceSalaryRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> BatchPageBundle {
            BatchPageBundle res;
            res.paged = modules::salary::SalaryRepository().listBatchesPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& b : res.paged.items) {
                corpIds.append(b.corporationId);
                branchIds.append(b.branchId);
            }
            modules::common::LookupRepository lookup;
            res.corpNames = lookup.resolveCorporationNames(corpIds);
            res.branchNames = lookup.resolveBranchNames(branchIds);
            return res;
        },
        [this](const BatchPageBundle& res) {
            batches_ = res.paged.items;
            if (pagination_) pagination_->setTotalItems(res.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& b : batches_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                auto* it0 = new QTableWidgetItem(b.batchNumber);
                it0->setData(Qt::UserRole, b.id);
                table_->setItem(r, 0, it0);
                table_->setItem(r, 1, new QTableWidgetItem(res.corpNames.value(b.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(res.branchNames.value(b.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(b.periodLabel));
                table_->setItem(r, 4, new QTableWidgetItem(b.sourceFilename));
                table_->setItem(r, 5, new QTableWidgetItem(QString::number(b.totalEmployees)));
                table_->setItem(r, 6, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(b.totalGross)));
                table_->setItem(r, 7, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(b.totalPpn)));
                table_->setItem(r, 8, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(b.totalTakeHome)));
                table_->setItem(r, 9, new QTableWidgetItem(b.status));
            }
            fitTableColumnsToContent(table_);
        });
}

void SalaryBatchListPanel::onImportCsv() {
    QString targetCorpId;
    QString targetBranchId;
    if (!ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString tabKey = u"salary:import:%1:%2"_s.arg(targetCorpId, targetBranchId);
    auto* tab = new SalaryExcelImportTab(targetCorpId, targetBranchId, accountId_, mode_);
    connect(tab, &SalaryExcelImportTab::batchSaved, this, [this](const QString& batchId, const QString& periodLabel) {
        refresh();
        emit openBatchRequested(batchId, periodLabel);
    });
    connect(tab, &SalaryExcelImportTab::closeRequested, this, [this, tabKey]() { emit closeFormTabRequested(tabKey); });
    emit openFormTabRequested(tabKey, u"Import Gaji Excel"_s, tab);
}

void SalaryBatchListPanel::onDownloadTemplateCsv() {
    QString outPath = QFileDialog::getSaveFileName(this, u"Simpan Template Format Upload Excel"_s,
                                                   defaultSaveFilePath(u"Template_Upload_Gaji.xlsx"_s),
                                                   u"Excel Workbook (*.xlsx)"_s);
    if (outPath.isEmpty()) return;
    if (!outPath.endsWith(u".xlsx"_s, Qt::CaseInsensitive)) outPath += u".xlsx"_s;

    core::AsyncTaskRunner::run(
        this,
        [corpId = corpId_, branchId = branchId_, outPath]() -> QString {
            QStringList headers;
            const auto mappings = modules::master::MasterConfigRepository().listCsvMappings(corpId, branchId, u"Default"_s);
            QVector<modules::master::CsvColumnMappingRecord> activeMaps;
            QSet<QString> seenHeaders;
            for (const auto& m : mappings) {
                if (!m.isActive || m.excelColumnHeader.trimmed().isEmpty()) continue;
                const QString h = m.excelColumnHeader.trimmed();
                if (seenHeaders.contains(h.toLower())) continue;
                seenHeaders.insert(h.toLower());
                headers.append(h);
                activeMaps.append(m);
            }

            struct SampleEmp {
                QString code, name, div, email, birth;
                double attendance{22.0};
                QHash<QString, double> amounts;
                double gross{0.0};
                double takeHome{0.0};
            };
            QVector<SampleEmp> samples;

            modules::salary::SalaryRepository salRepo;
            const auto existingBatches = salRepo.listBatchesPaged(corpId, branchId, 1, 0).items;
            if (!existingBatches.isEmpty()) {
                const auto existingItems = salRepo.listBatchItemsPaged(existingBatches.first().id, 3, 0).items;
                for (const auto& itSummary : existingItems) {
                    modules::salary::InvoiceSalaryItemRecord fullIt;
                    if (!salRepo.getItemWithChildren(itSummary.id, fullIt)) continue;
                    SampleEmp e;
                    e.code = fullIt.employeeCode;
                    e.name = fullIt.employeeName;
                    e.div = fullIt.divisionName;
                    e.email = fullIt.employeeEmail;
                    e.birth = fullIt.birthDate;
                    e.attendance = fullIt.attendanceDays;
                    e.gross = fullIt.grossTotal;
                    e.takeHome = fullIt.takeHomePay;
                    for (const auto& c : fullIt.components) e.amounts.insert(c.componentCode.toUpper(), c.amount);
                    for (const auto& t : fullIt.taxes) e.amounts.insert(t.taxCode.toUpper(), t.taxAmount);
                    samples.append(e);
                }
            }

            if (samples.size() < 3) {
                const auto accs = modules::auth::AuthRepository().listAccountsPaged(corpId, branchId, 3, 0).items;
                QStringList divIds;
                for (const auto& a : accs) divIds.append(a.divisionId);
                const auto divNames = modules::common::LookupRepository().resolveDivisionNames(divIds);
                for (const auto& a : accs) {
                    if (samples.size() >= 3) break;
                    bool already = false;
                    for (const auto& s : samples) {
                        if (s.code == a.employeeCode) already = true;
                    }
                    if (already) continue;
                    SampleEmp e;
                    e.code = a.employeeCode;
                    e.name = a.fullName;
                    e.div = divNames.value(a.divisionId, u"IT"_s);
                    e.email = a.email;
                    e.birth = a.birthDate;
                    e.amounts = {{u"GP"_s, 5000000}, {u"JABATAN"_s, 500000}, {u"KEHADIRAN"_s, 250000},
                                 {u"MAKAN_TRANS"_s, 500000}, {u"PPH21"_s, 150000}};
                    e.gross = 6250000;
                    e.takeHome = 6100000;
                    samples.append(e);
                }
            }

            const QVector<SampleEmp> fallbackSamples = {
                {u"HGS-001"_s, u"Adi Pratama Wijaya"_s, u"IT"_s, u"hgs_001@hgs.co.id"_s, u"1988-01-01"_s, 22.0,
                 {{u"GP"_s, 5000000}, {u"JABATAN"_s, 500000}, {u"KEHADIRAN"_s, 250000}, {u"MAKAN_TRANS"_s, 500000}, {u"PPH21"_s, 150000}},
                 6250000, 6100000},
                {u"HGS-002"_s, u"Budi Santoso"_s, u"Finance"_s, u"hgs_002@hgs.co.id"_s, u"1989-02-04"_s, 22.0,
                 {{u"GP"_s, 4500000}, {u"JABATAN"_s, 400000}, {u"KEHADIRAN"_s, 250000}, {u"MAKAN_TRANS"_s, 500000}, {u"PPH21"_s, 125000}},
                 5650000, 5525000},
                {u"HGS-003"_s, u"Citra Dewi Lestari"_s, u"HRD"_s, u"hgs_003@hgs.co.id"_s, u"1990-03-07"_s, 22.0,
                 {{u"GP"_s, 4800000}, {u"JABATAN"_s, 450000}, {u"KEHADIRAN"_s, 250000}, {u"MAKAN_TRANS"_s, 500000}, {u"PPH21"_s, 135000}},
                 6000000, 5865000},
            };
            for (const auto& fs : fallbackSamples) {
                if (samples.size() >= 3) break;
                samples.append(fs);
            }

            QVector<QStringList> sampleRows;
            if (!headers.isEmpty()) {
                for (int r = 0; r < samples.size(); ++r) {
                    const auto& emp = samples[r];
                    QStringList row;
                    for (const auto& m : activeMaps) {
                        if (m.targetKey == u"row_no"_s) row.append(QString::number(r + 1));
                        else if (m.targetKey == u"employee_code"_s) row.append(emp.code);
                        else if (m.targetKey == u"employee_name"_s) row.append(emp.name);
                        else if (m.targetKey == u"division_name"_s) row.append(emp.div);
                        else if (m.targetKey == u"employee_email"_s) row.append(emp.email);
                        else if (m.targetKey == u"birth_date"_s) row.append(emp.birth);
                        else if (m.targetKey == u"attendance_days"_s) row.append(QString::number(emp.attendance, 'f', 0));
                        else if (m.targetKey == u"gross_total"_s) row.append(QString::number(emp.gross, 'f', 0));
                        else if (m.targetKey == u"take_home_pay"_s) row.append(QString::number(emp.takeHome, 'f', 0));
                        else row.append(QString::number(emp.amounts.value(m.targetKey.toUpper(), 0.0), 'f', 0));
                    }
                    sampleRows.append(row);
                }
            } else {
                headers = {u"No"_s,       u"ID"_s,        u"Nama"_s,         u"Divisi"_s,
                           u"Email"_s,    u"Tgl Lahir"_s, u"GP"_s,           u"Jabatan"_s,
                           u"Kendaraan"_s, u"Lain2"_s,    u"Uang lembur"_s,  u"Tunjangan Kehadiran"_s,
                           u"THR"_s,      u"Bonus"_s,     u"Hadir"_s,        u"Mkn/Trans"_s,
                           u"Total"_s,    u"Denda"_s,     u"BPJSTK"_s,       u"BPJS Kesehatan"_s,
                           u"PPH 21"_s,   u"PPN"_s,       u"Take Home"_s};
                for (int r = 0; r < samples.size(); ++r) {
                    const auto& emp = samples[r];
                    sampleRows.append({
                        QString::number(r + 1), emp.code, emp.name, emp.div, emp.email, emp.birth,
                        QString::number(emp.amounts.value(u"GP"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"JABATAN"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"KENDARAAN"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"LAIN2"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"LEMBUR"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"KEHADIRAN"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"THR"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"BONUS"_s, 0.0), 'f', 0),
                        QString::number(emp.attendance, 'f', 0),
                        QString::number(emp.amounts.value(u"MAKAN_TRANS"_s, 0.0), 'f', 0),
                        QString::number(emp.gross, 'f', 0),
                        QString::number(emp.amounts.value(u"DENDA"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"BPJSTK"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"BPJS_KES"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"PPH21"_s, 0.0), 'f', 0),
                        QString::number(emp.amounts.value(u"PPN"_s, 0.0), 'f', 0),
                        QString::number(emp.takeHome, 'f', 0),
                    });
                }
            }

            QString err;
            if (!modules::salary::SalaryXlsxCodec::writeTemplateXlsx(outPath, headers, sampleRows, &err)) {
                return err.isEmpty() ? u"Gagal menyimpan file Excel."_s : err;
            }
            return QString();
        },
        [this, outPath](const QString& err) {
            if (!err.isEmpty()) {
                FramelessModalDialog::notice(u"Gagal Menyimpan Excel"_s, err, mode_, this);
                return;
            }
            FramelessModalDialog::notice(u"Berhasil"_s, u"Template format upload Excel (.xlsx) disimpan ke:\n%1"_s.arg(outPath),
                                         mode_, this);
        });
}

void SalaryBatchListPanel::openManualBatchFormTab(const modules::salary::InvoiceSalaryRecord* existing) {
    QString targetCorpId = existing ? existing->corporationId : corpId_;
    QString targetBranchId = existing ? existing->branchId : branchId_;
    if (!existing && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) {
        return;
    }

    const QString tabKey =
        existing ? u"form:salary_batch:%1"_s.arg(existing->id) : u"form:salary_batch:new"_s;
    const QString title =
        existing ? u"Edit Batch: %1"_s.arg(existing->batchNumber) : u"Tambah Batch Gaji Manual"_s;
    const QString subtitle =
        existing ? u"Ubah metadata group / batch gaji bulanan"_s : u"Buat group / batch gaji baru untuk pengisian slip manual"_s;

    auto* host = new QWidget(this);
    auto ui = createFormTabScaffold(host, title, subtitle, existing ? u"Simpan Perubahan"_s : u"Buat Batch Gaji"_s);

    const QDate today = QDate::currentDate();
    const int initMonth = existing && existing->periodMonth >= 1 && existing->periodMonth <= 12
                              ? existing->periodMonth
                              : today.month();
    const int initYear = existing && existing->periodYear > 0 ? existing->periodYear : today.year();

    auto* batchNoEdit = new QLineEdit(host);
    batchNoEdit->setPlaceholderText(u"Nomor batch gaji"_s);
    batchNoEdit->setText(existing ? existing->batchNumber
                                  : u"SAL/%1/%2/001"_s.arg(initYear).arg(initMonth, 2, 10, QLatin1Char('0')));

    static const QStringList kMonths{u"Januari"_s,   u"Februari"_s, u"Maret"_s,    u"April"_s,
                                       u"Mei"_s,       u"Juni"_s,     u"Juli"_s,     u"Agustus"_s,
                                       u"September"_s, u"Oktober"_s,  u"November"_s, u"Desember"_s};
    auto* monthSuggest = new RelationSuggestInput(u"Ketik nama bulan"_s, host);
    QVector<SuggestOption> monthOpts;
    monthOpts.reserve(12);
    for (int i = 0; i < kMonths.size(); ++i) {
        monthOpts.append({QString::number(i + 1), kMonths[i], i + 1});
    }
    monthSuggest->setOptions(monthOpts);
    monthSuggest->setSelectedId(QString::number(initMonth));

    auto* yearSpin = new QSpinBox(host);
    yearSpin->setRange(2000, 2100);
    yearSpin->setValue(initYear);

    auto* sourceEdit = new QLineEdit(host);
    sourceEdit->setPlaceholderText(u"Sumber data (opsional)"_s);
    sourceEdit->setText(existing ? existing->sourceFilename : u"INPUT_MANUAL"_s);

    ui.grid->addWidget(makeFieldBlock(u"No. Batch"_s, batchNoEdit, host, true), 0, 0);
    ui.grid->addWidget(makeFieldBlock(u"Periode Bulan"_s, monthSuggest, host, true), 0, 1);
    ui.grid->addWidget(makeFieldBlock(u"Periode Tahun"_s, yearSpin, host, true), 1, 0);
    ui.grid->addWidget(makeFieldBlock(u"Sumber / Keterangan"_s, sourceEdit, host), 1, 1);

    const modules::salary::InvoiceSalaryRecord baseRec = existing ? *existing : modules::salary::InvoiceSalaryRecord{};
    const bool isNew = !existing;
    connect(ui.submitButton, &QPushButton::clicked, host,
            [this, host, tabKey, targetCorpId, targetBranchId, baseRec, isNew, batchNoEdit, monthSuggest, yearSpin,
             sourceEdit]() {
                const QString batchNo = batchNoEdit->text().trimmed();
                const int month = monthSuggest->selectedId().toInt();
                const int year = yearSpin->value();
                if (batchNo.isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Nomor batch wajib diisi."_s, mode_, host);
                    return;
                }
                if (month < 1 || month > 12) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Pilih bulan periode dari daftar."_s, mode_, host);
                    return;
                }

                modules::salary::InvoiceSalaryRecord rec = baseRec;
                rec.corporationId = targetCorpId;
                rec.branchId = targetBranchId;
                rec.batchNumber = batchNo;
                rec.periodMonth = month;
                rec.periodYear = year;
                rec.periodLabel = u"%1 %2"_s.arg(kMonths[month - 1]).arg(year);
                rec.sourceFilename = sourceEdit->text().trimmed().isEmpty() ? u"INPUT_MANUAL"_s : sourceEdit->text().trimmed();
                if (isNew) {
                    rec.createdBy = accountId_;
                }

                core::AsyncTaskRunner::run(
                    host,
                    [rec]() mutable -> std::pair<database::DbResult, modules::salary::InvoiceSalaryRecord> {
                        auto res = modules::salary::SalaryRepository().saveBatchHeader(rec);
                        return std::make_pair(res, rec);
                    },
                    [this, host, tabKey, isNew](const std::pair<database::DbResult, modules::salary::InvoiceSalaryRecord>& out) {
                        if (!out.first.ok) {
                            FramelessModalDialog::notice(u"Gagal Menyimpan"_s, out.first.error, mode_, host);
                            return;
                        }
                        emit closeFormTabRequested(tabKey);
                        refresh();
                        if (isNew) {
                            emit openBatchRequested(out.second.id, out.second.periodLabel);
                        }
                    });
            });

    emit openFormTabRequested(tabKey, title, host);
}

} // namespace salaryreport::views
