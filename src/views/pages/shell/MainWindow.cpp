#include "views/pages/shell/MainWindow.h"

#include "database/DatabaseManager.h"
#include "database/LocalDbConfig.h"
#include "database/MigrationRunner.h"
#include "modules/auth/AuthService.h"
#include "views/pages/auth/InitialSetupPage.h"
#include "views/pages/auth/LoginPage.h"
#include "views/pages/workspace/SalaryWorkspacePage.h"

#include <QApplication>
#include <QFile>
#include <QKeyEvent>
#include <QSettings>
#include <QStackedWidget>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral(SALARYREPORT_APP_NAME " — " SALARYREPORT_APP_SUBTITLE));
    resize(1340, 840);

    QSettings settings(u"DKA"_s, u"SALARYREPORT"_s);
    mode_ = (settings.value(u"ui/theme_v2"_s, u"light"_s).toString() == u"dark"_s) ? ThemeMode::Dark : ThemeMode::Light;

    stack_ = new QStackedWidget(this);
    setCentralWidget(stack_);

    loginPage_ = new LoginPage(mode_, stack_);
    initialSetupPage_ = new InitialSetupPage(stack_);
    workspacePage_ = new SalaryWorkspacePage(mode_, stack_);

    stack_->addWidget(loginPage_);
    stack_->addWidget(initialSetupPage_);
    stack_->addWidget(workspacePage_);

    applyTheme(mode_);
    tryAutoOpenDatabase();

    connect(loginPage_, &LoginPage::themeToggleRequested, this, &MainWindow::toggleTheme);
    connect(workspacePage_, &SalaryWorkspacePage::themeToggleRequested, this, &MainWindow::toggleTheme);

    connect(loginPage_, &LoginPage::initialSetupRequested, this, [this]() {
        initialSetupPage_->refreshFromConfig();
        stack_->setCurrentWidget(initialSetupPage_);
    });

    connect(initialSetupPage_, &InitialSetupPage::setupCompleted, this, [this]() {
        loginPage_->refreshDbStatus();
        loginPage_->resetForm();
        stack_->setCurrentWidget(loginPage_);
    });

    connect(loginPage_, &LoginPage::migrateFreshRequested, this, [this]() {
        initialSetupPage_->refreshFromConfig();
        stack_->setCurrentWidget(initialSetupPage_);
    });

    connect(loginPage_, &LoginPage::loginSucceeded, this, [this](const modules::auth::SessionRecord& session) {
        workspacePage_->refreshContext(session);
        stack_->setCurrentWidget(workspacePage_);
        showMaximized();
    });

    connect(workspacePage_, &SalaryWorkspacePage::logoutRequested, this, [this]() {
        modules::auth::AuthService().logout();
        if (isMaximized()) showNormal();
        resize(1340, 840);
        loginPage_->resetForm();
        stack_->setCurrentWidget(loginPage_);
    });

    // Startup routing: if DB not configured or failed to open, show InitialSetupPage first
    if (!database::DatabaseManager::instance().isOpen()) {
        initialSetupPage_->refreshFromConfig();
        stack_->setCurrentWidget(initialSetupPage_);
    } else if (database::MigrationRunner::isInitialSetupDone()) {
        modules::auth::SessionRecord sess;
        if (modules::auth::AuthService().restoreSavedSession(sess)) {
            workspacePage_->refreshContext(sess);
            stack_->setCurrentWidget(workspacePage_);
            showMaximized();
        }
    }
}

void MainWindow::tryAutoOpenDatabase() {
    const auto cfg = database::LocalDbConfig::load();
    if (cfg.isConfigured() && QFile::exists(cfg.sqlitePath)) {
        const auto res = database::DatabaseManager::instance().open(cfg.sqlitePath, cfg.passphrase);
        if (res.ok && cfg.autoMigrate) {
            database::MigrationRunner::runMigrations();
        }
    }
    loginPage_->refreshDbStatus();
}

void MainWindow::applyTheme(ThemeMode mode) {
    mode_ = mode;
    qApp->setProperty("activeThemeMode", static_cast<int>(mode_));
    qApp->setPalette(SalaryTheme::appPalette(mode_));
    qApp->setStyleSheet(SalaryTheme::buildStylesheet(mode_));
    loginPage_->setThemeMode(mode_);
    initialSetupPage_->setThemeMode(mode_);
    workspacePage_->setThemeMode(mode_);
}

void MainWindow::toggleTheme() {
    const ThemeMode next = (mode_ == ThemeMode::Dark) ? ThemeMode::Light : ThemeMode::Dark;
    QSettings settings(u"DKA"_s, u"SALARYREPORT"_s);
    settings.setValue(u"ui/theme_v2"_s, next == ThemeMode::Light ? u"light"_s : u"dark"_s);
    applyTheme(next);
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (event->matches(QKeySequence::Close) && stack_->currentWidget() == workspacePage_) {
        workspacePage_->handleCloseActiveTab();
        return;
    }
    if (event->key() == Qt::Key_F7) {
        toggleTheme();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

} // namespace salaryreport::views
