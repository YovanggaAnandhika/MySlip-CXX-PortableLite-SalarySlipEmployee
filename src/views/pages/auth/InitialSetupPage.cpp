#include "views/pages/auth/InitialSetupPage.h"

#include "core/async/AsyncTaskRunner.h"
#include "database/DatabaseManager.h"
#include "database/LocalDbConfig.h"
#include "database/MigrationRunner.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QSvgRenderer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

InitialSetupPage::InitialSetupPage(QWidget* parent) : QWidget(parent) {
    setObjectName(u"InitialSetupPage"_s);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->addStretch(1);

    auto* centerRow = new QHBoxLayout();
    centerRow->addStretch(1);

    auto* formContainer = new QWidget(this);
    formContainer->setFixedWidth(420);
    auto* form = new QVBoxLayout(formContainer);
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(6);

    auto* logoLbl = new QLabel(formContainer);
    logoLbl->setFixedSize(48, 48);
    logoLbl->setAlignment(Qt::AlignCenter);
    {
        QPixmap pm(96, 96);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        QSvgRenderer renderer(u":/icons/app_logo.svg"_s);
        renderer.render(&p, QRectF(0, 0, 96, 96));
        pm.setDevicePixelRatio(2.0);
        logoLbl->setPixmap(pm);
    }

    auto* title = new QLabel(u"Setup Awal %1"_s.arg(QStringLiteral(SALARYREPORT_APP_NAME)), formContainer);
    title->setStyleSheet(u"font-size: 22px; font-weight: 800; letter-spacing: 0.8px;"_s);
    title->setAlignment(Qt::AlignCenter);

    auto* sub = new QLabel(u"Konfigurasi awal database terenkripsi SQLCipher"_s, formContainer);
    sub->setObjectName(u"MutedLbl"_s);
    sub->setWordWrap(true);
    sub->setAlignment(Qt::AlignCenter);

    form->addWidget(logoLbl, 0, Qt::AlignCenter);
    form->addSpacing(4);
    form->addWidget(title);
    form->addWidget(sub);
    form->addSpacing(14);

    // Stepper header
    auto* stepperRow = new QHBoxLayout();
    stepperRow->setSpacing(8);
    step1Badge_ = new QLabel(u"1. Lokasi Database"_s, formContainer);
    step1Badge_->setAlignment(Qt::AlignCenter);
    step1Badge_->setFixedHeight(30);
    auto* arrowLbl = new QLabel(u"→"_s, formContainer);
    arrowLbl->setObjectName(u"MutedLbl"_s);
    arrowLbl->setAlignment(Qt::AlignCenter);
    step2Badge_ = new QLabel(u"2. Passphrase"_s, formContainer);
    step2Badge_->setAlignment(Qt::AlignCenter);
    step2Badge_->setFixedHeight(30);
    stepperRow->addWidget(step1Badge_, 1);
    stepperRow->addWidget(arrowLbl);
    stepperRow->addWidget(step2Badge_, 1);
    form->addLayout(stepperRow);
    form->addSpacing(16);

    stepStack_ = new QStackedWidget(formContainer);

    // Step 1: Database Location
    auto* page1 = new QWidget(stepStack_);
    auto* p1Lay = new QVBoxLayout(page1);
    p1Lay->setContentsMargins(0, 0, 0, 0);
    p1Lay->setSpacing(8);

    auto* lblPath = new QLabel(u"LOKASI DATABASE (.DB)"_s, page1);
    lblPath->setObjectName(u"FormFieldLabel"_s);
    p1Lay->addWidget(lblPath);

    auto* dbRow = new QHBoxLayout();
    dbRow->setSpacing(6);
    dbPathEdit_ = new QLineEdit(page1);
    dbPathEdit_->setFixedHeight(38);
    dbPathEdit_->setPlaceholderText(u"/path/to/myslip.db"_s);
    auto* browseBtn = new QPushButton(u"Pilih"_s, page1);
    browseBtn->setFixedHeight(38);
    browseBtn->setCursor(Qt::PointingHandCursor);
    connect(browseBtn, &QPushButton::clicked, this, [this]() {
        const QString p = QFileDialog::getSaveFileName(this, u"Lokasi Database SQLCipher"_s, dbPathEdit_->text(),
                                                       u"SQLite Database (*.db *.sqlite)"_s, nullptr,
                                                       QFileDialog::DontConfirmOverwrite);
        if (!p.isEmpty()) dbPathEdit_->setText(p);
    });
    dbRow->addWidget(dbPathEdit_, 1);
    dbRow->addWidget(browseBtn);
    p1Lay->addLayout(dbRow);

    auto* pathHint = new QLabel(u"Default menggunakan AppData sistem dan dapat disesuaikan."_s, page1);
    pathHint->setObjectName(u"MutedLbl"_s);
    pathHint->setWordWrap(true);
    p1Lay->addWidget(pathHint);
    p1Lay->addSpacing(12);

    nextBtn_ = new QPushButton(u"Lanjut"_s, page1);
    nextBtn_->setObjectName(u"PrimaryBtn"_s);
    nextBtn_->setFixedHeight(40);
    nextBtn_->setCursor(Qt::PointingHandCursor);
    connect(nextBtn_, &QPushButton::clicked, this, &InitialSetupPage::onNextFromPath);
    connect(dbPathEdit_, &QLineEdit::returnPressed, this, &InitialSetupPage::onNextFromPath);
    p1Lay->addWidget(nextBtn_);
    p1Lay->addStretch(1);
    stepStack_->addWidget(page1);

    // Step 2: One-Way Passphrase
    auto* page2 = new QWidget(stepStack_);
    auto* p2Lay = new QVBoxLayout(page2);
    p2Lay->setContentsMargins(0, 0, 0, 0);
    p2Lay->setSpacing(8);

    auto* lblPass = new QLabel(u"PASSPHRASE ENKRIPSI *"_s, page2);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    p2Lay->addWidget(lblPass);

    dbPassEdit_ = new QLineEdit(page2);
    dbPassEdit_->setFixedHeight(38);
    dbPassEdit_->setPlaceholderText(u"Minimal 4 karakter (wajib)"_s);
    attachPasswordToggle(dbPassEdit_);
    p2Lay->addWidget(dbPassEdit_);

    auto* lblConfirm = new QLabel(u"KONFIRMASI PASSPHRASE *"_s, page2);
    lblConfirm->setObjectName(u"FormFieldLabel"_s);
    p2Lay->addWidget(lblConfirm);

    dbPassConfirmEdit_ = new QLineEdit(page2);
    dbPassConfirmEdit_->setFixedHeight(38);
    dbPassConfirmEdit_->setPlaceholderText(u"Ulangi passphrase..."_s);
    attachPasswordToggle(dbPassConfirmEdit_);
    p2Lay->addWidget(dbPassConfirmEdit_);

    auto* passHint = new QLabel(u"Passphrase bersifat one-way dan hanya diatur saat setup ini."_s, page2);
    passHint->setObjectName(u"MutedLbl"_s);
    passHint->setWordWrap(true);
    p2Lay->addWidget(passHint);
    p2Lay->addSpacing(8);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);
    backBtn_ = new QPushButton(u"Kembali"_s, page2);
    backBtn_->setFixedHeight(40);
    backBtn_->setCursor(Qt::PointingHandCursor);
    connect(backBtn_, &QPushButton::clicked, this, [this]() { goToStep(0); });

    submitBtn_ = new QPushButton(u"Setup & Migrasi"_s, page2);
    submitBtn_->setObjectName(u"PrimaryBtn"_s);
    submitBtn_->setFixedHeight(40);
    submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_, &QPushButton::clicked, this, &InitialSetupPage::onCreateSetup);
    connect(dbPassConfirmEdit_, &QLineEdit::returnPressed, this, &InitialSetupPage::onCreateSetup);

    btnRow->addWidget(backBtn_);
    btnRow->addWidget(submitBtn_, 1);
    p2Lay->addLayout(btnRow);
    p2Lay->addStretch(1);
    stepStack_->addWidget(page2);

    form->addWidget(stepStack_);

    progressBar_ = new QProgressBar(formContainer);
    progressBar_->setFixedHeight(6);
    progressBar_->setTextVisible(false);
    progressBar_->setVisible(false);
    form->addWidget(progressBar_);

    errorLbl_ = new QLabel(formContainer);
    errorLbl_->setWordWrap(true);
    errorLbl_->setAlignment(Qt::AlignCenter);
    errorLbl_->setStyleSheet(u"color: #EF4444; font-size: 12px; font-weight: 600;"_s);
    errorLbl_->setVisible(false);
    form->addWidget(errorLbl_);

    centerRow->addWidget(formContainer);
    centerRow->addStretch(1);
    root->addLayout(centerRow);
    root->addStretch(1);

    refreshFromConfig();
}

