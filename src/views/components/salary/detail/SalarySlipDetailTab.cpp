#include "views/components/salary/detail/SalarySlipDetailTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/common/LookupRepository.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/smtp/SmtpConfigRepository.h"
#include "modules/smtp/SmtpService.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/dialogs/salary/SendEmailConfirmDialog.h"

#include <QAbstractItemView>
#include <QClipboard>
#include <QComboBox>
#include <QDate>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWheelEvent>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views {

namespace {
QTableWidget* buildSectionTable(const QStringList& headers, const QList<QStringList>& rows, QWidget* parent) {
    auto* t = new QTableWidget(rows.size(), headers.size(), parent);
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setFocusPolicy(Qt::NoFocus);
    t->setShowGrid(true);
    t->setWordWrap(false);
    t->setTextElideMode(Qt::ElideNone);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setMinimumSectionSize(40);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    t->verticalHeader()->setDefaultSectionSize(32);
    t->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    t->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    t->setStyleSheet(
        u"QTableWidget { border: 1px solid rgba(139,148,158,0.22); gridline-color: rgba(139,148,158,0.16); font-size: 12px; }"
        "QHeaderView::section { padding: 6px 10px; font-size: 11px; font-weight: 700; border: none; "
        "border-bottom: 1px solid rgba(139,148,158,0.22); }"_s);

    for (int r = 0; r < rows.size(); ++r) {
        for (int c = 0; c < headers.size(); ++c) {
            const QString val = (c < rows[r].size()) ? rows[r][c] : QString();
            auto* it = new QTableWidgetItem(val.isEmpty() ? u"-"_s : val);
            const bool isMoney = val.startsWith(QLatin1String("Rp")) || val.startsWith(QLatin1String("(Rp"));
            if (c == 0) {
                it->setTextAlignment(Qt::AlignCenter);
            } else {
                it->setTextAlignment((isMoney ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
            }
            if (isMoney) {
                QFont bf = it->font();
                bf.setBold(true);
                it->setFont(bf);
            }
            t->setItem(r, c, it);
        }
    }
    enableTableAutoFit(t, 2);
    const int displayRows = qMax(1, rows.size());
    t->setFixedHeight(32 + displayRows * 32 + 12);
    return t;
}

QColor statusPillColor(const QString& status) {
    if (status == u"SENT"_s) return QColor(u"#16A34A"_s);
    if (status == u"FAILED"_s) return QColor(u"#EF4444"_s);
    return QColor(u"#2563EB"_s);
}

void clearLayoutRecursive(QLayout* layout) {
    if (!layout) return;
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QLayout* childLayout = item->layout()) {
            clearLayoutRecursive(childLayout);
        }
        if (QWidget* w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }
}
} // namespace

SalarySlipDetailTab::SalarySlipDetailTab(const QString& itemId, const QString& corpName, const QString& branchName,
                                         ThemeMode mode, QWidget* parent)
    : SalarySlipDetailTab(itemId, corpName, branchName, mode, false, parent) {}

SalarySlipDetailTab* SalarySlipDetailTab::createBlankTemplatePreview(const QString& corpName, const QString& branchName,
                                                                     ThemeMode mode, QWidget* parent) {
    return new SalarySlipDetailTab(QString(), corpName, branchName, mode, true, parent);
}

SalarySlipDetailTab::SalarySlipDetailTab(const QString& itemId, const QString& corpName, const QString& branchName,
                                         ThemeMode mode, bool isBlankTemplate, QWidget* parent)
    : QWidget(parent),
      itemId_(itemId),
      corpName_(corpName),
      branchName_(branchName),
      mode_(mode),
      isBlankTemplate_(isBlankTemplate) {
    setupUi();
    loadData();
}

void SalarySlipDetailTab::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 1. Top Panel Header Bar (Akuntaris-style)
    auto* headerBar = new QWidget(this);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* hl = new QHBoxLayout(headerBar);
    hl->setContentsMargins(20, 12, 20, 12);
    hl->setSpacing(8);

    auto* titleBox = new QWidget(headerBar);
    auto* tCol = new QVBoxLayout(titleBox);
    tCol->setContentsMargins(0, 0, 0, 0);
    tCol->setSpacing(2);
    headerTitleLbl_ = new QLabel(
        isBlankTemplate_ ? u"Preview Contoh Slip Gaji Kosong"_s : u"Detail & Preview Slip Gaji"_s, titleBox);
    headerTitleLbl_->setStyleSheet(u"font-size: 16px; font-weight: 700;"_s);
    headerSubLbl_ = new QLabel(u"Memuat data slip gaji..."_s, titleBox);
    headerSubLbl_->setObjectName(u"MutedLbl"_s);
    tCol->addWidget(headerTitleLbl_);
    tCol->addWidget(headerSubLbl_);
    hl->addWidget(titleBox, 1);

    if (!isBlankTemplate_) {
        auto* copyBtn = createIconActionBtn(MenuIconKind::Copy, u"Salin Ringkasan Slip"_s, headerBar);
        connect(copyBtn, &QPushButton::clicked, this, &SalarySlipDetailTab::onCopySummary);
        hl->addWidget(copyBtn);
    }

    auto* zoomOutBtn = createIconActionBtn(MenuIconKind::ZoomOut, u"Perkecil Preview PDF"_s, headerBar);
    auto* zoomInBtn = createIconActionBtn(MenuIconKind::ZoomIn, u"Perbesar Preview PDF"_s, headerBar);
    auto* refreshBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang Data & Preview"_s, headerBar);
    auto* pdfBtn = createIconActionBtn(
        MenuIconKind::DownloadPdf,
        isBlankTemplate_ ? u"Unduh Contoh PDF Kosong"_s : u"Unduh Slip PDF"_s, headerBar,
        isBlankTemplate_);

