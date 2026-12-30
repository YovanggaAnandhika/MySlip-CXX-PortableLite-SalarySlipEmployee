#include "views/dialogs/common/FramelessModalDialog.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

FramelessModalDialog::FramelessModalDialog(const QString& title, ThemeMode mode, QWidget* parent)
    : QDialog(parent),
      mode_(qApp && qApp->property("activeThemeMode").isValid()
                ? static_cast<ThemeMode>(qApp->property("activeThemeMode").toInt())
                : mode) {
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setModal(true);

    const auto c = SalaryTheme::colors(mode_);
    const QString borderCol = c.border.name();
    const QString bgSurf = c.surface.name();
    const QString bgHdr = c.bgSecondary.name();
    const QString txtPri = c.textPrimary.name();
    const QString txtMut = c.textSecondary.name();

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    frame_ = new QFrame(this);
    frame_->setObjectName(u"FramelessFrame"_s);
    frame_->setStyleSheet(
        u"QFrame#FramelessFrame { background-color: %1; border: 1px solid %2; border-radius: 0px; }"_s.arg(bgSurf,
                                                                                                            borderCol));
    outer->addWidget(frame_);

    auto* frameLayout = new QVBoxLayout(frame_);
    frameLayout->setContentsMargins(0, 0, 0, 0);
    frameLayout->setSpacing(0);

    headerBar_ = new QWidget(frame_);
    headerBar_->setFixedHeight(42);
    headerBar_->setAttribute(Qt::WA_StyledBackground, true);
    headerBar_->setStyleSheet(
        u"background-color: %1; border-bottom: 1px solid %2; border-radius: 0px;"_s.arg(bgHdr, borderCol));
    headerBar_->installEventFilter(this);

    auto* hLayout = new QHBoxLayout(headerBar_);
    hLayout->setContentsMargins(16, 0, 8, 0);
    hLayout->setSpacing(8);

    titleLbl_ = new QLabel(title, headerBar_);
    titleLbl_->setStyleSheet(
        u"font-size: 13.5px; font-weight: 700; color: %1; border: none; background: transparent;"_s.arg(txtPri));
    titleLbl_->installEventFilter(this);

    closeBtn_ = new QPushButton(u"✕"_s, headerBar_);
    closeBtn_->setFixedSize(28, 28);
    closeBtn_->setCursor(Qt::PointingHandCursor);
    closeBtn_->setToolTip(u"Tutup (Esc)"_s);
    closeBtn_->setStyleSheet(
        u"QPushButton { background: transparent; border: none; border-radius: 0px; color: %1; "
        "font-size: 14px; font-weight: 700; padding: 0px; }"
        "QPushButton:hover { background-color: #EF4444; color: #FFFFFF; }"_s.arg(txtMut));
    connect(closeBtn_, &QPushButton::clicked, this, &QDialog::reject);

    hLayout->addWidget(titleLbl_, 1);
    hLayout->addWidget(closeBtn_, 0);
    frameLayout->addWidget(headerBar_);

    bodyWidget_ = new QWidget(frame_);
    bodyWidget_->setStyleSheet(u"background: transparent; border: none;"_s);
    bodyLayout_ = new QVBoxLayout(bodyWidget_);
    bodyLayout_->setContentsMargins(20, 16, 20, 16);
    bodyLayout_->setSpacing(10);
    frameLayout->addWidget(bodyWidget_, 1);

    footerBar_ = new QWidget(frame_);
    footerBar_->setFixedHeight(44);
    footerBar_->setAttribute(Qt::WA_StyledBackground, true);
    footerBar_->setStyleSheet(
        u"background: transparent; border-top: 1px solid %1; border-radius: 0px;"_s.arg(borderCol));
    footerLayout_ = new QHBoxLayout(footerBar_);
    footerLayout_->setContentsMargins(0, 0, 0, 0);
    footerLayout_->setSpacing(0);
    frameLayout->addWidget(footerBar_);
}

void FramelessModalDialog::setDialogTitle(const QString& title) {
    titleLbl_->setText(title);
}

QPushButton* FramelessModalDialog::addFooterButton(const QString& text, bool isPrimary, bool isDanger) {
    const auto c = SalaryTheme::colors(mode_);
    auto* btn = new QPushButton(text, footerBar_);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFixedHeight(44);
    btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    const QString borderCol = c.border.name();
    if (isDanger) {
        btn->setStyleSheet(
            u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-radius: 0px; "
            "font-size: 12px; font-weight: 700; letter-spacing: 0.5px; padding: 0px 16px; }"
            "QPushButton:hover { background-color: #B91C1C; }"_s.arg(c.danger.name()));
    } else if (isPrimary) {
        btn->setDefault(true);
        btn->setStyleSheet(
            u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-radius: 0px; "
            "font-size: 12px; font-weight: 700; letter-spacing: 0.5px; padding: 0px 16px; }"
            "QPushButton:hover { background-color: %2; }"_s.arg(c.accent.name(), c.accentHover.name()));
    } else {
        btn->setStyleSheet(
            u"QPushButton { background-color: %1; color: %2; border: none; border-right: 1px solid %3; "
            "border-radius: 0px; font-size: 12px; font-weight: 700; padding: 0px 16px; }"
            "QPushButton:hover { background-color: %4; }"_s.arg(c.bgSecondary.name(), c.textPrimary.name(), borderCol,
                                                                c.surfaceHover.name()));
    }
    footerLayout_->addWidget(btn);
    return btn;
}

bool FramelessModalDialog::eventFilter(QObject* watched, QEvent* event) {
    if (watched == headerBar_ || watched == titleLbl_) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                dragging_ = true;
                dragOffset_ = me->globalPosition().toPoint() - frameGeometry().topLeft();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove && dragging_) {
            auto* me = static_cast<QMouseEvent*>(event);
            move(me->globalPosition().toPoint() - dragOffset_);
            return true;
        } else if (event->type() == QEvent::MouseButtonRelease) {
            dragging_ = false;
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void FramelessModalDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        reject();
        return;
    }
    QDialog::keyPressEvent(event);
}

bool FramelessModalDialog::confirm(const QString& title, const QString& message, ThemeMode mode, QWidget* parent,
                                   bool danger) {
    FramelessModalDialog dlg(title, mode, parent);
    dlg.setMinimumWidth(400);
    auto* lbl = new QLabel(message, dlg.bodyWidget());
    lbl->setWordWrap(true);
    dlg.bodyLayout()->addWidget(lbl);

    auto* cancelBtn = dlg.addFooterButton(u"Batal"_s, false, false);
    auto* okBtn = dlg.addFooterButton(u"Lanjutkan"_s, !danger, danger);
    QObject::connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    return dlg.exec() == QDialog::Accepted;
}

void FramelessModalDialog::notice(const QString& title, const QString& message, ThemeMode mode, QWidget* parent) {
    FramelessModalDialog dlg(title, mode, parent);
    dlg.setMinimumWidth(380);
    auto* lbl = new QLabel(message, dlg.bodyWidget());
    lbl->setWordWrap(true);
    dlg.bodyLayout()->addWidget(lbl);

    auto* okBtn = dlg.addFooterButton(u"Tutup"_s, true, false);
    QObject::connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.exec();
}

} // namespace salaryreport::views