void InitialSetupPage::goToStep(int step) {
    errorLbl_->setVisible(false);
    stepStack_->setCurrentIndex(step);
    const QString activeStyle =
        u"background-color: rgba(37, 99, 235, 0.14); color: #3B82F6; border: 1px solid #2563EB; "
        "border-radius: 6px; font-size: 12px; font-weight: 700; padding: 0 10px;"_s;
    const QString doneStyle =
        u"background-color: rgba(22, 163, 74, 0.12); color: #16A34A; border: 1px solid #16A34A; "
        "border-radius: 6px; font-size: 12px; font-weight: 700; padding: 0 10px;"_s;
    const QString idleStyle =
        u"background: transparent; color: #94A3B8; border: 1px solid rgba(148, 163, 184, 0.35); "
        "border-radius: 6px; font-size: 12px; font-weight: 600; padding: 0 10px;"_s;

    if (step == 0) {
        step1Badge_->setStyleSheet(activeStyle);
        step2Badge_->setStyleSheet(idleStyle);
        dbPathEdit_->setFocus();
    } else {
        step1Badge_->setStyleSheet(doneStyle);
        step1Badge_->setText(u"1. Lokasi DB ✓"_s);
        step2Badge_->setStyleSheet(activeStyle);
        dbPassEdit_->setFocus();
    }
    if (step == 0) step1Badge_->setText(u"1. Lokasi Database"_s);
}