    connect(zoomOutBtn, &QPushButton::clicked, this, [this]() {
        fitToWidth_ = false;
        zoomFactor_ = qMax(0.45, zoomFactor_ - 0.12);
        updatePreviewPixmap();
    });
    connect(zoomInBtn, &QPushButton::clicked, this, [this]() {
        fitToWidth_ = false;
        zoomFactor_ = qMin(2.20, zoomFactor_ + 0.12);
        updatePreviewPixmap();
    });
    connect(refreshBtn, &QPushButton::clicked, this, [this]() {
        fitToWidth_ = true;
        loadData();
    });
    connect(pdfBtn, &QPushButton::clicked, this, &SalarySlipDetailTab::onDownloadPdf);

    hl->addWidget(zoomOutBtn);
    hl->addWidget(zoomInBtn);
    hl->addWidget(refreshBtn);
    hl->addWidget(pdfBtn);

    if (!isBlankTemplate_) {
        auto* sendBtn = createIconActionBtn(MenuIconKind::SendEmail, u"Kirim ke Email Karyawan"_s,
                                            headerBar, true);
        connect(sendBtn, &QPushButton::clicked, this, &SalarySlipDetailTab::onSendEmail);
        hl->addWidget(sendBtn);
    }
    root->addWidget(headerBar);

    // 2. Main Split Body: Left Detail Sheet | Right Live A4 Preview
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setHandleWidth(1);
    splitter->setChildrenCollapsible(false);

    // Left Pane: Edge-to-Edge Akuntaris Document Detail Sheet
    detailScroll_ = new QScrollArea(splitter);
    detailScroll_->setObjectName(u"FormScroll"_s);
    detailScroll_->setWidgetResizable(true);
    detailScroll_->setFrameShape(QFrame::NoFrame);

    detailCanvas_ = new QWidget(detailScroll_);
    detailCanvas_->setObjectName(u"FormBody"_s);
    detailLayout_ = new QVBoxLayout(detailCanvas_);
    detailLayout_->setContentsMargins(24, 18, 24, 24);
    detailLayout_->setSpacing(14);
    detailScroll_->setWidget(detailCanvas_);

    // Right Pane: Live A4 Slip PDF Preview
    auto* previewPane = new QWidget(splitter);
    auto* pvLayout = new QVBoxLayout(previewPane);
    pvLayout->setContentsMargins(0, 0, 0, 0);
    pvLayout->setSpacing(0);

    previewToolbar_ = new QWidget(previewPane);
    previewToolbar_->setAttribute(Qt::WA_StyledBackground, true);
    previewToolbar_->setFixedHeight(38);
    auto* ptRow = new QHBoxLayout(previewToolbar_);
    ptRow->setContentsMargins(16, 0, 16, 0);
    ptRow->setSpacing(10);

    auto* pvTitle = new QLabel(u"Preview Slip PDF"_s, previewToolbar_);
    pvTitle->setStyleSheet(u"font-size: 12px; font-weight: 700; border: none;"_s);
    previewMetaLbl_ = new QLabel(previewToolbar_);
    previewMetaLbl_->setStyleSheet(u"font-size: 11px; font-weight: 600; color: #64748B; border: none;"_s);
    paperSizeCombo_ = new QComboBox(previewToolbar_);
    paperSizeCombo_->addItem(u"A4"_s, static_cast<int>(modules::salary::PdfPaperSize::A4));
    paperSizeCombo_->addItem(u"Letter"_s, static_cast<int>(modules::salary::PdfPaperSize::Letter));
    paperSizeCombo_->addItem(u"F4 / Folio"_s, static_cast<int>(modules::salary::PdfPaperSize::F4));
    paperSizeCombo_->addItem(u"A5"_s, static_cast<int>(modules::salary::PdfPaperSize::A5));
    paperSizeCombo_->setFixedHeight(24);
    paperSizeCombo_->setToolTip(u"Pilih ukuran kertas PDF"_s);
    connect(paperSizeCombo_, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx < 0) return;
        paperSize_ = static_cast<modules::salary::PdfPaperSize>(paperSizeCombo_->currentData().toInt());
        refreshPreviewImage();
    });
    zoomLbl_ = new QLabel(u"Fit"_s, previewToolbar_);
    zoomLbl_->setStyleSheet(u"font-size: 11px; font-weight: 700; color: #64748B; border: none;"_s);
    fitBtn_ = new QPushButton(u"Fit Lebar"_s, previewToolbar_);
    fitBtn_->setCursor(Qt::PointingHandCursor);
    fitBtn_->setFixedHeight(24);
    fitBtn_->setStyleSheet(u"padding: 2px 10px; font-size: 11px; border-radius: 6px;"_s);
    connect(fitBtn_, &QPushButton::clicked, this, [this]() {
        fitToWidth_ = true;
        updatePreviewPixmap();
    });

    ptRow->addWidget(pvTitle);
    ptRow->addWidget(previewMetaLbl_, 1);
    ptRow->addWidget(paperSizeCombo_);
    ptRow->addWidget(zoomLbl_);
    ptRow->addWidget(fitBtn_);
    pvLayout->addWidget(previewToolbar_);

    previewScroll_ = new QScrollArea(previewPane);
    previewScroll_->setWidgetResizable(true);
    previewScroll_->setFrameShape(QFrame::NoFrame);
    previewScroll_->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    previewScroll_->setToolTip(u"Klik & geser untuk navigasi, scroll mouse untuk zoom (Shift+Scroll untuk geser)"_s);
    previewScroll_->viewport()->setCursor(Qt::OpenHandCursor);
    previewScroll_->viewport()->installEventFilter(this);

    auto* deskWrap = new QWidget(previewScroll_);
    deskWrap->setStyleSheet(u"background: transparent; border: none;"_s);
    auto* deskCol = new QVBoxLayout(deskWrap);
    deskCol->setContentsMargins(20, 18, 20, 20);
    deskCol->setAlignment(Qt::AlignHCenter | Qt::AlignTop);

    paperFrame_ = new QFrame(deskWrap);
    auto* paperLay = new QVBoxLayout(paperFrame_);
    paperLay->setContentsMargins(0, 0, 0, 0);
    paperLay->setSpacing(0);
    paperImgLbl_ = new QLabel(paperFrame_);
    paperImgLbl_->setAlignment(Qt::AlignCenter);
    paperLay->addWidget(paperImgLbl_);

    deskCol->addWidget(paperFrame_);
    deskCol->addStretch(1);
    previewScroll_->setWidget(deskWrap);
    pvLayout->addWidget(previewScroll_, 1);

    splitter->addWidget(detailScroll_);
    splitter->addWidget(previewPane);
    splitter->setStretchFactor(0, 11);
    splitter->setStretchFactor(1, 10);
    splitter->setSizes({580, 520});
    root->addWidget(splitter, 1);

    // 3. Bottom Sticky Edge-to-Edge CTA Bar (Akuntaris #PayButton style)
    auto* footerBar = new QHBoxLayout();
    footerBar->setContentsMargins(0, 0, 0, 0);
    footerBar->setSpacing(0);

    bottomDownloadBtn_ = new QPushButton(
        isBlankTemplate_ ? u"UNDUH CONTOH PDF KOSONG"_s : u"UNDUH SLIP PDF"_s, this);
    bottomDownloadBtn_->setObjectName(u"PayButton"_s);
    bottomDownloadBtn_->setCursor(Qt::PointingHandCursor);
    connect(bottomDownloadBtn_, &QPushButton::clicked, this, &SalarySlipDetailTab::onDownloadPdf);
    footerBar->addWidget(bottomDownloadBtn_, 1);

    if (!isBlankTemplate_) {
        bottomEmailBtn_ = new QPushButton(u"KIRIM KE EMAIL KARYAWAN"_s, this);
        bottomEmailBtn_->setCursor(Qt::PointingHandCursor);
        bottomEmailBtn_->setFixedHeight(40);
        connect(bottomEmailBtn_, &QPushButton::clicked, this, &SalarySlipDetailTab::onSendEmail);
        footerBar->addWidget(bottomEmailBtn_, 1);
    }

    root->addLayout(footerBar);
    applyThemeToPreviewPane();
}

