#include "views/components/salary/SalaryExcelImportTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "core/crypto/PasswordHasher.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryCsvParser.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/salary/SalaryService.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QDate>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMimeData>
#include <QMouseEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views {

namespace {
class ExcelDropZone final : public QFrame {
public:
    explicit ExcelDropZone(ThemeMode mode, std::function<void()> onClick,
                           std::function<void(const QString&)> onFileDropped, QWidget* parent = nullptr)
        : QFrame(parent), onClick_(std::move(onClick)), onFileDropped_(std::move(onFileDropped)) {
        setAcceptDrops(true);
        setCursor(Qt::PointingHandCursor);
        const auto c = SalaryTheme::colors(mode);
        idleStyle_ = u"QFrame#ExcelDropZone { background-color: %1; border: 2px dashed %2; border-radius: 12px; } "
                     u"QFrame#ExcelDropZone:hover { border-color: %3; background-color: %4; }"_s.arg(
                         c.surface.name(), c.border.name(), c.accent.name(), c.surfaceHover.name());
        activeStyle_ = u"QFrame#ExcelDropZone { background-color: %1; border: 2px dashed %2; border-radius: 12px; }"_s
                           .arg(c.selectionBg.name(), c.accent.name());
        setObjectName(u"ExcelDropZone"_s);
        setStyleSheet(idleStyle_);
    }

protected:
    void dragEnterEvent(QDragEnterEvent* event) override {
        if (extractExcelPath(event->mimeData()).isEmpty()) {
            event->ignore();
            return;
        }
        setStyleSheet(activeStyle_);
        event->acceptProposedAction();
    }

    void dragLeaveEvent(QDragLeaveEvent*) override { setStyleSheet(idleStyle_); }

    void dropEvent(QDropEvent* event) override {
        setStyleSheet(idleStyle_);
        const QString path = extractExcelPath(event->mimeData());
        if (path.isEmpty()) {
            event->ignore();
            return;
        }
        event->acceptProposedAction();
        if (onFileDropped_) onFileDropped_(path);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && onClick_) {
            onClick_();
            return;
        }
        QFrame::mousePressEvent(event);
    }

private:
    static QString extractExcelPath(const QMimeData* mime) {
        if (!mime || !mime->hasUrls()) return {};
        for (const QUrl& url : mime->urls()) {
            if (!url.isLocalFile()) continue;
            const QString p = url.toLocalFile();
            if (p.endsWith(u".xlsx"_s, Qt::CaseInsensitive) || p.endsWith(u".xls"_s, Qt::CaseInsensitive)) {
                return p;
            }
        }
        return {};
    }

    std::function<void()> onClick_;
    std::function<void(const QString&)> onFileDropped_;
    QString idleStyle_;
    QString activeStyle_;
};
} // namespace