void InitialSetupPage::refreshFromConfig() {
    const auto cfg = database::LocalDbConfig::load();
    dbPathEdit_->setText(cfg.sqlitePath.trimmed().isEmpty() ? database::LocalDbConfig::defaultDbPath()
                                                            : cfg.sqlitePath);
    dbPassEdit_->clear();
    dbPassConfirmEdit_->clear();
    errorLbl_->clear();
    errorLbl_->setVisible(false);
    progressBar_->setVisible(false);
    if (submitBtn_) submitBtn_->setEnabled(true);
    if (backBtn_) backBtn_->setEnabled(true);
    goToStep(0);
}

void InitialSetupPage::onNextFromPath() {
    errorLbl_->setVisible(false);
    if (dbPathEdit_->text().trimmed().isEmpty()) {
        errorLbl_->setText(u"Lokasi database tidak boleh kosong."_s);
        errorLbl_->setVisible(true);
        return;
    }
    goToStep(1);
}

void InitialSetupPage::onCreateSetup() {
    errorLbl_->setVisible(false);
    const QString dbPath = dbPathEdit_->text().trimmed();
    const QString pass = dbPassEdit_->text();
    const QString confirm = dbPassConfirmEdit_->text();

    if (dbPath.isEmpty()) {
        goToStep(0);
        errorLbl_->setText(u"Lokasi database tidak boleh kosong."_s);
        errorLbl_->setVisible(true);
        return;
    }
    if (pass.size() < 4) {
        errorLbl_->setText(u"Passphrase wajib diisi minimal 4 karakter."_s);
        errorLbl_->setVisible(true);
        return;
    }
    if (pass != confirm) {
        errorLbl_->setText(u"Konfirmasi passphrase tidak sama."_s);
        errorLbl_->setVisible(true);
        return;
    }

    submitBtn_->setEnabled(false);
    backBtn_->setEnabled(false);
    progressBar_->setRange(0, 0);
    progressBar_->setVisible(true);

    core::AsyncTaskRunner::run(
        this,
        [dbPath, pass]() -> database::DbResult {
            auto& db = database::DatabaseManager::instance();
            const auto openRes = db.open(dbPath, pass);
            if (!openRes.ok) return openRes;

            const auto migRes = database::MigrationRunner::runMigrations();
            if (!migRes.ok) return migRes;

            database::LocalDbConfig cfg;
            cfg.sqlitePath = dbPath;
            cfg.passphrase = pass;
            cfg.autoMigrate = true;
            database::LocalDbConfig::save(cfg);
            return {true, {}};
        },
        [this](const database::DbResult& res) {
            progressBar_->setVisible(false);
            submitBtn_->setEnabled(true);
            backBtn_->setEnabled(true);
            if (!res.ok) {
                errorLbl_->setText(res.error);
                errorLbl_->setVisible(true);
                return;
            }
            emit setupCompleted();
        });
}

} // namespace salaryreport::views
