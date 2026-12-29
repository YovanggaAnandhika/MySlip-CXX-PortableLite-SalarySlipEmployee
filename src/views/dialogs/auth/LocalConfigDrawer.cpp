#include "views/dialogs/auth/LocalConfigDrawer.h"

#include "database/DatabaseManager.h"
#include "database/MigrationRunner.h"
#include "database/seeders/SeederRunner.h"
#include "views/dialogs/auth/DbPassphraseDialog.h"
#include "views/dialogs/auth/MigrateModeDialog.h"
#include "views/dialogs/auth/SeederModeDialog.h"
#include "views/dialogs/auth/SuperAdminSeedDialog.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <sqlite3.h>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

LocalConfigDrawer::LocalConfigDrawer(ThemeMode initialTheme, QWidget* parent)
    : QWidget(parent), theme_(initialTheme) {
    setObjectName(u"LocalConfigDrawer"_s);
    setAttribute(Qt::WA_StyledBackground, true);
    setAutoFillBackground(true);
    setFixedWidth(400);
    setVisible(false);
    setFocusPolicy(Qt::StrongFocus);
    if (parent) {
        parent->installEventFilter(this);
        overlay_ = new QWidget(parent);
        overlay_->setVisible(false);
        overlay_->setStyleSheet(u"background-color: rgba(0, 0, 0, 0.42);"_s);
        overlay_->installEventFilter(this);
    }
    setupUi();
    applyTheme();
}