void SalarySlipDetailTab::setThemeMode(ThemeMode mode) {
    mode_ = mode;
    applyThemeToPreviewPane();
    rebuildDetailSheet();
}

void SalarySlipDetailTab::applyThemeToPreviewPane() {
    const auto c = SalaryTheme::colors(mode_);
    if (previewToolbar_) {
        previewToolbar_->setStyleSheet(
            u"background-color: %1; border-bottom: 1px solid %2; border-left: 1px solid %2;"_s
                .arg(c.bgSecondary.name(), c.border.name()));
    }
    if (previewScroll_) {
        const QString deskBg = (mode_ == ThemeMode::Dark) ? u"#070B13"_s : u"#E2E8F0"_s;
        previewScroll_->setStyleSheet(
            u"QScrollArea { background-color: %1; border-left: 1px solid %2; }"_s.arg(deskBg, c.border.name()));
    }
    if (paperFrame_) {
        paperFrame_->setStyleSheet(
            u"QFrame { background-color: #FFFFFF; border: 1px solid %1; }"_s.arg(c.border.name()));
    }
    if (bottomEmailBtn_) {
        bottomEmailBtn_->setStyleSheet(
            u"QPushButton { background-color: %1; color: %2; border: none; border-top: 1px solid %3; "
            "border-left: 1px solid %3; border-radius: 0px; min-height: 38px; max-height: 40px; "
            "font-size: 12px; font-weight: 700; letter-spacing: 0.8px; }"
            "QPushButton:hover { background-color: %4; }"_s.arg(c.bgSecondary.name(), c.textPrimary.name(),
                                                                c.border.name(), c.surfaceHover.name()));
    }
}

