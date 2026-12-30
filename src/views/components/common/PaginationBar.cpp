#include "views/components/common/PaginationBar.h"

#include "views/theme/HiDpiIconFactory.h"

#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPushButton>
#include <QSizePolicy>
#include <QtMath>

using namespace Qt::StringLiterals;

namespace salaryreport::views {
namespace {

QIcon makeNavIcon(bool pointsLeft, bool isBoundary, const QPalette& palette) {
    auto draw = [pointsLeft, isBoundary](const QColor& color) {
        return renderHiDpiPixmap(18, 2.0, [pointsLeft, isBoundary, color](QPainter& p, int sz) {
            p.scale(sz / 20.0, sz / 20.0);
            p.setPen(QPen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (isBoundary) {
                if (pointsLeft) {
                    p.drawLine(QPointF(5.5, 5.0), QPointF(5.5, 15.0));
                    p.drawLine(QPointF(14.5, 5.0), QPointF(9.5, 10.0));
                    p.drawLine(QPointF(9.5, 10.0), QPointF(14.5, 15.0));
                } else {
                    p.drawLine(QPointF(14.5, 5.0), QPointF(14.5, 15.0));
                    p.drawLine(QPointF(5.5, 5.0), QPointF(10.5, 10.0));
                    p.drawLine(QPointF(10.5, 10.0), QPointF(5.5, 15.0));
                }
            } else if (pointsLeft) {
                p.drawLine(QPointF(12.5, 4.5), QPointF(7.5, 10.0));
                p.drawLine(QPointF(7.5, 10.0), QPointF(12.5, 15.5));
            } else {
                p.drawLine(QPointF(7.5, 4.5), QPointF(12.5, 10.0));
                p.drawLine(QPointF(12.5, 10.0), QPointF(7.5, 15.5));
            }
        });
    };
    QIcon icon;
    icon.addPixmap(draw(palette.color(QPalette::ButtonText)), QIcon::Normal);
    icon.addPixmap(draw(palette.color(QPalette::Disabled, QPalette::ButtonText)), QIcon::Disabled);
    return icon;
}

QPushButton* makeNavButton(const QString& tooltip, QWidget* parent) {
    auto* btn = new QPushButton(parent);
    btn->setObjectName(u"PaginationNavButton"_s);
    btn->setAccessibleName(tooltip);
    btn->setToolTip(tooltip);
    btn->setIconSize(QSize(16, 16));
    btn->setFixedSize(32, 32);
    btn->setCursor(Qt::PointingHandCursor);
    return btn;
}

} // namespace

PaginationBar::PaginationBar(QWidget* parent) : QWidget(parent) {
    setObjectName(u"PaginationBar"_s);
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(46);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(20, 6, 20, 6);
    layout->setSpacing(8);

    infoLbl_ = new QLabel(u"Menampilkan 0 data"_s, this);
    infoLbl_->setObjectName(u"PaginationInfoLabel"_s);
    infoLbl_->setMinimumWidth(0);
    infoLbl_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    auto* sizeLbl = new QLabel(u"Baris:"_s, this);
    sizeLbl->setObjectName(u"PaginationSizeLabel"_s);

    sizeCombo_ = new QComboBox(this);
    sizeCombo_->setObjectName(u"PageSizeCombo"_s);
    sizeCombo_->setView(new QListView(sizeCombo_));
    sizeCombo_->setFixedHeight(32);
    sizeCombo_->setMinimumWidth(72);
    sizeCombo_->setMaxVisibleItems(4);
    sizeCombo_->addItem(u"15"_s, 15);
    sizeCombo_->addItem(u"20"_s, 20);
    sizeCombo_->addItem(u"50"_s, 50);
    sizeCombo_->addItem(u"100"_s, 100);
    sizeCombo_->setCurrentIndex(1);
    connect(sizeCombo_, &QComboBox::currentIndexChanged, this, [this]() {
        pageSize_ = sizeCombo_->currentData().toInt();
        currentPage_ = 1;
        updateUi();
        emit pageChanged(currentPage_, pageSize_);
    });

    firstBtn_ = makeNavButton(u"Halaman pertama"_s, this);
    connect(firstBtn_, &QPushButton::clicked, this, [this]() { goToPage(1); });

    prevBtn_ = makeNavButton(u"Halaman sebelumnya"_s, this);
    connect(prevBtn_, &QPushButton::clicked, this, [this]() { goToPage(currentPage_ - 1); });

    auto* pagePrefixLbl = new QLabel(u"Hal"_s, this);
    pagePrefixLbl->setObjectName(u"PaginationPageLabel"_s);

    pageInput_ = new QLineEdit(u"1"_s, this);
    pageInput_->setObjectName(u"PaginationPageInput"_s);
    pageInput_->setAlignment(Qt::AlignCenter);
    pageInput_->setFixedSize(48, 30);
    pageInput_->setToolTip(u"Ketik nomor halaman lalu tekan Enter"_s);
    pageValidator_ = new QIntValidator(1, 1, pageInput_);
    pageInput_->setValidator(pageValidator_);
    auto commitPageInput = [this]() {
        bool ok = false;
        const int requested = pageInput_->text().trimmed().toInt(&ok);
        if (ok && requested >= 1) {
            goToPage(requested);
        } else {
            updateUi();
        }
    };
    connect(pageInput_, &QLineEdit::returnPressed, this, commitPageInput);
    connect(pageInput_, &QLineEdit::editingFinished, this, commitPageInput);

    totalPagesLbl_ = new QLabel(u"/ 1"_s, this);
    totalPagesLbl_->setObjectName(u"PaginationPageLabel"_s);
    totalPagesLbl_->setMinimumWidth(34);

    nextBtn_ = makeNavButton(u"Halaman berikutnya"_s, this);
    connect(nextBtn_, &QPushButton::clicked, this, [this]() { goToPage(currentPage_ + 1); });

    lastBtn_ = makeNavButton(u"Halaman terakhir"_s, this);
    connect(lastBtn_, &QPushButton::clicked, this, [this]() { goToPage(totalPages()); });

    layout->addWidget(infoLbl_, 1);
    layout->addWidget(sizeLbl);
    layout->addWidget(sizeCombo_);
    layout->addSpacing(6);
    layout->addWidget(firstBtn_);
    layout->addWidget(prevBtn_);
    layout->addWidget(pagePrefixLbl);
    layout->addWidget(pageInput_);
    layout->addWidget(totalPagesLbl_);
    layout->addWidget(nextBtn_);
    layout->addWidget(lastBtn_);

    updateNavigationIcons();
    updateUi();
}

int PaginationBar::totalPages() const {
    return qMax(1, qCeil(static_cast<double>(totalItems_) / pageSize_));
}

void PaginationBar::goToPage(int page) {
    const int clamped = qBound(1, page, totalPages());
    if (clamped == currentPage_) {
        updateUi();
        return;
    }
    currentPage_ = clamped;
    updateUi();
    emit pageChanged(currentPage_, pageSize_);
}

void PaginationBar::updateNavigationIcons() {
    if (!firstBtn_ || !prevBtn_ || !nextBtn_ || !lastBtn_) return;
    const QPalette currentPalette = palette();
    firstBtn_->setIcon(makeNavIcon(true, true, currentPalette));
    prevBtn_->setIcon(makeNavIcon(true, false, currentPalette));
    nextBtn_->setIcon(makeNavIcon(false, false, currentPalette));
    lastBtn_->setIcon(makeNavIcon(false, true, currentPalette));
}

void PaginationBar::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange ||
        event->type() == QEvent::StyleChange) {
        updateNavigationIcons();
    }
}