void LocalConfigDrawer::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Header
    auto* header = new QWidget(this);
    header->setObjectName(u"DrawerHeader"_s);
    header->setAttribute(Qt::WA_StyledBackground, true);
    header->setFixedHeight(72);
    auto* headRow = new QHBoxLayout(header);
    headRow->setContentsMargins(24, 14, 18, 14);
    headRow->setSpacing(12);

    auto* headText = new QVBoxLayout();
    headText->setContentsMargins(0, 0, 0, 0);
    headText->setSpacing(3);
    titleLbl_ = new QLabel(u"Konfigurasi Database"_s, header);
    titleLbl_->setStyleSheet(u"font-size: 16px; font-weight: 700;"_s);
    subLbl_ = new QLabel(u"Lokasi database, migrasi, dan seeder"_s, header);
    subLbl_->setObjectName(u"MutedLbl"_s);
    headText->addStretch(1);
    headText->addWidget(titleLbl_);
    headText->addWidget(subLbl_);
    headText->addStretch(1);

    closeBtn_ = new QPushButton(u"✕"_s, header);
    closeBtn_->setFixedSize(32, 32);
    closeBtn_->setCursor(Qt::PointingHandCursor);
    connect(closeBtn_, &QPushButton::clicked, this, &LocalConfigDrawer::closeDrawer);

    headRow->addLayout(headText, 1);
    headRow->addWidget(closeBtn_, 0, Qt::AlignVCenter);
    root->addWidget(header);

    // Scrollable body (Text-only DB location, no passphrase)
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setObjectName(u"FormScroll"_s);
    auto* body = new QWidget(scroll);
    body->setObjectName(u"FormBody"_s);
    auto* form = new QVBoxLayout(body);
    form->setContentsMargins(24, 20, 24, 20);
    form->setSpacing(12);

    auto* lblPath = new QLabel(u"LOKASI DATABASE"_s, body);
    lblPath->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPath);

    dbPathValueLbl_ = new QLabel(body);
    dbPathValueLbl_->setWordWrap(true);
    dbPathValueLbl_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    dbPathValueLbl_->setStyleSheet(u"font-size: 13px; font-weight: 600;"_s);
    form->addWidget(dbPathValueLbl_);

    auto* noteLbl = new QLabel(
        u"Password database hanya diatur saat setup awal dan tidak ditampilkan ulang."_s, body);
    noteLbl->setObjectName(u"MutedLbl"_s);
    noteLbl->setWordWrap(true);
    form->addWidget(noteLbl);

    chooseDbBtn_ = new QPushButton(u"Pilih DB Lain"_s, body);
    chooseDbBtn_->setObjectName(u"PilihDbLainBtn"_s);
    chooseDbBtn_->setFixedHeight(38);
    chooseDbBtn_->setCursor(Qt::PointingHandCursor);
    connect(chooseDbBtn_, &QPushButton::clicked, this, [this]() {
        const QString currentPath = database::LocalDbConfig::load().sqlitePath;
        const QString selected = QFileDialog::getOpenFileName(
            this, u"Pilih File Database"_s, currentPath);
        if (selected.isEmpty()) return;

        DbPassphraseDialog passDlg(selected, theme_, this);
        if (passDlg.exec() != QDialog::Accepted) return;

        const QString pass = passDlg.passphrase();
        const auto prevCfg = database::LocalDbConfig::load();
        const bool wasOpen = database::DatabaseManager::instance().isOpen();

        const auto openRes = database::DatabaseManager::instance().open(selected, pass);
        if (!openRes.ok) {
            if (wasOpen && prevCfg.isConfigured()) {
                database::DatabaseManager::instance().open(prevCfg.sqlitePath, prevCfg.passphrase);
            }
            statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
            statusLbl_->setText(u"Passphrase salah atau file database tidak valid."_s);
            FramelessModalDialog::notice(u"Gagal Membuka Database"_s, openRes.error, theme_, this);
            return;
        }

        const auto migRes = database::MigrationRunner::runMigrations();
        if (!migRes.ok) {
            statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
            statusLbl_->setText(migRes.error);
            FramelessModalDialog::notice(u"Migrasi Database Gagal"_s, migRes.error, theme_, this);
            return;
        }

        database::LocalDbConfig nextCfg;
        nextCfg.sqlitePath = selected;
        nextCfg.passphrase = pass;
        nextCfg.autoMigrate = true;
        database::LocalDbConfig::save(nextCfg);

        dbPathValueLbl_->setText(selected);
        updateSeederVisibility();
        statusLbl_->setStyleSheet(u"color: #16A34A; font-weight: 600;"_s);
        statusLbl_->setText(u"Database berhasil dibuka."_s);
        emit databaseReady();
    });
    form->addWidget(chooseDbBtn_);

    statusLbl_ = new QLabel(body);
    statusLbl_->setWordWrap(true);
    form->addWidget(statusLbl_);

    form->addStretch(1);
    scroll->setWidget(body);
    root->addWidget(scroll, 1);

    // Edge-to-edge bottom action bars
    auto* dbActionRow = new QHBoxLayout();
    dbActionRow->setContentsMargins(0, 0, 0, 0);
    dbActionRow->setSpacing(0);

    migrateBtn_ = new QPushButton(u"Migrasi DB"_s, this);
    migrateBtn_->setCursor(Qt::PointingHandCursor);
    connect(migrateBtn_, &QPushButton::clicked, this, [this]() {
        MigrateModeDialog dlg(theme_, this);
        if (dlg.exec() != QDialog::Accepted) return;

        if (dlg.selectedMode() == MigrateModeDialog::Mode::Latest) {
            if (!database::DatabaseManager::instance().isOpen()) {
                statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
                statusLbl_->setText(u"Database belum terbuka."_s);
                return;
            }
            const auto mr = database::MigrationRunner::runMigrations();
            if (!mr.ok) {
                statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
                statusLbl_->setText(mr.error);
                return;
            }
            statusLbl_->setStyleSheet(u"color: #16A34A; font-weight: 600;"_s);
            statusLbl_->setText(u"Migrasi terbaru selesai dijalankan dengan aman."_s);
            emit databaseReady();
            return;
        }

        const bool ok = FramelessModalDialog::confirm(
            u"Peringatan Migrate Fresh"_s,
            u"Seluruh file database akan dihapus bersih permanen dan aplikasi akan kembali ke Setup Awal. Lanjutkan?"_s,
            theme_, this, true);
        if (!ok) return;

        const QString dbPath = database::LocalDbConfig::load().sqlitePath;
        database::DatabaseManager::instance().close();
        if (!dbPath.isEmpty()) {
            QFile::remove(dbPath);
            QFile::remove(dbPath + u"-wal"_s);
            QFile::remove(dbPath + u"-shm"_s);
        }
        database::LocalDbConfig::clear();
        closeDrawer();
        emit migrateFreshCompleted();
    });

    seedBtn_ = new QPushButton(u"Seeder"_s, this);
    seedBtn_->setCursor(Qt::PointingHandCursor);
    connect(seedBtn_, &QPushButton::clicked, this, [this]() {
        SeederModeDialog dlg(theme_, this);
        if (dlg.exec() != QDialog::Accepted) return;
        if (!database::DatabaseManager::instance().isOpen()) {
            statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
            statusLbl_->setText(u"Database belum terbuka."_s);
            return;
        }
        SuperAdminSeedDialog credDlg(theme_, this);
        if (credDlg.exec() != QDialog::Accepted) return;

        const bool isDemo = (dlg.selectedMode() == SeederModeDialog::Mode::Demo);
        const QString adminUser = credDlg.username();
        const QString adminPass = credDlg.password();
        const auto sr = isDemo ? database::seeders::SeederRunner::seedDemo(adminUser, adminPass)
                               : database::seeders::SeederRunner::seedBase(adminUser, adminPass);
        if (!sr.ok) {
            statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
            statusLbl_->setText(sr.error);
            return;
        }
        updateSeederVisibility();
        statusLbl_->setStyleSheet(u"color: #16A34A; font-weight: 600;"_s);
        const QString msg = isDemo
                                ? u"Full Demo Seeder selesai! 40 karyawan, 2 batch gaji (80 slip), & SMTP demo terisi.\nLogin: %1"_s
                                      .arg(adminUser)
                                : u"Base Seeder selesai!\nLogin: %1"_s.arg(adminUser);
        statusLbl_->setText(isDemo ? u"Seeder Full Demo selesai (40 karyawan)."_s : u"Seeder Base selesai."_s);
        FramelessModalDialog::notice(u"Seeder Berhasil"_s, msg, theme_, this);
        emit databaseReady();
    });

    dbActionRow->addWidget(migrateBtn_, 1);
    dbActionRow->addWidget(seedBtn_, 1);
    root->addLayout(dbActionRow);

    doneBtn_ = new QPushButton(u"TUTUP"_s, this);
    doneBtn_->setObjectName(u"PayButton"_s);
    doneBtn_->setFixedHeight(44);
    doneBtn_->setCursor(Qt::PointingHandCursor);
    connect(doneBtn_, &QPushButton::clicked, this, &LocalConfigDrawer::closeDrawer);
    root->addWidget(doneBtn_);
}