bool SalarySlipDetailTab::eventFilter(QObject* watched, QEvent* event) {
    if (previewScroll_ && watched == previewScroll_->viewport()) {
        if (event->type() == QEvent::Resize) {
            if (fitToWidth_ && !previewImage_.isNull()) {
                updatePreviewPixmap();
            }
        } else if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                panning_ = true;
                panStartPos_ = me->globalPosition().toPoint();
                panStartH_ = previewScroll_->horizontalScrollBar()->value();
                panStartV_ = previewScroll_->verticalScrollBar()->value();
                previewScroll_->viewport()->setCursor(Qt::ClosedHandCursor);
                me->accept();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove && panning_) {
            auto* me = static_cast<QMouseEvent*>(event);
            const QPoint delta = me->globalPosition().toPoint() - panStartPos_;
            previewScroll_->horizontalScrollBar()->setValue(panStartH_ - delta.x());
            previewScroll_->verticalScrollBar()->setValue(panStartV_ - delta.y());
            me->accept();
            return true;
        } else if (event->type() == QEvent::MouseButtonRelease) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton && panning_) {
                panning_ = false;
                previewScroll_->viewport()->setCursor(Qt::OpenHandCursor);
                me->accept();
                return true;
            }
        } else if (event->type() == QEvent::Wheel && !previewImage_.isNull()) {
            auto* we = static_cast<QWheelEvent*>(event);
            if (!(we->modifiers() & Qt::ShiftModifier)) {
                const int dy = !we->angleDelta().isNull() ? we->angleDelta().y() : we->pixelDelta().y();
                if (dy != 0) {
                    if (fitToWidth_) {
                        fitToWidth_ = false;
                        zoomFactor_ = 1.0;
                    }
                    const double step = (dy > 0) ? 1.10 : (1.0 / 1.10);
                    zoomFactor_ = qBound(0.45, zoomFactor_ * step, 2.50);
                    updatePreviewPixmap();
                    we->accept();
                    return true;
                }
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void SalarySlipDetailTab::refreshPreviewImage() {
    if (isBlankTemplate_) {
        previewImage_ =
            modules::salary::PdfSlipGenerator::renderBlankPreviewImage(corpName_, branchName_, paperSize_);
    } else if (!item_.id.isEmpty()) {
        previewImage_ =
            modules::salary::PdfSlipGenerator::renderSlipPreviewImage(batch_, item_, corpName_, branchName_, paperSize_);
    } else {
        previewImage_ = QImage();
    }
    updatePreviewPixmap();
}

void SalarySlipDetailTab::loadData() {
    if (isBlankTemplate_) {
        headerTitleLbl_->setText(u"Preview Contoh Slip Gaji Kosong"_s);
        headerSubLbl_->setText(u"%1 (%2)  ·  Template Standar"_s.arg(corpName_, branchName_));
        if (previewMetaLbl_) {
            previewMetaLbl_->setText(u"Template Kosong Tanpa Password"_s);
        }
        rebuildDetailSheet();
        refreshPreviewImage();
        return;
    }

    modules::salary::SalaryRepository repo;
    item_ = {};
    if (!repo.getItemWithChildren(itemId_, item_)) {
        headerTitleLbl_->setText(u"Slip Gaji Tidak Ditemukan"_s);
        headerSubLbl_->setText(u"Data item mungkin sudah dihapus."_s);
        previewImage_ = QImage();
        rebuildDetailSheet();
        updatePreviewPixmap();
        return;
    }
    repo.getBatchById(item_.invoiceSalaryId, batch_);
    {
        modules::common::LookupRepository lookup;
        if (corpName_.trimmed().isEmpty() || corpName_.compare(u"Semua Perusahaan"_s, Qt::CaseInsensitive) == 0) {
            const QString resolvedCorp = lookup.resolveCorporationNames({batch_.corporationId}).value(batch_.corporationId);
            if (!resolvedCorp.isEmpty()) corpName_ = resolvedCorp;
        }
        if (branchName_.trimmed().isEmpty() || branchName_.compare(u"Semua Cabang"_s, Qt::CaseInsensitive) == 0) {
            const QString resolvedBranch = lookup.resolveBranchNames({batch_.branchId}).value(batch_.branchId);
            if (!resolvedBranch.isEmpty()) branchName_ = resolvedBranch;
        }
    }

    headerTitleLbl_->setText(u"Detail & Preview Slip — %1 (%2)"_s.arg(item_.employeeCode, item_.employeeName));
    headerSubLbl_->setText(u"Batch %1  ·  Periode %2  ·  %3 (%4)"_s.arg(
        batch_.batchNumber, batch_.periodLabel, corpName_, branchName_));

    const QString pw = modules::salary::PdfSlipGenerator::formatBirthDatePassword(item_.birthDate);
    if (previewMetaLbl_) {
        previewMetaLbl_->setText(pw.isEmpty() ? u"Tanggal lahir belum diisi (Password PDF belum siap)"_s
                                              : u"Terproteksi Password Tgl Lahir (DDMMYYYY)"_s);
    }

    rebuildDetailSheet();
    refreshPreviewImage();
}

void SalarySlipDetailTab::rebuildDetailSheet() {
    clearLayoutRecursive(detailLayout_);

    const auto c = SalaryTheme::colors(mode_);

    // Kop Dokumen
    auto* kopRow = new QHBoxLayout();
    kopRow->setSpacing(16);
    auto* kopLeft = new QVBoxLayout();
    kopLeft->setSpacing(3);
    auto* brandLbl = new QLabel(
        isBlankTemplate_ ? u"SALARYREPORT · CONTOH TEMPLATE SLIP GAJI"_s : u"SALARYREPORT · RINCIAN SLIP GAJI"_s,
        detailCanvas_);
    brandLbl->setStyleSheet(u"font-size: 10.5px; font-weight: 700; letter-spacing: 0.8px; color: #64748B;"_s);
    auto* docTitleLbl = new QLabel(
        isBlankTemplate_ ? u"CONTOH SLIP GAJI KARYAWAN"_s
                         : u"%1 — %2"_s.arg(item_.employeeCode, item_.employeeName),
        detailCanvas_);
    docTitleLbl->setStyleSheet(u"font-size: 19px; font-weight: 700;"_s);
    docTitleLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* subLbl = new QLabel(
        isBlankTemplate_ ? u"%1 · Cabang %2"_s.arg(corpName_, branchName_)
                         : u"Divisi %1 · Periode %2 (%3)"_s.arg(
                               item_.divisionName.isEmpty() ? u"-"_s : item_.divisionName, batch_.periodLabel,
                               batch_.batchNumber),
        detailCanvas_);
    subLbl->setStyleSheet(u"font-size: 12.5px; font-weight: 600; color: #64748B;"_s);
    kopLeft->addWidget(brandLbl);
    kopLeft->addWidget(docTitleLbl);
    kopLeft->addWidget(subLbl);
    kopRow->addLayout(kopLeft, 1);

    if (!isBlankTemplate_) {
        const QColor badgeCol = statusPillColor(item_.emailStatus);
        auto* badgeBox = new QVBoxLayout();
        badgeBox->setSpacing(2);
        auto* stLbl = new QLabel(u"EMAIL: %1"_s.arg(item_.emailStatus), detailCanvas_);
        stLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        stLbl->setStyleSheet(
            u"color: %1; font-size: 11px; font-weight: 800; letter-spacing: 0.5px;"_s.arg(badgeCol.name()));
        badgeBox->addWidget(stLbl);
        if (!item_.pdfDownloadedAt.isEmpty()) {
            auto* dlLbl = new QLabel(u"PDF Diunduh: %1"_s.arg(item_.pdfDownloadedAt.left(16)), detailCanvas_);
            dlLbl->setAlignment(Qt::AlignRight);
            dlLbl->setStyleSheet(u"font-size: 10.5px; color: #64748B;"_s);
            badgeBox->addWidget(dlLbl);
        }
        kopRow->addLayout(badgeBox, 0);
    }
    detailLayout_->addLayout(kopRow);

    auto* sep1 = new QFrame(detailCanvas_);
    sep1->setFrameShape(QFrame::HLine);
    sep1->setStyleSheet(u"background: rgba(139,148,158,0.22); max-height: 1px; border: none;"_s);
    detailLayout_->addWidget(sep1);

    if (isBlankTemplate_) {
        auto* noteLbl = new QLabel(
            u"Halaman ini menampilkan pratinjau langsung contoh PDF kosong slip gaji sebelum diunduh.\n"
            "Struktur slip berisi informasi perusahaan, identitas karyawan, rincian pendapatan di kolom kiri, "
            "rincian potongan & pajak (BPJSTK, BPJS Kesehatan, PPh 21, PPN) di kolom kanan, serta box Take Home Pay."_s,
            detailCanvas_);
        noteLbl->setWordWrap(true);
        noteLbl->setStyleSheet(u"font-size: 12.5px; line-height: 1.5;"_s);
        detailLayout_->addWidget(noteLbl);
        detailLayout_->addStretch(1);
        return;
    }

    // 2-Column Karyawan & Keamanan Metadata
    const QString pw = modules::salary::PdfSlipGenerator::formatBirthDatePassword(item_.birthDate);
    const QList<QPair<QString, QString>> metaFields = {
        {u"ID Karyawan"_s, item_.employeeCode},
        {u"Nama Lengkap"_s, item_.employeeName},
        {u"Divisi"_s, item_.divisionName.isEmpty() ? u"-"_s : item_.divisionName},
        {u"Kehadiran"_s, u"%1 Hari"_s.arg(item_.attendanceDays, 0, 'f', 0)},
        {u"Email Slip"_s, item_.employeeEmail.isEmpty() ? u"-"_s : item_.employeeEmail},
        {u"Tanggal Lahir"_s, item_.birthDate.isEmpty() ? u"Belum diisi"_s : item_.birthDate},
        {u"Password PDF"_s, pw.isEmpty() ? u"Belum valid (isi tgl lahir)"_s : pw},
        {u"Status Email"_s, item_.emailSentAt.isEmpty() ? item_.emailStatus
                                                        : u"%1 (%2)"_s.arg(item_.emailStatus, item_.emailSentAt.left(16))},
    };

    auto* infoRow = new QHBoxLayout();
    infoRow->setSpacing(24);
    auto* leftGrid = new QGridLayout();
    leftGrid->setHorizontalSpacing(12);
    leftGrid->setVerticalSpacing(7);
    leftGrid->setColumnStretch(1, 1);

    auto* rightGrid = new QGridLayout();
    rightGrid->setHorizontalSpacing(12);
    rightGrid->setVerticalSpacing(7);
    rightGrid->setColumnStretch(1, 1);

    for (int i = 0; i < metaFields.size(); ++i) {
        QGridLayout* target = (i < 4) ? leftGrid : rightGrid;
        const int r = (i < 4) ? i : (i - 4);
        auto* kLbl = new QLabel(metaFields[i].first, detailCanvas_);
        kLbl->setStyleSheet(u"font-size: 11.5px; font-weight: 600; color: #64748B;"_s);
        auto* vLbl = new QLabel(metaFields[i].second, detailCanvas_);
        vLbl->setWordWrap(true);
        if (metaFields[i].first == u"Password PDF"_s && pw.isEmpty()) {
            vLbl->setStyleSheet(u"font-size: 12px; font-weight: 700; color: #EF4444;"_s);
        } else {
            vLbl->setStyleSheet(u"font-size: 12px; font-weight: 700;"_s);
        }
        vLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        target->addWidget(kLbl, r, 0, Qt::AlignVCenter | Qt::AlignLeft);
        if (metaFields[i].first == u"Password PDF"_s && !pw.isEmpty()) {
            auto* pwWrap = new QWidget(detailCanvas_);
            auto* pwRow = new QHBoxLayout(pwWrap);
            pwRow->setContentsMargins(0, 0, 0, 0);
            pwRow->setSpacing(6);
            auto* copyPwBtn = new QPushButton(pwWrap);
            copyPwBtn->setIcon(makeMenuIcon(MenuIconKind::Copy, c.textSecondary));
            copyPwBtn->setIconSize(QSize(14, 14));
            copyPwBtn->setFixedSize(22, 22);
            copyPwBtn->setCursor(Qt::PointingHandCursor);
            copyPwBtn->setToolTip(u"Salin Password PDF"_s);
            copyPwBtn->setStyleSheet(
                u"QPushButton { border: none; background: transparent; border-radius: 4px; }"
                "QPushButton:hover { background: rgba(148,163,184,0.18); }"_s);
            connect(copyPwBtn, &QPushButton::clicked, pwWrap, [pw, copyPwBtn]() {
                QGuiApplication::clipboard()->setText(pw);
                copyPwBtn->setToolTip(u"Password disalin!"_s);
            });
            pwRow->addWidget(vLbl);
            pwRow->addWidget(copyPwBtn);
            pwRow->addStretch(1);
            target->addWidget(pwWrap, r, 1, Qt::AlignVCenter | Qt::AlignLeft);
        } else {
            target->addWidget(vLbl, r, 1, Qt::AlignVCenter | Qt::AlignLeft);
        }
    }
    infoRow->addLayout(leftGrid, 1);
    infoRow->addLayout(rightGrid, 1);
    detailLayout_->addLayout(infoRow);

    if (!item_.emailError.isEmpty()) {
        auto* errLbl = new QLabel(u"Catatan Error Email Terakhir: %1"_s.arg(item_.emailError), detailCanvas_);
        errLbl->setWordWrap(true);
        errLbl->setStyleSheet(u"font-size: 11.5px; font-weight: 600; color: #EF4444;"_s);
        detailLayout_->addWidget(errLbl);
    }

    // Tabel Rincian Pendapatan
    QList<QStringList> earnRows;
    QList<QStringList> dedRows;
    for (const auto& comp : item_.components) {
        if (comp.category == u"EARNING"_s) {
            earnRows.append({
                QString::number(earnRows.size() + 1),
                comp.componentCode,
                comp.componentName,
                comp.sourceColumnName.isEmpty() ? u"-"_s : comp.sourceColumnName,
                modules::salary::PdfSlipGenerator::formatCurrencyId(comp.amount),
            });
        } else if (comp.category == u"DEDUCTION"_s) {
            dedRows.append({
                QString::number(dedRows.size() + 1),
                comp.componentCode,
                comp.componentName,
                comp.sourceColumnName.isEmpty() ? u"-"_s : comp.sourceColumnName,
                modules::salary::PdfSlipGenerator::formatCurrencyId(comp.amount),
            });
        }
    }
    for (const auto& tax : item_.taxes) {
        const QString info = (tax.taxRate > 0.0) ? u"Tarif %1%"_s.arg(tax.taxRate, 0, 'f', 2)
                                                 : (tax.sourceColumnName.isEmpty() ? u"Nominal"_s : tax.sourceColumnName);
        dedRows.append({
            QString::number(dedRows.size() + 1),
            tax.taxCode,
            tax.taxName,
            info,
            modules::salary::PdfSlipGenerator::formatCurrencyId(tax.taxAmount),
        });
    }

    auto* earnHdr = new QLabel(u"RINCIAN KOMPONEN PENDAPATAN"_s, detailCanvas_);
    earnHdr->setStyleSheet(u"font-size: 10.5px; font-weight: 700; letter-spacing: 0.7px; color: #64748B;"_s);
    detailLayout_->addWidget(earnHdr);
    if (earnRows.isEmpty()) {
        earnRows.append({u"-"_s, u"-"_s, u"Total Pendapatan"_s, u"-"_s,
                         modules::salary::PdfSlipGenerator::formatCurrencyId(item_.grossTotal)});
    }
    detailLayout_->addWidget(
        buildSectionTable({u"No"_s, u"Kode"_s, u"Komponen Pendapatan"_s, u"Kolom CSV"_s, u"Nominal"_s}, earnRows,
                          detailCanvas_));

    auto* dedHdr = new QLabel(u"RINCIAN POTONGAN & PAJAK"_s, detailCanvas_);
    dedHdr->setStyleSheet(u"font-size: 10.5px; font-weight: 700; letter-spacing: 0.7px; color: #64748B;"_s);
    detailLayout_->addWidget(dedHdr);
    if (dedRows.isEmpty()) {
        dedRows.append({u"-"_s, u"-"_s, u"Tidak ada potongan / pajak"_s, u"-"_s, u"Rp 0"_s});
    }
    detailLayout_->addWidget(
        buildSectionTable({u"No"_s, u"Kode"_s, u"Potongan / Pajak"_s, u"Tarif / Kolom"_s, u"Nominal"_s}, dedRows,
                          detailCanvas_));

    // Ringkasan Total Akuntansi
    auto* sumWrap = new QHBoxLayout();
    sumWrap->addStretch(1);
    auto* sumBox = new QFrame(detailCanvas_);
    sumBox->setMinimumWidth(340);
    sumBox->setStyleSheet(
        u"QFrame { border-top: 1px solid %1; border-bottom: 1px solid %1; }"_s.arg(c.border.name()));
    auto* sumLay = new QVBoxLayout(sumBox);
    sumLay->setContentsMargins(10, 10, 10, 10);
    sumLay->setSpacing(6);

    auto addSumRow = [&](const QString& label, const QString& val, bool highlight) {
        auto* row = new QHBoxLayout();
        row->setSpacing(16);
        auto* kl = new QLabel(label, sumBox);
        kl->setStyleSheet(highlight ? u"font-size: 13px; font-weight: 800; color: %1; border: none;"_s.arg(c.accent.name())
                                    : u"font-size: 12px; font-weight: 600; color: #64748B; border: none;"_s);
        auto* vl = new QLabel(val, sumBox);
        vl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        vl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        vl->setStyleSheet(highlight ? u"font-size: 14px; font-weight: 800; color: %1; border: none;"_s.arg(c.accent.name())
                                    : u"font-size: 12px; font-weight: 700; border: none;"_s);
        row->addWidget(kl);
        row->addStretch(1);
        row->addWidget(vl);
        sumLay->addLayout(row);
    };

    addSumRow(u"Total Pendapatan"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.grossTotal), false);
    addSumRow(u"Total Potongan"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.deductionTotal), false);
    addSumRow(u"Total Pajak"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.taxTotal), false);
    if (item_.ppnTotal > 0.0) {
        addSumRow(u"  (Termasuk PPN)"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.ppnTotal), false);
    }
    addSumRow(u"TAKE HOME PAY"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.takeHomePay), true);

    sumWrap->addWidget(sumBox);
    detailLayout_->addLayout(sumWrap);

    // Footer Otorisasi
    auto* sep2 = new QFrame(detailCanvas_);
    sep2->setFrameShape(QFrame::HLine);
    sep2->setStyleSheet(u"background: rgba(139,148,158,0.18); max-height: 1px; border: none; margin-top: 6px;"_s);
    detailLayout_->addWidget(sep2);

    auto* sigRow = new QHBoxLayout();
    sigRow->setSpacing(20);
    for (const QString& role : {u"Disiapkan Oleh (HRD)"_s, u"Diperiksa Oleh (Finance)"_s,
                                u"Diterima (%1)"_s.arg(item_.employeeName)}) {
        auto* sc = new QVBoxLayout();
        sc->setSpacing(26);
        auto* rl = new QLabel(role, detailCanvas_);
        rl->setAlignment(Qt::AlignCenter);
        rl->setWordWrap(true);
        rl->setStyleSheet(u"font-size: 11px; font-weight: 600; color: #64748B;"_s);
        auto* ll = new QLabel(u"( ____________________ )"_s, detailCanvas_);
        ll->setAlignment(Qt::AlignCenter);
        ll->setStyleSheet(u"font-size: 11px; color: #64748B;"_s);
        sc->addWidget(rl);
        sc->addWidget(ll);
        sigRow->addLayout(sc, 1);
    }
    detailLayout_->addLayout(sigRow);
    detailLayout_->addStretch(1);
}

