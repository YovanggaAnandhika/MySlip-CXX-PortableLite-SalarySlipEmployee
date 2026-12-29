#include "views/pages/auth/LoginPage.h"

#include "database/DatabaseManager.h"
#include "database/MigrationRunner.h"
#include "modules/auth/AuthService.h"
#include "views/dialogs/auth/LocalConfigDrawer.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

LoginPage::LoginPage(ThemeMode mode, QWidget* parent) : QWidget(parent), mode_(mode) {
    setObjectName(u"LoginPage"_s);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 20, 28, 24);

    // Top bar: minimalist icon-only buttons like Akuntaris (F7 Theme, F6 Local Config)
    auto* topBar = new QHBoxLayout();
    auto* themeBtn = new ModernIconButton(mode_ == ThemeMode::Dark ? IconKind::Sun : IconKind::Moon, u"F7"_s,
                                          u"Ganti Tema Light / Dark [F7]"_s, this);
    themeBtn->setObjectName(u"LoginThemeBtn"_s);
    themeBtn->applyTheme(mode_);
    connect(themeBtn, &QPushButton::clicked, this, &LoginPage::themeToggleRequested);

    auto* cfgIconBtn = new ModernIconButton(IconKind::Database, u"F6"_s,
                                            u"Konfigurasi SQLite Lokal [F6]"_s, this);
    cfgIconBtn->setObjectName(u"LoginConfigBtn"_s);
    cfgIconBtn->applyTheme(mode_);
    configBtn_ = cfgIconBtn;

    topBar->addStretch(1);
    topBar->addWidget(themeBtn);
    topBar->addWidget(cfgIconBtn);
    root->addLayout(topBar);

    root->addStretch(1);

    // Seamless borderless form (no card box, blends directly into background like Akuntaris)
    auto* formContainer = new QWidget(this);
    formContainer->setObjectName(u"LoginFormContainer"_s);
    formContainer->setStyleSheet(u"QWidget#LoginFormContainer { background: transparent; border: none; }"_s);
    formContainer->setFixedWidth(360);
    auto* cardLayout = new QVBoxLayout(formContainer);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(12);

    auto* brandLbl = new QLabel(QStringLiteral(SALARYREPORT_BRAND_UPPER), formContainer);
    brandLbl->setStyleSheet(u"font-size: 24px; font-weight: 800; letter-spacing: 1.5px; background: transparent;"_s);
    auto* subLbl = new QLabel(u"Masuk ke akun Anda"_s, formContainer);
    subLbl->setObjectName(u"MutedLbl"_s);
    cardLayout->addWidget(brandLbl);
    cardLayout->addWidget(subLbl);
    cardLayout->addSpacing(10);

    cardLayout->addWidget(new QLabel(u"Username atau Email"_s, formContainer));
    usernameEdit_ = new QLineEdit(formContainer);
    usernameEdit_->setMinimumHeight(40);
    usernameEdit_->setPlaceholderText(u"admin / email@perusahaan.co.id"_s);
    cardLayout->addWidget(usernameEdit_);

    cardLayout->addWidget(new QLabel(u"Password"_s, formContainer));
    passwordEdit_ = new QLineEdit(formContainer);
    passwordEdit_->setMinimumHeight(40);
    passwordEdit_->setPlaceholderText(u"Masukkan password..."_s);
    attachPasswordToggle(passwordEdit_);
    connect(passwordEdit_, &QLineEdit::returnPressed, this, &LoginPage::onLoginClicked);
    cardLayout->addWidget(passwordEdit_);

    errorLbl_ = new QLabel(formContainer);
    errorLbl_->setWordWrap(true);
    errorLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600; background: transparent;"_s);
    errorLbl_->hide();
    cardLayout->addWidget(errorLbl_);

    cardLayout->addSpacing(6);
    loginBtn_ = new QPushButton(u"Masuk"_s, formContainer);
    loginBtn_->setObjectName(u"PrimaryBtn"_s);
    loginBtn_->setMinimumHeight(42);
    loginBtn_->setCursor(Qt::PointingHandCursor);
    connect(loginBtn_, &QPushButton::clicked, this, &LoginPage::onLoginClicked);
    cardLayout->addWidget(loginBtn_);

    auto* centerRow = new QHBoxLayout();
    centerRow->addStretch(1);
    centerRow->addWidget(formContainer);
    centerRow->addStretch(1);
    root->addLayout(centerRow);

    root->addStretch(1);

    drawer_ = new LocalConfigDrawer(mode_, this);
    connect(configBtn_, &QPushButton::clicked, drawer_, &LocalConfigDrawer::openDrawer);
    connect(drawer_, &LocalConfigDrawer::databaseReady, this, &LoginPage::refreshDbStatus);

    refreshDbStatus();
}

void LoginPage::setThemeMode(ThemeMode mode) {
    mode_ = mode;
    if (auto* tb = findChild<ModernIconButton*>(u"LoginThemeBtn"_s)) {
        tb->setIconKind(mode_ == ThemeMode::Dark ? IconKind::Sun : IconKind::Moon);
        tb->applyTheme(mode_);
    }
    if (auto* cb = findChild<ModernIconButton*>(u"LoginConfigBtn"_s)) {
        cb->applyTheme(mode_);
    }
    if (drawer_) drawer_->setThemeMode(mode);
}

void LoginPage::refreshDbStatus() {
}

void LoginPage::resetForm() {
    passwordEdit_->clear();
    errorLbl_->hide();
}

void LoginPage::onLoginClicked() {
    errorLbl_->hide();
    if (!database::DatabaseManager::instance().isOpen()) {
        drawer_->openDrawer();
        return;
    }
    modules::auth::AuthService authSvc;
    const auto out = authSvc.login(usernameEdit_->text(), passwordEdit_->text());
    if (!out.ok) {
        errorLbl_->setText(out.error);
        errorLbl_->show();
        return;
    }
    emit loginSucceeded(out.session);
}

} // namespace salaryreport::views
