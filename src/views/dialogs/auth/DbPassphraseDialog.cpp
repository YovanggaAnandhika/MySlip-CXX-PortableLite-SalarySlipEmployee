#include "views/dialogs/auth/DbPassphraseDialog.h"

#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

DbPassphraseDialog::DbPassphraseDialog(const QString& dbPath, ThemeMode theme, QWidget* parent)
    : QDialog(parent), theme_(theme) {
    setWindowTitle(u"Passphrase Database"_s);
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setModal(true);
    setFixedWidth(440);

    const auto p = SalaryTheme::colors(theme_);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* card = new QFrame(this);
    card->setObjectName(u"DbPassphraseCard"_s);
    card->setStyleSheet(
        u"QFrame#DbPassphraseCard { background-color: %1; border: 1px solid %2; border-radius: 0px; }"_s.arg(
            p.bgSecondary.name(), p.border.name()));
    outer->addWidget(card);

    auto* root = new QVBoxLayout(card);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* header = new QFrame(card);
    header->setStyleSheet(
        u"QFrame { background: transparent; border: none; border-bottom: 1px solid %1; }"_s.arg(p.border.name()));
    auto* hCol = new QVBoxLayout(header);
    hCol->setContentsMargins(24, 18, 24, 14);
    hCol->setSpacing(4);
    auto* titleLbl = new QLabel(u"Masukkan Passphrase"_s, header);
    titleLbl->setStyleSheet(
        u"font-size: 16px; font-weight: 700; color: %1; border: none;"_s.arg(p.textPrimary.name()));
    auto* subLbl = new QLabel(dbPath, header);
    subLbl->setWordWrap(true);
    subLbl->setStyleSheet(u"font-size: 11.5px; color: %1; border: none;"_s.arg(p.textSecondary.name()));
    hCol->addWidget(titleLbl);
    hCol->addWidget(subLbl);
    root->addWidget(header);

    auto* body = new QWidget(card);
    auto* form = new QVBoxLayout(body);
    form->setContentsMargins(24, 18, 24, 18);
    form->setSpacing(8);

    auto* lblPass = new QLabel(u"PASSPHRASE DATABASE *"_s, body);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPass);

    passEdit_ = new QLineEdit(body);
    passEdit_->setObjectName(u"SwitchDbPassEdit"_s);
    passEdit_->setFixedHeight(40);
    passEdit_->setPlaceholderText(u"Passphrase"_s);
    attachPasswordToggle(passEdit_);
    form->addWidget(passEdit_);
    root->addWidget(body);

    auto* footer = new QHBoxLayout();
    footer->setContentsMargins(0, 0, 0, 0);
    footer->setSpacing(0);

    auto* cancelBtn = new QPushButton(u"Batal"_s, card);
    cancelBtn->setFixedHeight(46);
    cancelBtn->setCursor(Qt::PointingHandCursor);
    cancelBtn->setStyleSheet(
        u"QPushButton { background-color: %1; color: %2; border: none; border-top: 1px solid %3; "
        "border-radius: 0px; font-size: 13px; font-weight: 600; } "
        "QPushButton:hover { background-color: %4; }"_s.arg(p.surface.name(), p.textPrimary.name(),
                                                            p.border.name(), p.surfaceHover.name()));
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    auto* okBtn = new QPushButton(u"Buka Database"_s, card);
    okBtn->setFixedHeight(46);
    okBtn->setCursor(Qt::PointingHandCursor);
    okBtn->setStyleSheet(
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-top: 1px solid %1; "
        "border-radius: 0px; font-size: 13px; font-weight: 700; } "
        "QPushButton:hover { background-color: %2; }"_s.arg(p.accent.name(), p.accentHover.name()));
    connect(okBtn, &QPushButton::clicked, this, &DbPassphraseDialog::validateAndAccept);
    connect(passEdit_, &QLineEdit::returnPressed, this, &DbPassphraseDialog::validateAndAccept);

    footer->addWidget(cancelBtn, 1);
    footer->addWidget(okBtn, 1);
    root->addLayout(footer);

    passEdit_->setFocus();
}

QString DbPassphraseDialog::passphrase() const {
    return passEdit_->text();
}

void DbPassphraseDialog::validateAndAccept() {
    if (passEdit_->text().isEmpty()) {
        FramelessModalDialog::notice(u"Passphrase Diperlukan"_s,
                                     u"Database terenkripsi wajib menggunakan passphrase."_s, theme_, this);
        passEdit_->setFocus();
        return;
    }
    accept();
}

} // namespace salaryreport::views