void SalarySlipDetailTab::updatePreviewPixmap() {
    if (!paperImgLbl_ || previewImage_.isNull()) {
        if (paperImgLbl_) paperImgLbl_->setText(u"Preview tidak tersedia"_s);
        return;
    }

    const int vpWidth = previewScroll_ ? qMax(320, previewScroll_->viewport()->width() - 48) : 480;
    const double baseRatio = static_cast<double>(vpWidth) / static_cast<double>(previewImage_.width());
    const double effectiveScale = fitToWidth_ ? baseRatio : (baseRatio * zoomFactor_);
    const int logicalW = qMax(240, qRound(previewImage_.width() * effectiveScale));
    const int logicalH = qMax(340, qRound(previewImage_.height() * effectiveScale));

    const qreal dpr = qMax<qreal>(1.0, devicePixelRatioF());
    QImage scaled = previewImage_.scaled(qRound(logicalW * dpr), qRound(logicalH * dpr), Qt::KeepAspectRatio,
                                         Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(dpr);
    QPixmap pm = QPixmap::fromImage(scaled);
    pm.setDevicePixelRatio(dpr);

    paperImgLbl_->setPixmap(pm);
    paperImgLbl_->setFixedSize(logicalW, logicalH);
    if (paperFrame_) paperFrame_->setFixedSize(logicalW + 2, logicalH + 2);
    if (zoomLbl_) {
        zoomLbl_->setText(fitToWidth_ ? u"Fit (%1%)"_s.arg(qRound(effectiveScale * 100.0))
                                      : u"%1%"_s.arg(qRound(effectiveScale * 100.0)));
    }
}

void SalarySlipDetailTab::onDownloadPdf() {
    if (isBlankTemplate_) {
        const QString defPath = defaultSaveFilePath(u"Contoh_Slip_Gaji_Kosong.pdf"_s);
        QString outPath = QFileDialog::getSaveFileName(this, u"Simpan Contoh PDF Kosong"_s, defPath, u"PDF (*.pdf)"_s);
        if (outPath.isEmpty()) return;
        if (!outPath.endsWith(u".pdf"_s, Qt::CaseInsensitive)) outPath += u".pdf"_s;

        QString err;
        if (!modules::salary::PdfSlipGenerator::generateBlankTemplatePdf(outPath, corpName_, branchName_, &err,
                                                                         paperSize_)) {
            FramelessModalDialog::notice(u"Gagal Membuat PDF"_s, err, mode_, this);
            return;
        }
        FramelessModalDialog::notice(u"Berhasil"_s, u"Contoh PDF kosong berhasil disimpan ke:\n%1"_s.arg(outPath), mode_,
                                     this);
        return;
    }

    const QString defaultName =
        u"SlipGaji_%1_%2.pdf"_s.arg(item_.employeeCode, batch_.periodLabel).replace(' ', '_');
    QString outPath = QFileDialog::getSaveFileName(this, u"Simpan Slip Gaji PDF"_s, defaultSaveFilePath(defaultName),
                                                   u"PDF (*.pdf)"_s);
    if (outPath.isEmpty()) return;
    if (!outPath.endsWith(u".pdf"_s, Qt::CaseInsensitive)) outPath += u".pdf"_s;

    QString err;
    if (!modules::salary::PdfSlipGenerator::generateEncryptedSlipPdf(batch_, item_, corpName_, branchName_, outPath,
                                                                     &err, paperSize_)) {
        FramelessModalDialog::notice(u"Gagal Membuat PDF"_s, err, mode_, this);
        return;
    }
    modules::salary::SalaryRepository().markPdfDownloaded(item_.id);
    loadData();
    emit itemUpdated(batch_.id);
    FramelessModalDialog::notice(
        u"PDF Berhasil Dibuat"_s,
        u"Slip gaji tersimpan di:\n%1\n\nPassword PDF menggunakan tanggal lahir (DDMMYYYY)."_s.arg(outPath), mode_,
        this);
}

void SalarySlipDetailTab::onSendEmail() {
    if (isBlankTemplate_) return;
    const auto smtpProfiles = modules::smtp::SmtpConfigRepository().listConfigs(batch_.corporationId, batch_.branchId);
    if (smtpProfiles.isEmpty()) {
        FramelessModalDialog::notice(
            u"SMTP Belum Dikonfigurasi"_s,
            u"Silakan tambahkan profil SMTP di menu Konfigurasi SMTP terlebih dahulu."_s, mode_, this);
        return;
    }

    SendEmailConfirmDialog dlg(batch_, item_, smtpProfiles, mode_, this);
    if (dlg.exec() != QDialog::Accepted) return;

    const QString targetEmail = dlg.targetEmail();
    const auto smtpCfg = dlg.selectedSmtpConfig();
    if (targetEmail.isEmpty()) {
        FramelessModalDialog::notice(u"Email Kosong"_s, u"Alamat email tujuan tidak boleh kosong."_s, mode_, this);
        return;
    }

    modules::salary::SalaryRepository repo;
    if (targetEmail != item_.employeeEmail) {
        repo.updateItemEmailAddress(item_.id, targetEmail);
    }

    const QString tempPdfPath = QDir::tempPath() + u"/slip_%1.pdf"_s.arg(item_.id);
    QString pdfErr;
    if (!modules::salary::PdfSlipGenerator::generateEncryptedSlipPdf(batch_, item_, corpName_, branchName_,
                                                                     tempPdfPath, &pdfErr, paperSize_)) {
        FramelessModalDialog::notice(u"Gagal Membuat PDF"_s, pdfErr, mode_, this);
        return;
    }

    const QString attachName = u"SlipGaji_%1_%2.pdf"_s.arg(item_.employeeCode, batch_.periodLabel).replace(' ', '_');
    const QHash<QString, QString> tplVars{
        {u"nama_karyawan"_s, item_.employeeName},
        {u"kode_karyawan"_s, item_.employeeCode},
        {u"email_karyawan"_s, targetEmail},
        {u"divisi"_s, item_.divisionName.isEmpty() ? u"-"_s : item_.divisionName},
        {u"periode"_s, batch_.periodLabel},
        {u"no_batch"_s, batch_.batchNumber},
        {u"perusahaan"_s, corpName_},
        {u"cabang"_s, branchName_},
        {u"take_home_pay"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.takeHomePay)},
        {u"bruto"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.grossTotal)},
        {u"potongan"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.deductionTotal)},
        {u"pajak"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(item_.taxTotal + item_.ppnTotal)},
        {u"tanggal_kirim"_s, QDate::currentDate().toString(u"dd-MM-yyyy"_s)}};
    const QString subject =
        !smtpCfg.emailSubjectTemplate.trimmed().isEmpty()
            ? modules::smtp::SmtpService::renderTemplate(smtpCfg.emailSubjectTemplate, tplVars)
            : u"Slip Gaji Periode %1 - %2"_s.arg(batch_.periodLabel, item_.employeeName);
    const QString body =
        !smtpCfg.emailBodyTemplate.trimmed().isEmpty()
            ? modules::smtp::SmtpService::renderTemplate(smtpCfg.emailBodyTemplate, tplVars)
            : u"Yth. %1,\n\nTerlampir adalah slip gaji Anda untuk periode %2.\n"
              "File PDF terproteksi password tanggal lahir Anda dengan format DDMMYYYY.\n\n"
              "Hormat kami,\nHRD %3"_s.arg(item_.employeeName, batch_.periodLabel, corpName_);

    const QString itemId = item_.id;
    const QString batchId = batch_.id;
    const QString toName = item_.employeeName;

    core::AsyncTaskRunner::run(
        this,
        [smtpCfg, targetEmail, toName, subject, body, tempPdfPath, attachName]() {
            const auto res = modules::smtp::SmtpService::sendSlipEmail(smtpCfg, targetEmail, toName, subject, body,
                                                                       tempPdfPath, attachName);
            QFile::remove(tempPdfPath);
            return res;
        },
        [this, itemId, batchId, targetEmail](const modules::smtp::EmailSendResult& res) {
            modules::salary::SalaryRepository r;
            if (res.ok) {
                r.updateItemEmailStatus(itemId, u"SENT"_s, {});
                r.refreshBatchStatus(batchId);
                loadData();
                emit itemUpdated(batchId);
                FramelessModalDialog::notice(u"Email Terkirim"_s,
                                             u"Slip gaji berhasil dikirim ke %1."_s.arg(targetEmail), mode_, this);
            } else {
                r.updateItemEmailStatus(itemId, u"FAILED"_s, res.error);
                loadData();
                emit itemUpdated(batchId);
                FramelessModalDialog::notice(u"Gagal Mengirim Email"_s, res.error, mode_, this);
            }
        });
}

