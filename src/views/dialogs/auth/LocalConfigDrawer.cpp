#include "views/dialogs/auth/LocalConfigDrawer.h"

#include "database/DatabaseManager.h"
#include "database/MigrationRunner.h"
#include "database/seeders/SeederRunner.h"
#include "views/dialogs/auth/SeederModeDialog.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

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
    header->setFixedHeight(68);
    auto* headRow = new QHBoxLayout(header);
    headRow->setContentsMargins(20, 14, 16, 8);
    headRow->setSpacing(10);

    auto* headText = new QVBoxLayout();
    headText->setSpacing(2);
    titleLbl_ = new QLabel(u"Konfigurasi SQLite"_s, header);
    titleLbl_->setStyleSheet(u"font-size: 16px; font-weight: 700;"_s);
    subLbl_ = new QLabel(u"Lokasi database SQLCipher & passphrase"_s, header);
    subLbl_->setObjectName(u"MutedLbl"_s);
    headText->addWidget(titleLbl_);
    headText->addWidget(subLbl_);

    closeBtn_ = new QPushButton(u"✕"_s, header);
    closeBtn_->setFixedSize(32, 32);
    closeBtn_->setCursor(Qt::PointingHandCursor);
    connect(closeBtn_, &QPushButton::clicked, this, &LocalConfigDrawer::closeDrawer);

    headRow->addLayout(headText, 1);
    headRow->addWidget(closeBtn_, 0, Qt::AlignTop);
    root->addWidget(header);

    // Scrollable body
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setObjectName(u"FormScroll"_s);
    auto* body = new QWidget(scroll);
    body->setObjectName(u"FormBody"_s);
    auto* form = new QVBoxLayout(body);
    form->setContentsMargins(20, 10, 20, 20);
    form->setSpacing(10);

    auto* lblPath = new QLabel(u"Path Database (.db)"_s, body);
    lblPath->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPath);

    auto* pathRow = new QHBoxLayout();
    pathRow->setSpacing(6);
    sqlitePathEdit_ = new QLineEdit(body);
    sqlitePathEdit_->setFixedHeight(34);
    sqlitePathEdit_->setPlaceholderText(u"/path/to/salaryreport_encrypted.db"_s);
    browseBtn_ = new QPushButton(u"Pilih"_s, body);
    browseBtn_->setFixedHeight(34);
    connect(browseBtn_, &QPushButton::clicked, this, &LocalConfigDrawer::onBrowseSqlite);
    pathRow->addWidget(sqlitePathEdit_, 1);
    pathRow->addWidget(browseBtn_);
    form->addLayout(pathRow);

    auto* lblPass = new QLabel(u"Passphrase Enkripsi"_s, body);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPass);

    passphraseEdit_ = new QLineEdit(body);
    passphraseEdit_->setFixedHeight(34);
    passphraseEdit_->setPlaceholderText(u"Masukkan passphrase..."_s);
    attachPasswordToggle(passphraseEdit_);
    form->addWidget(passphraseEdit_);

    testBtn_ = new QPushButton(u"Test Koneksi"_s, body);
    testBtn_->setFixedHeight(34);
    testBtn_->setCursor(Qt::PointingHandCursor);
    connect(testBtn_, &QPushButton::clicked, this, [this]() { onTestAndSave(false); });
    form->addWidget(testBtn_);

    statusLbl_ = new QLabel(body);
    statusLbl_->setWordWrap(true);
    form->addWidget(statusLbl_);

    form->addStretch(1);
    scroll->setWidget(body);
    root->addWidget(scroll, 1);

    // Edge-to-edge bottom action bars (Akuntaris pattern)
    auto* dbActionRow = new QHBoxLayout();
    dbActionRow->setContentsMargins(0, 0, 0, 0);
    dbActionRow->setSpacing(0);

    migrateBtn_ = new QPushButton(u"Migrasi DB"_s, this);
    migrateBtn_->setCursor(Qt::PointingHandCursor);
    connect(migrateBtn_, &QPushButton::clicked, this, [this]() {
        MigrateModeDialog dlg(theme_, this);
        if (dlg.exec() != QDialog::Accepted) return;
        onTestAndSave(false);
        if (!database::DatabaseManager::instance().isOpen()) return;
        if (dlg.selectedMode() == MigrateModeDialog::Mode::ResetAll) {
            const auto rr = database::MigrationRunner::rollbackAll();
            if (!rr.ok) {
                statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
                statusLbl_->setText(rr.error);
                return;
            }
        }
        const auto mr = database::MigrationRunner::runMigrations();
        if (!mr.ok) {
            statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
            statusLbl_->setText(mr.error);
            return;
        }
        statusLbl_->setStyleSheet(u"color: #16A34A; font-weight: 600;"_s);
        statusLbl_->setText(dlg.selectedMode() == MigrateModeDialog::Mode::ResetAll
                                ? u"Reset & migrasi ulang selesai (20 tabel)."_s
                                : u"Migrasi terbaru selesai."_s);
    });

    seedBtn_ = new QPushButton(u"Seeder"_s, this);
    seedBtn_->setCursor(Qt::PointingHandCursor);
    connect(seedBtn_, &QPushButton::clicked, this, [this]() {
        SeederModeDialog dlg(theme_, this);
        if (dlg.exec() != QDialog::Accepted) return;
        onTestAndSave(true);
        if (!database::DatabaseManager::instance().isOpen()) return;
        const bool isDemo = (dlg.selectedMode() == SeederModeDialog::Mode::Demo);
        const auto sr = isDemo ? database::seeders::SeederRunner::seedDemo()
                               : database::seeders::SeederRunner::seedBase();
        if (!sr.ok) {
            statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
            statusLbl_->setText(sr.error);
            return;
        }
        statusLbl_->setStyleSheet(u"color: #16A34A; font-weight: 600;"_s);
        const QString msg = isDemo
                                ? u"Full Demo Seeder selesai! 40 karyawan, 2 batch gaji (80 slip), & SMTP demo terisi.\nLogin: admin / admin123"_s
                                : u"Base Seeder selesai!\nLogin: admin / admin123"_s;
        statusLbl_->setText(isDemo ? u"Seeder Full Demo selesai (40 karyawan)."_s : u"Seeder Base selesai."_s);
        FramelessModalDialog::notice(u"Seeder Berhasil"_s, msg, theme_, this);
    });

    dbActionRow->addWidget(migrateBtn_, 1);
    dbActionRow->addWidget(seedBtn_, 1);
    root->addLayout(dbActionRow);

    saveBtn_ = new QPushButton(u"SIMPAN && TUTUP"_s, this);
    saveBtn_->setObjectName(u"PayButton"_s);
    saveBtn_->setFixedHeight(44);
    saveBtn_->setCursor(Qt::PointingHandCursor);
    connect(saveBtn_, &QPushButton::clicked, this, [this]() {
        onTestAndSave(true);
        if (database::DatabaseManager::instance().isOpen()) {
            closeDrawer();
        }
    });
    root->addWidget(saveBtn_);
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