SalaryExcelImportTab::SalaryExcelImportTab(const QString& corpId, const QString& branchId, const QString& accountId,
                                           ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), accountId_(accountId), mode_(mode) {
    const auto colors = SalaryTheme::colors(mode_);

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
        createPanelTitleBlock(u"Import Gaji Excel"_s,
                              u"Tarik & lepas file Excel (.xlsx / .xls) untuk memproses data gaji karyawan"_s,
                              headerBar),
        1);

    changeFileBtn_ = createIconActionBtn(MenuIconKind::UploadCsv, u"Pilih File Excel Lain"_s, headerBar);
    changeFileBtn_->setVisible(false);
    connect(changeFileBtn_, &QPushButton::clicked, this, &SalaryExcelImportTab::openFilePicker);

    saveBtn_ = new QPushButton(u"SIMPAN BATCH GAJI"_s, headerBar);
    saveBtn_->setObjectName(u"PrimaryBtn"_s);
    saveBtn_->setCursor(Qt::PointingHandCursor);
    saveBtn_->setFixedHeight(34);
    saveBtn_->setVisible(false);
    connect(saveBtn_, &QPushButton::clicked, this, &SalaryExcelImportTab::onSaveBatch);

    bar->addWidget(changeFileBtn_);
    bar->addWidget(saveBtn_);
    root->addWidget(headerBar);

    stageStack_ = new QStackedWidget(this);
    root->addWidget(stageStack_, 1);

    // Page 0: Drag & Drop Upload Zone + Horizontal Progress
    auto* dropPage = new QWidget(stageStack_);
    auto* dropOuter = new QVBoxLayout(dropPage);
    dropOuter->setContentsMargins(32, 32, 32, 32);
    dropOuter->addStretch(1);

    auto* zone = new ExcelDropZone(
        mode_, [this]() { openFilePicker(); }, [this](const QString& p) { startParsingFile(p); }, dropPage);
    dropZone_ = zone;
    zone->setFixedSize(560, 270);

    auto* zLay = new QVBoxLayout(zone);
    zLay->setContentsMargins(32, 28, 32, 28);
    zLay->setSpacing(12);
    zLay->setAlignment(Qt::AlignCenter);

    auto* iconLbl = new QLabel(zone);
    iconLbl->setPixmap(makeMenuIcon(MenuIconKind::UploadCsv, colors.accent).pixmap(40, 40));
    iconLbl->setAlignment(Qt::AlignCenter);

    auto* titleLbl = new QLabel(u"Tarik & lepas file Excel (.xlsx / .xls) di sini"_s, zone);
    titleLbl->setStyleSheet(u"font-size: 15px; font-weight: 700;"_s);
    titleLbl->setAlignment(Qt::AlignCenter);

    auto* hintLbl = new QLabel(u"atau klik area ini untuk memilih file dari komputer"_s, zone);
    hintLbl->setObjectName(u"MutedLbl"_s);
    hintLbl->setAlignment(Qt::AlignCenter);

    progressBar_ = new QProgressBar(zone);
    progressBar_->setFixedWidth(360);
    progressBar_->setFixedHeight(8);
    progressBar_->setTextVisible(false);
    progressBar_->setRange(0, 100);
    progressBar_->setValue(0);
    progressBar_->setVisible(false);
    progressBar_->setStyleSheet(
        u"QProgressBar { background-color: %1; border: none; border-radius: 4px; } "
        u"QProgressBar::chunk { background-color: %2; border-radius: 4px; }"_s.arg(
            colors.border.name(), colors.accent.name()));

    dropStatusLbl_ = new QLabel(zone);
    dropStatusLbl_->setObjectName(u"MutedLbl"_s);
    dropStatusLbl_->setWordWrap(true);
    dropStatusLbl_->setAlignment(Qt::AlignCenter);
    dropStatusLbl_->setVisible(false);

    zLay->addWidget(iconLbl);
    zLay->addWidget(titleLbl);
    zLay->addWidget(hintLbl);
    zLay->addSpacing(6);
    zLay->addWidget(progressBar_, 0, Qt::AlignCenter);
    zLay->addWidget(dropStatusLbl_);

    dropOuter->addWidget(zone, 0, Qt::AlignCenter);
    dropOuter->addStretch(1);
    stageStack_->addWidget(dropPage);

    // Page 1: Full Table Preview (shown only after parse succeeds)
    auto* previewPage = new QWidget(stageStack_);
    auto* prevLay = new QVBoxLayout(previewPage);
    prevLay->setContentsMargins(0, 0, 0, 0);
    prevLay->setSpacing(0);

    auto* ctrlBar = new QWidget(previewPage);
    auto* ctrlLay = new QVBoxLayout(ctrlBar);
    ctrlLay->setContentsMargins(20, 12, 20, 10);
    ctrlLay->setSpacing(8);

    auto* ctrlRow = new QHBoxLayout();
    ctrlRow->setSpacing(12);

    monthSuggest_ = new RelationSuggestInput(u"Ketik atau pilih bulan..."_s, ctrlBar);
    monthSuggest_->setMinimumWidth(180);
    QVector<SuggestOption> monthOpts;
    for (int m = 1; m <= 12; ++m) {
        monthOpts.append({QString::number(m), modules::salary::SalaryService::monthNameId(m),
                          u"%1"_s.arg(m, 2, 10, QChar('0'))});
    }
    monthSuggest_->setOptions(monthOpts);
    monthSuggest_->setSelectedId(QString::number(QDate::currentDate().month()));

    yearSpin_ = new QSpinBox(ctrlBar);
    yearSpin_->setButtonSymbols(QAbstractSpinBox::NoButtons);
    yearSpin_->setFixedWidth(96);
    yearSpin_->setRange(2000, 2100);
    yearSpin_->setValue(QDate::currentDate().year());

    ppnSpin_ = new QDoubleSpinBox(ctrlBar);
    ppnSpin_->setButtonSymbols(QAbstractSpinBox::NoButtons);
    ppnSpin_->setFixedWidth(116);
    ppnSpin_->setLocale(QLocale(QLocale::Indonesian, QLocale::Indonesia));
    ppnSpin_->setGroupSeparatorShown(true);
    ppnSpin_->setRange(0.0, 100.0);
    ppnSpin_->setDecimals(2);
    ppnSpin_->setValue(0.0);
    ppnSpin_->setSuffix(u" %"_s);

    auto* reparseBtn = createIconActionBtn(MenuIconKind::Refresh, u"Hitung Ulang PPN"_s, ctrlBar);
    connect(reparseBtn, &QPushButton::clicked, this, [this]() {
        if (!filePath_.isEmpty()) startParsingFile(filePath_);
    });

    ctrlRow->addWidget(makeFieldBlock(u"Bulan Periode"_s, monthSuggest_, ctrlBar, true));
    ctrlRow->addWidget(makeFieldBlock(u"Tahun"_s, yearSpin_, ctrlBar, true));
    ctrlRow->addWidget(makeFieldBlock(u"PPN %"_s, ppnSpin_, ctrlBar));
    ctrlRow->addWidget(reparseBtn, 0, Qt::AlignBottom);
    ctrlRow->addStretch(1);

    summaryLbl_ = new QLabel(ctrlBar);
    summaryLbl_->setWordWrap(true);
    ctrlLay->addLayout(ctrlRow);
    ctrlLay->addWidget(summaryLbl_);

    table_ = createCleanTable({u"No"_s, u"ID"_s, u"Nama"_s, u"Divisi"_s, u"Email"_s, u"Tgl Lahir"_s,
                               u"Total Bruto"_s, u"Potongan & Pajak"_s, u"Take Home"_s},
                              2, previewPage);
    pagination_ = new PaginationBar(previewPage);
    connect(pagination_, &PaginationBar::pageChanged, this, [this](int, int) { renderPreviewPage(); });

    prevLay->addWidget(ctrlBar);
    prevLay->addWidget(table_, 1);
    prevLay->addWidget(pagination_);
    stageStack_->addWidget(previewPage);
}