void LocalConfigDrawer::setThemeMode(ThemeMode mode) {
    theme_ = mode;
    applyTheme();
}

void LocalConfigDrawer::applyTheme() {
    const auto c = SalaryTheme::colors(theme_);
    setStyleSheet(u"QWidget#LocalConfigDrawer { background-color: %1; border-left: 1px solid %2; }"_s.arg(
        c.surface.name(), c.border.name()));

    closeBtn_->setStyleSheet(
        u"QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 6px; "
        "padding: 0px; font-size: 13px; font-weight: 700; }"
        "QPushButton:hover { background-color: %4; color: %5; }"_s.arg(c.surface.name(), c.textSecondary.name(),
                                                                        c.border.name(), c.surfaceHover.name(),
                                                                        c.textPrimary.name()));

    if (chooseDbBtn_) {
        chooseDbBtn_->setStyleSheet(
            u"QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 8px; "
            "font-size: 12.5px; font-weight: 600; padding: 0 14px; } "
            "QPushButton:hover { background-color: %4; border-color: %5; }"_s.arg(
                c.bgSecondary.name(), c.textPrimary.name(), c.border.name(), c.surfaceHover.name(),
                c.accent.name()));
    }

    const QString edgeBtn =
        u"QPushButton { background-color: %1; color: %2; border: none; border-top: 1px solid %3; "
        "border-radius: 0px; min-height: 42px; max-height: 42px; font-size: 12px; font-weight: 700; %4 }"
        "QPushButton:hover { background-color: %5; }"_s;
    migrateBtn_->setStyleSheet(edgeBtn.arg(c.bgSecondary.name(), c.textPrimary.name(), c.border.name(),
                                           u"border-right: 1px solid %1;"_s.arg(c.border.name()),
                                           c.surfaceHover.name()));
    seedBtn_->setStyleSheet(
        edgeBtn.arg(c.bgSecondary.name(), c.textPrimary.name(), c.border.name(), QString(), c.surfaceHover.name()));
}