void PaginationBar::setTotalItems(int totalItems) {
    totalItems_ = qMax(0, totalItems);
    const int pages = totalPages();
    if (currentPage_ > pages) currentPage_ = pages;
    updateUi();
}

void PaginationBar::setSearchMode(bool active) {
    if (searchMode_ == active) return;
    searchMode_ = active;
    if (!searchMode_) {
        currentPage_ = 1;
    }
    updateUi();
}

void PaginationBar::updateUi() {
    const int pages = totalPages();
    if (searchMode_) {
        infoLbl_->setText(totalItems_ == 0
                              ? u"Tidak ada data"_s
                              : u"Menampilkan semua hasil pencarian (%1 data)"_s.arg(totalItems_));
        if (sizeCombo_) sizeCombo_->setEnabled(false);
        if (pageInput_) pageInput_->setEnabled(false);
        if (totalPagesLbl_) totalPagesLbl_->setText(u"/ 1"_s);
        firstBtn_->setEnabled(false);
        prevBtn_->setEnabled(false);
        nextBtn_->setEnabled(false);
        lastBtn_->setEnabled(false);
        return;
    }
    if (sizeCombo_) sizeCombo_->setEnabled(true);
    if (pageInput_) pageInput_->setEnabled(true);
    if (totalItems_ == 0) {
        infoLbl_->setText(u"Tidak ada data"_s);
    } else {
        const int start = (currentPage_ - 1) * pageSize_ + 1;
        const int end = qMin(totalItems_, currentPage_ * pageSize_);
        infoLbl_->setText(u"Menampilkan %1–%2 dari %3 data"_s.arg(start).arg(end).arg(totalItems_));
    }
    if (pageValidator_) pageValidator_->setTop(pages);
    if (pageInput_) pageInput_->setText(QString::number(currentPage_));
    if (totalPagesLbl_) totalPagesLbl_->setText(u"/ %1"_s.arg(pages));
    firstBtn_->setEnabled(currentPage_ > 1);
    prevBtn_->setEnabled(currentPage_ > 1);
    nextBtn_->setEnabled(currentPage_ < pages);
    lastBtn_->setEnabled(currentPage_ < pages);
}

} // namespace salaryreport::views
