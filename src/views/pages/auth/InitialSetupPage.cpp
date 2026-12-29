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
    formContainer->setFixedWidth(400);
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

    auto* sub = new QLabel(u"Atur lokasi database terenkripsi & passphrase (one-way)"_s, formContainer);
    sub->setObjectName(u"MutedLbl"_s);
    sub->setWordWrap(true);
    sub->setAlignment(Qt::AlignCenter);

    form->addWidget(logoLbl, 0, Qt::AlignCenter);
    form->addSpacing(4);
    form->addWidget(title);
    form->addWidget(sub);
    form->addSpacing(18);

    auto* lblPath = new QLabel(u"LOKASI DATABASE (.DB)"_s, formContainer);
    lblPath->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPath);

    auto* dbRow = new QHBoxLayout();
    dbRow->setSpacing(6);
    dbPathEdit_ = new QLineEdit(formContainer);
    dbPathEdit_->setFixedHeight(38);
    dbPathEdit_->setPlaceholderText(u"/path/to/myslip.db"_s);
    auto* browseBtn = new QPushButton(u"Pilih"_s, formContainer);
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
    form->addLayout(dbRow);
    form->addSpacing(8);

    auto* lblPass = new QLabel(u"PASSPHRASE ENKRIPSI *"_s, formContainer);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPass);

    dbPassEdit_ = new QLineEdit(formContainer);
    dbPassEdit_->setFixedHeight(38);
    dbPassEdit_->setPlaceholderText(u"Minimal 4 karakter (wajib)"_s);
    attachPasswordToggle(dbPassEdit_);
    form->addWidget(dbPassEdit_);
    form->addSpacing(8);

    auto* lblConfirm = new QLabel(u"KONFIRMASI PASSPHRASE *"_s, formContainer);
    lblConfirm->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblConfirm);

    dbPassConfirmEdit_ = new QLineEdit(formContainer);
    dbPassConfirmEdit_->setFixedHeight(38);
    dbPassConfirmEdit_->setPlaceholderText(u"Ulangi passphrase..."_s);
    attachPasswordToggle(dbPassConfirmEdit_);
    form->addWidget(dbPassConfirmEdit_);
    form->addSpacing(10);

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
    form->addSpacing(8);

    submitBtn_ = new QPushButton(u"Setup & Migrasi Database"_s, formContainer);
    submitBtn_->setObjectName(u"PrimaryBtn"_s);
    submitBtn_->setFixedHeight(40);
    submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_, &QPushButton::clicked, this, &InitialSetupPage::onCreateSetup);
    connect(dbPassConfirmEdit_, &QLineEdit::returnPressed, this, &InitialSetupPage::onCreateSetup);
    form->addWidget(submitBtn_);

    centerRow->addWidget(formContainer);
    centerRow->addStretch(1);
    root->addLayout(centerRow);
    root->addStretch(1);

    refreshFromConfig();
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
}

void InitialSetupPage::onCreateSetup() {
    errorLbl_->setVisible(false);
    const QString dbPath = dbPathEdit_->text().trimmed();
    const QString pass = dbPassEdit_->text();
    const QString confirm = dbPassConfirmEdit_->text();

    if (dbPath.isEmpty()) {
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
            if (!res.ok) {
                errorLbl_->setText(res.error);
                errorLbl_->setVisible(true);
                return;
            }
            emit setupCompleted();
        });
}

} // namespace salaryreport::views