void SalaryExcelImportTab::openFilePicker() {
    const QString initDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    const QString path = QFileDialog::getOpenFileName(
        this, u"Pilih File Excel Gaji Karyawan"_s, initDir, u"All Files (*);;Excel Files (*.xlsx *.xls)"_s);
    if (path.isEmpty()) return;
    if (!path.endsWith(u".xlsx"_s, Qt::CaseInsensitive) && !path.endsWith(u".xls"_s, Qt::CaseInsensitive)) {
        dropStatusLbl_->setText(u"Format tidak didukung. Pilih file .xlsx atau .xls."_s);
        dropStatusLbl_->setStyleSheet(u"color: %1; font-weight: 600;"_s.arg(SalaryTheme::colors(mode_).danger.name()));
        dropStatusLbl_->setVisible(true);
        return;
    }
    startParsingFile(path);
}

void SalaryExcelImportTab::startParsingFile(const QString& filePath) {
    filePath_ = filePath;
    const QString fname = QFileInfo(filePath).fileName();
    const double ppnRate = ppnSpin_ ? ppnSpin_->value() : 0.0;

    stageStack_->setCurrentIndex(0);
    changeFileBtn_->setVisible(false);
    saveBtn_->setVisible(false);

    progressBar_->setRange(0, 0);
    progressBar_->setVisible(true);
    dropStatusLbl_->setStyleSheet(QString());
    dropStatusLbl_->setText(u"Memproses %1..."_s.arg(fname));
    dropStatusLbl_->setVisible(true);

    core::AsyncTaskRunner::runLatest(
        this, parseGen_,
        [filePath, corpId = corpId_, branchId = branchId_, ppnRate]() {
            return modules::salary::SalaryCsvParser::parseFile(filePath, corpId, branchId, u"Default"_s, ppnRate);
        },
        [this, fname](const modules::salary::CsvParseResult& res) {
            parseResult_ = res;
            if (!res.ok || res.items.isEmpty()) {
                progressBar_->setRange(0, 100);
                progressBar_->setValue(0);
                progressBar_->setVisible(false);
                dropStatusLbl_->setStyleSheet(
                    u"color: %1; font-weight: 600;"_s.arg(SalaryTheme::colors(mode_).danger.name()));
                dropStatusLbl_->setText(res.error.isEmpty() ? u"Tidak ada baris karyawan valid."_s : res.error);
                dropStatusLbl_->setVisible(true);
                return;
            }

            progressBar_->setRange(0, 100);
            progressBar_->setValue(100);

            double totalThp = 0.0;
            for (const auto& it : res.items) totalThp += it.takeHomePay;
            summaryLbl_->setStyleSheet(
                u"color: %1; font-weight: 600;"_s.arg(SalaryTheme::colors(mode_).success.name()));
            summaryLbl_->setText(
                u"File: %1  ·  %2 karyawan diparsing  ·  Total Take Home: %3"_s
                    .arg(fname)
                    .arg(res.items.size())
                    .arg(modules::salary::PdfSlipGenerator::formatCurrencyId(totalThp)));

            renderPreviewPage();
            stageStack_->setCurrentIndex(1);
            changeFileBtn_->setVisible(true);
            saveBtn_->setVisible(true);
        });
}

