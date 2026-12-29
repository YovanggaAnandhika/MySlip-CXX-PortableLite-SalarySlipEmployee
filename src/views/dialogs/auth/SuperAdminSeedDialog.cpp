#include "views/dialogs/auth/SuperAdminSeedDialog.h"

#include "views/theme/HiDpiIconFactory.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

SuperAdminSeedDialog::SuperAdminSeedDialog(ThemeMode theme, QWidget* parent) : QDialog(parent) {
    setWindowTitle(u"Akun Super Admin"_s);
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setModal(true);
    setFixedWidth(440);

    const auto p = SalaryTheme::colors(theme);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* card = new QFrame(this);
    card->setObjectName(u"SuperAdminSeedCard"_s);
    card->setStyleSheet(
        u"QFrame#SuperAdminSeedCard { background-color: %1; border: 1px solid %2; border-radius: 0px; }"_s.arg(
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
    auto* titleLbl = new QLabel(u"Akun Super Admin"_s, header);
    titleLbl->setStyleSheet(
        u"font-size: 16px; font-weight: 700; color: %1; border: none;"_s.arg(p.textPrimary.name()));
    auto* subLbl = new QLabel(u"Tentukan username dan password untuk login pertama."_s, header);
    subLbl->setWordWrap(true);
    subLbl->setStyleSheet(u"font-size: 12px; color: %1; border: none;"_s.arg(p.textSecondary.name()));
    hCol->addWidget(titleLbl);
    hCol->addWidget(subLbl);
    root->addWidget(header);

    auto* body = new QWidget(card);
    auto* form = new QVBoxLayout(body);
    form->setContentsMargins(24, 18, 24, 18);
    form->setSpacing(8);

    auto* lblUser = new QLabel(u"USERNAME SUPER ADMIN *"_s, body);
    lblUser->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblUser);
    usernameEdit_ = new QLineEdit(body);
    usernameEdit_->setObjectName(u"SeedAdminUserEdit"_s);
    usernameEdit_->setFixedHeight(40);
    usernameEdit_->setText(u"superadmin"_s);
    usernameEdit_->setPlaceholderText(u"Username"_s);
    form->addWidget(usernameEdit_);

    auto* lblPass = new QLabel(u"PASSWORD SUPER ADMIN *"_s, body);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPass);
    passwordEdit_ = new QLineEdit(body);
    passwordEdit_->setObjectName(u"SeedAdminPassEdit"_s);
    passwordEdit_->setFixedHeight(40);
    passwordEdit_->setPlaceholderText(u"Password"_s);
    attachPasswordToggle(passwordEdit_);
    form->addWidget(passwordEdit_);

    auto* lblConfirm = new QLabel(u"KONFIRMASI PASSWORD *"_s, body);
    lblConfirm->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblConfirm);
    confirmEdit_ = new QLineEdit(body);
    confirmEdit_->setObjectName(u"SeedAdminConfirmEdit"_s);
    confirmEdit_->setFixedHeight(40);
    confirmEdit_->setPlaceholderText(u"Konfirmasi password"_s);
    attachPasswordToggle(confirmEdit_);
    form->addWidget(confirmEdit_);

    errorLbl_ = new QLabel(body);
    errorLbl_->setWordWrap(true);
    errorLbl_->setStyleSheet(u"color: #EF4444; font-size: 12px; font-weight: 600;"_s);
    errorLbl_->setVisible(false);
    form->addWidget(errorLbl_);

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

    auto* okBtn = new QPushButton(u"Jalankan Seeder"_s, card);
    okBtn->setFixedHeight(46);
    okBtn->setCursor(Qt::PointingHandCursor);
    okBtn->setStyleSheet(
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-top: 1px solid %1; "
        "border-radius: 0px; font-size: 13px; font-weight: 700; } "
        "QPushButton:hover { background-color: %2; }"_s.arg(p.accent.name(), p.accentHover.name()));
    connect(okBtn, &QPushButton::clicked, this, &SuperAdminSeedDialog::validateAndAccept);

    footer->addWidget(cancelBtn, 1);
    footer->addWidget(okBtn, 1);
    root->addLayout(footer);

    connect(usernameEdit_, &QLineEdit::returnPressed, this, [this]() { passwordEdit_->setFocus(); });
    connect(passwordEdit_, &QLineEdit::returnPressed, this, [this]() { confirmEdit_->setFocus(); });
    connect(confirmEdit_, &QLineEdit::returnPressed, this, &SuperAdminSeedDialog::validateAndAccept);

    passwordEdit_->setFocus();
}

QString SuperAdminSeedDialog::username() const {
    return usernameEdit_->text().trimmed();
}

QString SuperAdminSeedDialog::password() const {
    return passwordEdit_->text();
}

void SuperAdminSeedDialog::validateAndAccept() {
    errorLbl_->setVisible(false);
    if (usernameEdit_->text().trimmed().isEmpty()) {
        errorLbl_->setText(u"Username Super Admin wajib diisi."_s);
        errorLbl_->setVisible(true);
        usernameEdit_->setFocus();
        return;
    }
    if (passwordEdit_->text().size() < 4) {
        errorLbl_->setText(u"Password minimal 4 karakter."_s);
        errorLbl_->setVisible(true);
        passwordEdit_->setFocus();
        return;
    }
    if (passwordEdit_->text() != confirmEdit_->text()) {
        errorLbl_->setText(u"Konfirmasi password tidak sama."_s);
        errorLbl_->setVisible(true);
        confirmEdit_->setFocus();
        return;
    }
    accept();
}

} // namespace salaryreport::views
