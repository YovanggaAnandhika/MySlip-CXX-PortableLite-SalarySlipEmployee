#include "views/components/salary/SalaryBatchListPanel.h"

#include "core/crypto/PasswordHasher.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/salary/SalaryService.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/dialogs/salary/CsvImportPreviewDialog.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QPushButton>
#include <QTableWidget>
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
    auto* blankPdfBtn = createIconActionBtn(MenuIconKind::DownloadPdf, u"Unduh Contoh PDF Slip Gaji Kosong"_s, headerBar);
    auto* refreshBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang Data"_s, headerBar);
    auto* importBtn = createIconActionBtn(MenuIconKind::UploadCsv, u"Import CSV Gaji Bulanan"_s, headerBar, true);

    connect(previewBlankBtn, &QPushButton::clicked, this, &SalaryBatchListPanel::openBlankSlipPreviewRequested);
    connect(blankPdfBtn, &QPushButton::clicked, this, &SalaryBatchListPanel::onDownloadBlankPdf);
    connect(refreshBtn, &QPushButton::clicked, this, &SalaryBatchListPanel::refresh);
    connect(importBtn, &QPushButton::clicked, this, &SalaryBatchListPanel::onImportCsv);

    bar->addWidget(previewBlankBtn);
    bar->addWidget(blankPdfBtn);
    bar->addWidget(refreshBtn);
    bar->addWidget(importBtn);
    root->addWidget(headerBar);

    table_ = createCleanTable({u"No. Batch"_s, u"Perusahaan"_s, u"Cabang"_s, u"Periode Bulan"_s, u"File Sumber"_s,
                               u"Karyawan"_s, u"Total Bruto"_s, u"Total PPN"_s, u"Total Take Home"_s, u"Status"_s},
                              4, this);

    connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row < 0) return;
        const QString batchId = table_->item(row, 0)->data(Qt::UserRole).toString();
        const QString label = table_->item(row, 3)->text();
        if (!batchId.isEmpty()) emit openBatchRequested(batchId, label);
    });

    attachTableContextMenu(
        table_,
        {.onAdd = [this]() { onImportCsv(); },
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
             }});

    pagination_ = new PaginationBar(this);
    connect(pagination_, &PaginationBar::pageChanged, this, [this](int, int) { refresh(); });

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
    table_->setRowCount(0);
    batches_ = modules::salary::SalaryRepository().listBatches(corpId_, branchId_);
    const auto range = computePageRange(pagination_, batches_.size());
    for (int i = range.offset; i < range.end; ++i) {
        const auto& b = batches_[i];
        const int r = table_->rowCount();
        table_->insertRow(r);
        auto* it0 = new QTableWidgetItem(b.batchNumber);
        it0->setData(Qt::UserRole, b.id);
        table_->setItem(r, 0, it0);
        table_->setItem(r, 1, new QTableWidgetItem(b.corporationName));
        table_->setItem(r, 2, new QTableWidgetItem(b.branchName));
        table_->setItem(r, 3, new QTableWidgetItem(b.periodLabel));
        table_->setItem(r, 4, new QTableWidgetItem(b.sourceFilename));
        table_->setItem(r, 5, new QTableWidgetItem(QString::number(b.totalEmployees)));
        table_->setItem(r, 6, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(b.totalGross)));
        table_->setItem(r, 7, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(b.totalPpn)));
        table_->setItem(r, 8, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(b.totalTakeHome)));
        table_->setItem(r, 9, new QTableWidgetItem(b.status));
    }
    fitTableColumnsToContent(table_);
}

void SalaryBatchListPanel::onImportCsv() {
    QString targetCorpId;
    QString targetBranchId;
    if (!ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString path = QFileDialog::getOpenFileName(this, u"Pilih File CSV Gaji Karyawan"_s, QString(),
                                                      u"CSV Files (*.csv *.txt);;All Files (*)"_s);
    if (path.isEmpty()) return;

    CsvImportPreviewDialog dlg(targetCorpId, targetBranchId, path, mode_, this);
    if (dlg.exec() != QDialog::Accepted) return;

    auto items = dlg.parsedItems();
    if (items.isEmpty()) {
        FramelessModalDialog::notice(u"Import Gagal"_s, u"Tidak ada data karyawan untuk disimpan."_s, mode_, this);
        return;
    }

    modules::salary::InvoiceSalaryRecord batch;
    batch.corporationId = targetCorpId;
    batch.branchId = targetBranchId;
    batch.periodMonth = dlg.selectedMonth();
    batch.periodYear = dlg.selectedYear();
    batch.periodLabel =
        u"%1 %2"_s.arg(modules::salary::SalaryService::monthNameId(batch.periodMonth)).arg(batch.periodYear);
    batch.batchNumber = u"SAL/%1/%2/%3"_s.arg(batch.periodYear)
                            .arg(batch.periodMonth, 2, 10, QChar('0'))
                            .arg(core::PasswordHasher::generateUuid().left(4).toUpper());
    batch.sourceFilename = dlg.sourceFilename();
    batch.createdBy = accountId_;
    batch.status = u"DRAFT"_s;

    const auto res = modules::salary::SalaryRepository().createBatchWithItems(batch, items);
    if (!res.ok) {
        FramelessModalDialog::notice(u"Gagal Menyimpan"_s, res.error, mode_, this);
        return;
    }
    refresh();
    emit openBatchRequested(batch.id, batch.periodLabel);
}

void SalaryBatchListPanel::onDownloadBlankPdf() {
    QString outPath = QFileDialog::getSaveFileName(this, u"Simpan Contoh PDF Kosong"_s,
                                                   defaultSaveFilePath(u"Contoh_Slip_Gaji_Kosong.pdf"_s),
                                                   u"PDF (*.pdf)"_s);
    if (outPath.isEmpty()) return;
    if (!outPath.endsWith(u".pdf"_s, Qt::CaseInsensitive)) outPath += u".pdf"_s;

    QString err;
    if (!modules::salary::PdfSlipGenerator::generateBlankTemplatePdf(outPath, corpName_, branchName_, &err)) {
        FramelessModalDialog::notice(u"Gagal Membuat PDF"_s, err, mode_, this);
        return;
    }
    FramelessModalDialog::notice(u"Berhasil"_s, u"Contoh PDF kosong berhasil disimpan ke:\n%1"_s.arg(outPath), mode_,
                                 this);
}

} // namespace salaryreport::views