void LocalConfigDrawer::refreshState() {
    loadFromSettings();
}

bool LocalConfigDrawer::hasSeededAccounts() const {
    if (!database::DatabaseManager::instance().isOpen()) return false;
    int cnt = 0;
    database::DatabaseManager::instance().query(u"SELECT count(*) FROM accounts;"_s, {},
                                                [&](sqlite3_stmt* s) { cnt = database::DatabaseManager::colInt(s, 0); });
    return cnt > 0;
}

void LocalConfigDrawer::updateSeederVisibility() {
    const bool alreadyInitialized = hasSeededAccounts() || database::MigrationRunner::isInitialSetupDone();
    if (seedBtn_) seedBtn_->setVisible(!alreadyInitialized);
}

void LocalConfigDrawer::loadFromSettings() {
    const auto cfg = database::LocalDbConfig::load();
    dbPathValueLbl_->setText(cfg.sqlitePath.isEmpty() ? u"Belum dikonfigurasi"_s : cfg.sqlitePath);
    statusLbl_->clear();
    updateSeederVisibility();
}

void LocalConfigDrawer::openDrawer() {
    if (!parentWidget() || isOpen_) return;
    isOpen_ = true;
    loadFromSettings();

    const QRect pr = parentWidget()->rect();
    if (overlay_) {
        overlay_->setGeometry(pr);
        overlay_->show();
        overlay_->raise();
    }

    setGeometry(pr.width(), 0, width(), pr.height());
    show();
    raise();

    if (!slideAnim_) {
        slideAnim_ = new QPropertyAnimation(this, "geometry", this);
        slideAnim_->setDuration(200);
        slideAnim_->setEasingCurve(QEasingCurve::OutCubic);
    }
    slideAnim_->stop();
    slideAnim_->setStartValue(QRect(pr.width(), 0, width(), pr.height()));
    slideAnim_->setEndValue(QRect(pr.width() - width(), 0, width(), pr.height()));
    slideAnim_->start();
    setFocus();
}

void LocalConfigDrawer::closeDrawer() {
    if (!parentWidget() || !isOpen_) return;
    isOpen_ = false;
    if (overlay_) overlay_->hide();

    const QRect pr = parentWidget()->rect();
    if (!slideAnim_) {
        hide();
        emit closed();
        return;
    }
    slideAnim_->stop();
    slideAnim_->setStartValue(geometry());
    slideAnim_->setEndValue(QRect(pr.width(), 0, width(), pr.height()));
    disconnect(slideAnim_, &QPropertyAnimation::finished, this, nullptr);
    connect(slideAnim_, &QPropertyAnimation::finished, this, [this]() {
        if (!isOpen_) {
            hide();
            emit closed();
        }
    });
    slideAnim_->start();
}

bool LocalConfigDrawer::eventFilter(QObject* watched, QEvent* event) {
    if (watched == overlay_ && event->type() == QEvent::MouseButtonPress) {
        closeDrawer();
        return true;
    }
    if (watched == parentWidget() && event->type() == QEvent::Resize && isOpen_) {
        const QRect pr = parentWidget()->rect();
        if (overlay_) overlay_->setGeometry(pr);
        setGeometry(pr.width() - width(), 0, width(), pr.height());
    }
    return QWidget::eventFilter(watched, event);
}

void LocalConfigDrawer::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape && isOpen_) {
        closeDrawer();
        return;
    }
    QWidget::keyPressEvent(event);
}

} // namespace salaryreport::views