void SalaryExcelImportTab::renderPreviewPage() {
    table_->setRowCount(0);
    const auto range = computePageRange(pagination_, parseResult_.items.size());
    for (int i = range.offset; i < range.end; ++i) {
        const auto& it = parseResult_.items[i];
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(QString::number(it.rowNo)));
        table_->setItem(r, 1, new QTableWidgetItem(it.employeeCode));
        table_->setItem(r, 2, new QTableWidgetItem(it.employeeName));
        table_->setItem(r, 3, new QTableWidgetItem(it.divisionName));
        table_->setItem(r, 4, new QTableWidgetItem(it.employeeEmail));
        table_->setItem(r, 5, new QTableWidgetItem(it.birthDate));
        table_->setItem(r, 6, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(it.grossTotal)));
        table_->setItem(
            r, 7, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(it.deductionTotal + it.taxTotal)));
        table_->setItem(r, 8, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(it.takeHomePay)));
    }
    fitTableColumnsToContent(table_);
}

void SalaryExcelImportTab::onSaveBatch() {
    if (parseResult_.items.isEmpty()) return;

    const int selectedMonth = monthSuggest_->selectedId().toInt();
    if (selectedMonth < 1 || selectedMonth > 12) {
        FramelessModalDialog::notice(u"Validasi"_s, u"Pilih bulan periode yang valid."_s, mode_, this);
        return;
    }

    modules::salary::InvoiceSalaryRecord batch;
    batch.corporationId = corpId_;
    batch.branchId = branchId_;
    batch.periodMonth = selectedMonth;
    batch.periodYear = yearSpin_->value();
    batch.periodLabel =
        u"%1 %2"_s.arg(modules::salary::SalaryService::monthNameId(batch.periodMonth)).arg(batch.periodYear);
    batch.batchNumber = u"SAL/%1/%2/%3"_s.arg(batch.periodYear)
                            .arg(batch.periodMonth, 2, 10, QChar('0'))
                            .arg(core::PasswordHasher::generateUuid().left(4).toUpper());
    batch.sourceFilename = QFileInfo(filePath_).fileName();
    batch.createdBy = accountId_;
    batch.status = u"DRAFT"_s;

    saveBtn_->setEnabled(false);
    auto items = parseResult_.items;
    core::AsyncTaskRunner::run(
        this,
        [batch, items]() mutable -> QPair<database::DbResult, modules::salary::InvoiceSalaryRecord> {
            const auto res = modules::salary::SalaryRepository().createBatchWithItems(batch, items);
            return {res, batch};
        },
        [this](const QPair<database::DbResult, modules::salary::InvoiceSalaryRecord>& out) {
            saveBtn_->setEnabled(true);
            if (!out.first.ok) {
                FramelessModalDialog::notice(u"Gagal Menyimpan"_s, out.first.error, mode_, this);
                return;
            }
            emit batchSaved(out.second.id, out.second.periodLabel);
            emit closeRequested();
        });
}

} // namespace salaryreport::views