void LocalConfigDrawer::loadFromSettings() {
    const auto cfg = database::LocalDbConfig::load();
    sqlitePathEdit_->setText(cfg.sqlitePath);
    passphraseEdit_->setText(cfg.passphrase);
    statusLbl_->clear();
}

void LocalConfigDrawer::onBrowseSqlite() {
    const QString path = QFileDialog::getSaveFileName(
        this, u"Pilih File SQLite Terenkripsi"_s, sqlitePathEdit_->text(),
        u"SQLite Database (*.db *.sqlite);;All Files (*)"_s, nullptr, QFileDialog::DontConfirmOverwrite);
    if (!path.isEmpty()) {
        sqlitePathEdit_->setText(path);
    }
}

void LocalConfigDrawer::onTestAndSave(bool runMigrate) {
    database::LocalDbConfig cfg;
    cfg.sqlitePath = sqlitePathEdit_->text().trimmed();
    cfg.passphrase = passphraseEdit_->text();

    const auto openRes = database::DatabaseManager::instance().open(cfg.sqlitePath, cfg.passphrase);
    if (!openRes.ok) {
        statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
        statusLbl_->setText(openRes.error);
        return;
    }

    if (runMigrate) {
        const auto migRes = database::MigrationRunner::runMigrations();
        if (!migRes.ok) {
            statusLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
            statusLbl_->setText(migRes.error);
            return;
        }
    }

    database::LocalDbConfig::save(cfg);
    statusLbl_->setStyleSheet(u"color: #16A34A; font-weight: 600;"_s);
    statusLbl_->setText(runMigrate ? u"Terkoneksi & migrasi selesai."_s : u"Koneksi berhasil."_s);
    emit saved(cfg);
    emit databaseReady();
}

void LocalConfigDrawer::openDrawer() {
    if (!parentWidget() || isOpen_) return;
    loadFromSettings();
    applyTheme();
    const QRect pr = parentWidget()->rect();
    if (overlay_) {
        overlay_->setGeometry(pr);
        overlay_->show();
        overlay_->raise();
    }
    setGeometry(pr.width(), 0, width(), pr.height());
    show();
    raise();

    slideAnim_ = new QPropertyAnimation(this, "geometry", this);
    slideAnim_->setDuration(220);
    slideAnim_->setStartValue(QRect(pr.width(), 0, width(), pr.height()));
    slideAnim_->setEndValue(QRect(pr.width() - width(), 0, width(), pr.height()));
    slideAnim_->start(QAbstractAnimation::DeleteWhenStopped);
    isOpen_ = true;
    setFocus();
}

void LocalConfigDrawer::closeDrawer() {
    if (!parentWidget() || !isOpen_) return;
    isOpen_ = false;
    if (overlay_) overlay_->hide();

    const QRect pr = parentWidget()->rect();
    slideAnim_ = new QPropertyAnimation(this, "geometry", this);
    slideAnim_->setDuration(180);
    slideAnim_->setStartValue(geometry());
    slideAnim_->setEndValue(QRect(pr.width(), 0, width(), pr.height()));
    connect(slideAnim_, &QPropertyAnimation::finished, this, [this]() {
        hide();
        emit closed();
    });
    slideAnim_->start(QAbstractAnimation::DeleteWhenStopped);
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
