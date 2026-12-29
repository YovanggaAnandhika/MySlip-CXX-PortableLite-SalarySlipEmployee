#include "views/dialogs/salary/CsvImportPreviewDialog.h"

#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryCsvParser.h"
#include "modules/salary/SalaryService.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"

#include <QComboBox>
#include <QDate>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views {

CsvImportPreviewDialog::CsvImportPreviewDialog(const QString& corpId, const QString& branchId,
                                               const QString& csvFilePath, ThemeMode mode, QWidget* parent)
    : FramelessModalDialog(u"Preview Import Excel Gaji Bulanan"_s, mode, parent),
      corpId_(corpId),
      branchId_(branchId),
      csvFilePath_(csvFilePath),
      sourceFilename_(QFileInfo(csvFilePath).fileName()) {
    setMinimumSize(940, 580);

    auto* ctrlRow = new QHBoxLayout();
    monthCombo_ = new QComboBox(bodyWidget());
    for (int m = 1; m <= 12; ++m) {
        monthCombo_->addItem(modules::salary::SalaryService::monthNameId(m), m);
    }
    monthCombo_->setCurrentIndex(QDate::currentDate().month() - 1);

    yearSpin_ = new QSpinBox(bodyWidget());
    yearSpin_->setRange(2000, 2100);
    yearSpin_->setValue(QDate::currentDate().year());

    ppnSpin_ = new QDoubleSpinBox(bodyWidget());
    ppnSpin_->setLocale(QLocale(QLocale::Indonesian, QLocale::Indonesia));
    ppnSpin_->setGroupSeparatorShown(true);
    ppnSpin_->setRange(0.0, 100.0);
    ppnSpin_->setDecimals(2);
    ppnSpin_->setValue(0.0);
    ppnSpin_->setSuffix(u" %"_s);

    auto* reparseBtn = createIconActionBtn(MenuIconKind::Refresh, u"Hitung Ulang CSV"_s, bodyWidget());
    connect(reparseBtn, &QPushButton::clicked, this, &CsvImportPreviewDialog::reloadPreview);

    ctrlRow->addWidget(makeFieldBlock(u"Bulan Periode"_s, monthCombo_, bodyWidget(), true));
    ctrlRow->addWidget(makeFieldBlock(u"Tahun"_s, yearSpin_, bodyWidget(), true));
    ctrlRow->addWidget(makeFieldBlock(u"PPN %"_s, ppnSpin_, bodyWidget()));
    ctrlRow->addWidget(reparseBtn, 0, Qt::AlignBottom);
    ctrlRow->addStretch(1);
    bodyLayout()->addLayout(ctrlRow);

    summaryLbl_ = new QLabel(bodyWidget());
    summaryLbl_->setWordWrap(true);
    bodyLayout()->addWidget(summaryLbl_);

    table_ = createCleanTable({u"No"_s, u"ID"_s, u"Nama"_s, u"Divisi"_s, u"Email"_s,
                               u"Tgl Lahir"_s, u"Total Bruto"_s, u"Potongan & Pajak"_s, u"Take Home"_s},
                              2, bodyWidget());
    pagination_ = new PaginationBar(bodyWidget());
    connect(pagination_, &PaginationBar::pageChanged, this, [this](int, int) { renderCurrentPage(); });
    bodyLayout()->addWidget(table_, 1);
    bodyLayout()->addWidget(pagination_);

    auto* cancelBtn = addFooterButton(u"Batal"_s);
    auto* saveBtn = addFooterButton(u"Simpan Batch Gaji"_s, true);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveBtn, &QPushButton::clicked, this, &QDialog::accept);

    reloadPreview();
}

void CsvImportPreviewDialog::reloadPreview() {
    const auto res = modules::salary::SalaryCsvParser::parseFile(csvFilePath_, corpId_, branchId_, u"Default"_s,
                                                                 ppnSpin_->value());
    table_->setRowCount(0);
    items_.clear();
    if (!res.ok) {
        if (pagination_) pagination_->setTotalItems(0);
        summaryLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
        summaryLbl_->setText(res.error);
        return;
    }

    items_ = res.items;
    renderCurrentPage();
}

void CsvImportPreviewDialog::renderCurrentPage() {
    table_->setRowCount(0);
    double totalThp = 0.0;
    for (const auto& it : items_) totalThp += it.takeHomePay;

    const auto range = computePageRange(pagination_, items_.size());
    for (int i = range.offset; i < range.end; ++i) {
        const auto& it = items_[i];
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(QString::number(it.rowNo)));
        table_->setItem(r, 1, new QTableWidgetItem(it.employeeCode));
        table_->setItem(r, 2, new QTableWidgetItem(it.employeeName));
        table_->setItem(r, 3, new QTableWidgetItem(it.divisionName));
        table_->setItem(r, 4, new QTableWidgetItem(it.employeeEmail));
        table_->setItem(r, 5, new QTableWidgetItem(it.birthDate));
        table_->setItem(r, 6, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(it.grossTotal)));
        table_->setItem(r, 7, new QTableWidgetItem(
                                  modules::salary::PdfSlipGenerator::formatCurrencyId(it.deductionTotal + it.taxTotal)));
        table_->setItem(r, 8, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(it.takeHomePay)));
    }
    fitTableColumnsToContent(table_);

    summaryLbl_->setStyleSheet(u"color: #22C55E; font-weight: 600;"_s);
    summaryLbl_->setText(u"File: %1  ·  %2 karyawan diparsing  ·  Total Take Home: %3"_s
                             .arg(sourceFilename_)
                             .arg(items_.size())
                             .arg(modules::salary::PdfSlipGenerator::formatCurrencyId(totalThp)));
}

int CsvImportPreviewDialog::selectedMonth() const {
    return monthCombo_->currentData().toInt();
}

int CsvImportPreviewDialog::selectedYear() const {
    return yearSpin_->value();
}

} // namespace salaryreport::views