void SalarySlipDetailTab::onCopySummary() {
    if (isBlankTemplate_) return;
    QStringList lines;
    lines << u"SLIP GAJI KARYAWAN — %1 (%2)"_s.arg(item_.employeeCode, item_.employeeName);
    lines << u"Perusahaan: %1 (%2)"_s.arg(corpName_, branchName_);
    lines << u"Batch: %1 · Periode: %2"_s.arg(batch_.batchNumber, batch_.periodLabel);
    lines << u"Divisi: %1 · Email: %2 · Tgl Lahir: %3"_s.arg(item_.divisionName, item_.employeeEmail, item_.birthDate);
    lines << u"Total Bruto: %1"_s.arg(modules::salary::PdfSlipGenerator::formatCurrencyId(item_.grossTotal));
    lines << u"Total Potongan: %1"_s.arg(modules::salary::PdfSlipGenerator::formatCurrencyId(item_.deductionTotal));
    lines << u"Total Pajak: %1"_s.arg(modules::salary::PdfSlipGenerator::formatCurrencyId(item_.taxTotal));
    lines << u"Take Home Pay: %1"_s.arg(modules::salary::PdfSlipGenerator::formatCurrencyId(item_.takeHomePay));
    QGuiApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
}

} // namespace salaryreport::views
