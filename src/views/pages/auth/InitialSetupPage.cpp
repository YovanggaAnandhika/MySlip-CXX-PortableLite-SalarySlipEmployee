#include "views/pages/auth/InitialSetupPage.h"

#include "core/crypto/PasswordHasher.h"
#include "database/DatabaseManager.h"
#include "database/LocalDbConfig.h"
#include "database/MigrationRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/organization/OrganizationRepository.h"

#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <sqlite3.h>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

InitialSetupPage::InitialSetupPage(QWidget* parent) : QWidget(parent) {
    setObjectName(u"InitialSetupPage"_s);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(32, 24, 32, 24);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);

    auto* container = new QWidget(scroll);
    scroll->setWidget(container);
    auto* cLayout = new QHBoxLayout(container);

    auto* card = new QFrame(container);
    card->setObjectName(u"CardBox"_s);
    card->setFixedWidth(560);
    auto* formWrap = new QVBoxLayout(card);
    formWrap->setContentsMargins(28, 24, 28, 24);
    formWrap->setSpacing(12);

    auto* title = new QLabel(u"Setup Awal %1"_s.arg(QStringLiteral(SALARYREPORT_APP_NAME)), card);
    title->setStyleSheet(u"font-size: 20px; font-weight: 800;"_s);
    auto* sub = new QLabel(u"Atur database SQLite terenkripsi (SQLCipher), Perusahaan, Cabang Pusat, dan Akun Admin."_s,
                           card);
    sub->setWordWrap(true);
    sub->setObjectName(u"MutedLbl"_s);
    formWrap->addWidget(title);
    formWrap->addWidget(sub);

    auto* form = new QFormLayout();
    form->setSpacing(10);

    dbPathEdit_ = new QLineEdit(card);
    auto* browseBtn = new QPushButton(u"Pilih..."_s, card);
    connect(browseBtn, &QPushButton::clicked, this, [this]() {
        const QString p = QFileDialog::getSaveFileName(this, u"Simpan File SQLCipher"_s, dbPathEdit_->text(),
                                                       u"SQLite (*.db)"_s, nullptr, QFileDialog::DontConfirmOverwrite);
        if (!p.isEmpty()) dbPathEdit_->setText(p);
    });
    auto* dbRow = new QHBoxLayout();
    dbRow->addWidget(dbPathEdit_, 1);
    dbRow->addWidget(browseBtn);
    form->addRow(u"Path SQLite (.db)"_s, dbRow);

    dbPassEdit_ = new QLineEdit(card);
    dbPassEdit_->setEchoMode(QLineEdit::Password);
    dbPassEdit_->setPlaceholderText(u"Passphrase enkripsi SQLCipher"_s);
    form->addRow(u"Passphrase Enkripsi"_s, dbPassEdit_);

    corpCodeEdit_ = new QLineEdit(u"HGS"_s, card);
    corpNameEdit_ = new QLineEdit(u"PT HGS Indonesia"_s, card);
    branchCodeEdit_ = new QLineEdit(u"HO"_s, card);
    branchNameEdit_ = new QLineEdit(u"Kantor Pusat"_s, card);
    form->addRow(u"Kode Perusahaan"_s, corpCodeEdit_);
    form->addRow(u"Nama Perusahaan"_s, corpNameEdit_);
    form->addRow(u"Kode Cabang"_s, branchCodeEdit_);
    form->addRow(u"Nama Cabang"_s, branchNameEdit_);

    adminUserEdit_ = new QLineEdit(u"admin"_s, card);
    adminNameEdit_ = new QLineEdit(u"Administrator HRD"_s, card);
    adminEmailEdit_ = new QLineEdit(u"hrd@perusahaan.co.id"_s, card);
    adminPassEdit_ = new QLineEdit(card);
    adminPassEdit_->setEchoMode(QLineEdit::Password);
    adminPassEdit_->setPlaceholderText(u"Password login admin"_s);
    form->addRow(u"Username Admin"_s, adminUserEdit_);
    form->addRow(u"Nama Lengkap Admin"_s, adminNameEdit_);
    form->addRow(u"Email Admin"_s, adminEmailEdit_);
    form->addRow(u"Password Admin"_s, adminPassEdit_);

    formWrap->addLayout(form);

    errorLbl_ = new QLabel(card);
    errorLbl_->setWordWrap(true);
    errorLbl_->setStyleSheet(u"color: #EF4444; font-weight: 600;"_s);
    errorLbl_->hide();
    formWrap->addWidget(errorLbl_);

    auto* btnRow = new QHBoxLayout();
    auto* backBtn = new QPushButton(u"Kembali ke Login"_s, card);
    auto* saveBtn = new QPushButton(u"Simpan & Inisialisasi Database"_s, card);
    saveBtn->setObjectName(u"PrimaryBtn"_s);
    saveBtn->setMinimumHeight(40);
    connect(backBtn, &QPushButton::clicked, this, &InitialSetupPage::backToLogin);
    connect(saveBtn, &QPushButton::clicked, this, &InitialSetupPage::onCreateSetup);
    btnRow->addWidget(backBtn);
    btnRow->addStretch(1);
    btnRow->addWidget(saveBtn);
    formWrap->addLayout(btnRow);

    cLayout->addStretch(1);
    cLayout->addWidget(card);
    cLayout->addStretch(1);

    refreshFromConfig();
}

