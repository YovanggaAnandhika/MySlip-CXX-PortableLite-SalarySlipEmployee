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
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QSvgRenderer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

LoginPage::LoginPage(ThemeMode mode, QWidget* parent) : QWidget(parent), mode_(mode) {
    setObjectName(u"LoginPage"_s);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top bar: minimalist icon-only buttons like Akuntaris (F7 Theme, F6 Local Config)
    auto* topBar = new QHBoxLayout();
    topBar->setContentsMargins(28, 22, 28, 0);
    topBar->setSpacing(14);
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
    formContainer->setFixedWidth(440);
    auto* cardLayout = new QVBoxLayout(formContainer);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(10);

    auto* logoLbl = new QLabel(formContainer);
    logoLbl->setFixedSize(56, 56);
    logoLbl->setAlignment(Qt::AlignCenter);
    logoLbl->setStyleSheet(u"background: transparent; border: none;"_s);
    {
        QPixmap pm(112, 112);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        QSvgRenderer renderer(u":/icons/app_logo.svg"_s);
        renderer.render(&p, QRectF(0, 0, 112, 112));
        pm.setDevicePixelRatio(2.0);
        logoLbl->setPixmap(pm);
    }

    auto* brandLbl = new QLabel(QStringLiteral(SALARYREPORT_BRAND_UPPER), formContainer);
    brandLbl->setAlignment(Qt::AlignCenter);
    brandLbl->setStyleSheet(u"font-size: 28px; font-weight: 900; letter-spacing: 2px; background: transparent;"_s);
    auto* subLbl = new QLabel(u"Payroll & Slip Terminal"_s, formContainer);
    subLbl->setObjectName(u"MutedLbl"_s);
    subLbl->setAlignment(Qt::AlignCenter);
    subLbl->setStyleSheet(u"font-size: 13px; font-weight: 500;"_s);
    cardLayout->addWidget(logoLbl, 0, Qt::AlignCenter);
    cardLayout->addSpacing(4);
    cardLayout->addWidget(brandLbl);
    cardLayout->addWidget(subLbl);
    cardLayout->addSpacing(18);

    auto* userLbl = new QLabel(u"USERNAME ATAU EMAIL"_s, formContainer);
    userLbl->setObjectName(u"FormFieldLabel"_s);
    cardLayout->addWidget(userLbl);

    usernameEdit_ = new QLineEdit(formContainer);
    usernameEdit_->setFixedHeight(50);
    usernameEdit_->setClearButtonEnabled(true);
    usernameEdit_->setPlaceholderText(u"Username atau email"_s);
    usernameEdit_->setStyleSheet(
        u"QLineEdit { min-height: 48px; max-height: 50px; font-size: 14px; padding: 0px 14px; border-radius: 10px; }"_s);
    connect(usernameEdit_, &QLineEdit::returnPressed, this, [this]() { passwordEdit_->setFocus(); });
    cardLayout->addWidget(usernameEdit_);

    cardLayout->addSpacing(6);
    auto* passLbl = new QLabel(u"PASSWORD"_s, formContainer);
    passLbl->setObjectName(u"FormFieldLabel"_s);
    cardLayout->addWidget(passLbl);

    passwordEdit_ = new QLineEdit(formContainer);
    passwordEdit_->setFixedHeight(50);
    passwordEdit_->setPlaceholderText(u"Password"_s);
    passwordEdit_->setStyleSheet(
        u"QLineEdit { min-height: 48px; max-height: 50px; font-size: 14px; padding: 0px 14px; border-radius: 10px; }"_s);
    attachPasswordToggle(passwordEdit_);
    connect(passwordEdit_, &QLineEdit::returnPressed, this, &LoginPage::onLoginClicked);
    cardLayout->addWidget(passwordEdit_);

    errorLbl_ = new QLabel(formContainer);
    errorLbl_->setWordWrap(true);
    errorLbl_->setAlignment(Qt::AlignCenter);
    errorLbl_->setStyleSheet(u"color: #EF4444; font-size: 12.5px; font-weight: 600; background: transparent;"_s);
    errorLbl_->hide();
    cardLayout->addWidget(errorLbl_);

    auto* centerRow = new QHBoxLayout();
    centerRow->addStretch(1);
    centerRow->addWidget(formContainer);
    centerRow->addStretch(1);
    root->addLayout(centerRow);

    root->addStretch(1);

    loginBtn_ = new QPushButton(u"Masuk"_s, this);
    loginBtn_->setObjectName(u"PrimaryBtn"_s);
    loginBtn_->setFixedHeight(54);
    loginBtn_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    loginBtn_->setCursor(Qt::PointingHandCursor);
    loginBtn_->setStyleSheet(
        u"QPushButton#PrimaryBtn { min-height: 54px; max-height: 54px; border: none; border-radius: 0px; "
        "font-size: 14.5px; font-weight: 700; letter-spacing: 0.4px; }"_s);
    connect(loginBtn_, &QPushButton::clicked, this, &LoginPage::onLoginClicked);
    root->addWidget(loginBtn_);

    drawer_ = new LocalConfigDrawer(mode_, this);
    auto toggleDrawer = [this]() {
        if (drawer_->isOpen()) {
            drawer_->closeDrawer();
        } else {
            drawer_->openDrawer();
        }
    };
    connect(configBtn_, &QPushButton::clicked, this, toggleDrawer);
    auto* f6 = new QShortcut(QKeySequence(Qt::Key_F6), this);
    f6->setContext(Qt::WidgetWithChildrenShortcut);
    connect(f6, &QShortcut::activated, this, toggleDrawer);
    connect(drawer_, &LocalConfigDrawer::databaseReady, this, &LoginPage::refreshDbStatus);
    connect(drawer_, &LocalConfigDrawer::migrateFreshCompleted, this, &LoginPage::migrateFreshRequested);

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
    if (drawer_) drawer_->refreshState();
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