void InitialSetupPage::refreshFromConfig() {
    const auto cfg = database::LocalDbConfig::load();
    dbPathEdit_->setText(cfg.sqlitePath);
    dbPassEdit_->setText(cfg.passphrase);
}

void InitialSetupPage::onCreateSetup() {
    errorLbl_->hide();
    if (dbPathEdit_->text().trimmed().isEmpty() || dbPassEdit_->text().isEmpty() ||
        corpCodeEdit_->text().trimmed().isEmpty() || corpNameEdit_->text().trimmed().isEmpty() ||
        adminUserEdit_->text().trimmed().isEmpty() || adminPassEdit_->text().isEmpty()) {
        errorLbl_->setText(u"Semua field wajib (Path DB, Passphrase, Perusahaan, Cabang, Admin) harus diisi."_s);
        errorLbl_->show();
        return;
    }

    database::LocalDbConfig cfg;
    cfg.sqlitePath = dbPathEdit_->text().trimmed();
    cfg.passphrase = dbPassEdit_->text();

    auto& db = database::DatabaseManager::instance();
    const auto openRes = db.open(cfg.sqlitePath, cfg.passphrase);
    if (!openRes.ok) {
        errorLbl_->setText(openRes.error);
        errorLbl_->show();
        return;
    }
    database::LocalDbConfig::save(cfg);

    const auto migRes = database::MigrationRunner::runMigrations();
    if (!migRes.ok) {
        errorLbl_->setText(migRes.error);
        errorLbl_->show();
        return;
    }

    modules::organization::OrganizationRepository orgRepo;
    modules::organization::CorporationRecord corp;
    corp.code = corpCodeEdit_->text().trimmed();
    corp.name = corpNameEdit_->text().trimmed();
    auto rCorp = orgRepo.upsertCorporation(corp);
    if (!rCorp.ok) {
        errorLbl_->setText(rCorp.error);
        errorLbl_->show();
        return;
    }

    modules::organization::BranchRecord branch;
    branch.corporationId = corp.id;
    branch.code = branchCodeEdit_->text().trimmed();
    branch.name = branchNameEdit_->text().trimmed();
    branch.isHeadOffice = true;
    auto rBranch = orgRepo.upsertBranch(branch);
    if (!rBranch.ok) {
        errorLbl_->setText(rBranch.error);
        errorLbl_->show();
        return;
    }

    const auto seedRes = database::MigrationRunner::seedDefaults(corp.id, branch.id);
    if (!seedRes.ok) {
        errorLbl_->setText(seedRes.error);
        errorLbl_->show();
        return;
    }

    QString adminRoleId;
    db.query(u"SELECT id FROM accounts_permissions_role WHERE corporation_id=? AND branch_id=? AND code='SUPER_ADMIN';"_s,
             {corp.id, branch.id}, [&](sqlite3_stmt* s) { adminRoleId = database::DatabaseManager::colText(s, 0); });

    modules::auth::AuthRepository authRepo;
    modules::auth::AccountRecord admin;
    admin.corporationId = corp.id;
    admin.branchId = branch.id;
    admin.employeeCode = u"ADMIN-001"_s;
    admin.username = adminUserEdit_->text().trimmed();
    admin.fullName = adminNameEdit_->text().trimmed();
    admin.email = adminEmailEdit_->text().trimmed();
    admin.birthDate = u"1990-01-01"_s;
    const QString hash = core::PasswordHasher::hashPassword(adminPassEdit_->text());
    auto rAdmin = authRepo.createAccount(admin, hash, adminRoleId.isEmpty() ? QStringList{} : QStringList{adminRoleId});
    if (!rAdmin.ok) {
        errorLbl_->setText(rAdmin.error);
        errorLbl_->show();
        return;
    }

    database::MigrationRunner::markInitialSetupDone();
    emit setupCompleted();
}

} // namespace salaryreport::views
