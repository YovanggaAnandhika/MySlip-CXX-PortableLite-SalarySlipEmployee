#include "views/pages/auth/InitialSetupPage.h"

#include "core/async/AsyncTaskRunner.h"
#include "database/DatabaseManager.h"
#include "database/LocalDbConfig.h"
#include "database/MigrationRunner.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QSvgRenderer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

namespace {

QWidget* makeCenteredStepPage(QWidget* parent, QWidget*& outContentBox) {
    auto* page = new QWidget(parent);
    auto* outer = new QVBoxLayout(page);
    outer->setContentsMargins(48, 24, 48, 24);
    outer->addStretch(1);

    auto* row = new QHBoxLayout();
    row->addStretch(1);

    outContentBox = new QWidget(page);
    outContentBox->setMinimumWidth(460);
    outContentBox->setMaximumWidth(620);
    row->addWidget(outContentBox, 1);
    row->addStretch(1);

    outer->addLayout(row);
    outer->addStretch(1);
    return page;
}

} // namespace

InitialSetupPage::InitialSetupPage(QWidget* parent) : QWidget(parent) {
    setObjectName(u"InitialSetupPage"_s);
    setFocusPolicy(Qt::StrongFocus);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top bar (edge-to-edge full width)
    topBar_ = new QWidget(this);
    topBar_->setFixedHeight(68);
    auto* topLay = new QHBoxLayout(topBar_);
    topLay->setContentsMargins(32, 0, 32, 0);
    topLay->setSpacing(12);

    auto* logoLbl = new QLabel(topBar_);
    logoLbl->setFixedSize(36, 36);
    logoLbl->setAlignment(Qt::AlignCenter);
    {
        QPixmap pm(72, 72);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        QSvgRenderer renderer(u":/icons/app_logo.svg"_s);
        renderer.render(&p, QRectF(0, 0, 72, 72));
        pm.setDevicePixelRatio(2.0);
        logoLbl->setPixmap(pm);
    }

    auto* brandCol = new QVBoxLayout();
    brandCol->setContentsMargins(0, 0, 0, 0);
    brandCol->setSpacing(1);
    auto* title = new QLabel(u"Setup Awal %1"_s.arg(QStringLiteral(SALARYREPORT_APP_NAME)), topBar_);
    title->setStyleSheet(u"font-size: 16px; font-weight: 800; letter-spacing: 0.3px;"_s);
    auto* sub = new QLabel(u"Database Terenkripsi SQLCipher"_s, topBar_);
    sub->setObjectName(u"MutedLbl"_s);
    brandCol->addStretch(1);
    brandCol->addWidget(title);
    brandCol->addWidget(sub);
    brandCol->addStretch(1);

    stepCountLbl_ = new QLabel(u"Langkah 1 dari 2"_s, topBar_);
    stepCountLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    topLay->addWidget(logoLbl);
    topLay->addLayout(brandCol);
    topLay->addStretch(1);
    topLay->addWidget(stepCountLbl_);
    root->addWidget(topBar_);

    // Full-screen step content area
    stepStack_ = new QStackedWidget(this);

    // Step 1: Database Location
    QWidget* box1 = nullptr;
    auto* page1 = makeCenteredStepPage(stepStack_, box1);
    auto* p1Lay = new QVBoxLayout(box1);
    p1Lay->setContentsMargins(0, 0, 0, 0);
    p1Lay->setSpacing(10);

    auto* p1Title = new QLabel(u"Lokasi Penyimpanan Database"_s, box1);
    p1Title->setStyleSheet(u"font-size: 24px; font-weight: 800; letter-spacing: -0.3px;"_s);
    p1Lay->addWidget(p1Title);

    auto* p1Desc = new QLabel(
        u"Tentukan lokasi file database SQLCipher. Default menggunakan folder AppData sistem."_s, box1);
    p1Desc->setObjectName(u"MutedLbl"_s);
    p1Desc->setWordWrap(true);
    p1Desc->setStyleSheet(u"font-size: 13px;"_s);
    p1Lay->addWidget(p1Desc);
    p1Lay->addSpacing(14);

    auto* lblPath = new QLabel(u"LOKASI DATABASE (.DB)"_s, box1);
    lblPath->setObjectName(u"FormFieldLabel"_s);
    p1Lay->addWidget(lblPath);

    auto* dbRow = new QHBoxLayout();
    dbRow->setSpacing(8);
    dbPathEdit_ = new QLineEdit(box1);
    dbPathEdit_->setFixedHeight(44);
    dbPathEdit_->setPlaceholderText(u"/path/to/myslip.db"_s);
    auto* browseBtn = new QPushButton(u"Pilih"_s, box1);
    browseBtn->setFixedHeight(44);
    browseBtn->setMinimumWidth(88);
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

    connect(dbPathEdit_, &QLineEdit::returnPressed, this, &InitialSetupPage::onNextFromPath);
    stepStack_->addWidget(page1);

    // Step 2: One-Way Passphrase
    QWidget* box2 = nullptr;
    auto* page2 = makeCenteredStepPage(stepStack_, box2);
    auto* p2Lay = new QVBoxLayout(box2);
    p2Lay->setContentsMargins(0, 0, 0, 0);
    p2Lay->setSpacing(10);

    auto* p2Title = new QLabel(u"Atur Passphrase Enkripsi"_s, box2);
    p2Title->setStyleSheet(u"font-size: 24px; font-weight: 800; letter-spacing: -0.3px;"_s);
    p2Lay->addWidget(p2Title);

    auto* p2Desc = new QLabel(
        u"Passphrase bersifat one-way untuk mengenkripsi database dan hanya diatur saat setup awal ini."_s, box2);
    p2Desc->setObjectName(u"MutedLbl"_s);
    p2Desc->setWordWrap(true);
    p2Desc->setStyleSheet(u"font-size: 13px;"_s);
    p2Lay->addWidget(p2Desc);
    p2Lay->addSpacing(14);

    auto* lblPass = new QLabel(u"PASSPHRASE ENKRIPSI *"_s, box2);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    p2Lay->addWidget(lblPass);

    dbPassEdit_ = new QLineEdit(box2);
    dbPassEdit_->setFixedHeight(44);
    dbPassEdit_->setPlaceholderText(u"Minimal 4 karakter (wajib)"_s);
    attachPasswordToggle(dbPassEdit_);
    p2Lay->addWidget(dbPassEdit_);
    p2Lay->addSpacing(4);

    auto* lblConfirm = new QLabel(u"KONFIRMASI PASSPHRASE *"_s, box2);
    lblConfirm->setObjectName(u"FormFieldLabel"_s);
    p2Lay->addWidget(lblConfirm);

    dbPassConfirmEdit_ = new QLineEdit(box2);
    dbPassConfirmEdit_->setFixedHeight(44);
    dbPassConfirmEdit_->setPlaceholderText(u"Ulangi passphrase..."_s);
    attachPasswordToggle(dbPassConfirmEdit_);
    p2Lay->addWidget(dbPassConfirmEdit_);

    connect(dbPassEdit_, &QLineEdit::returnPressed, this, [this]() {
        if (dbPassConfirmEdit_->text().isEmpty()) {
            dbPassConfirmEdit_->setFocus();
        } else {
            onCreateSetup();
        }
    });
    connect(dbPassConfirmEdit_, &QLineEdit::returnPressed, this, &InitialSetupPage::onCreateSetup);
    stepStack_->addWidget(page2);

    root->addWidget(stepStack_, 1);

    // Inline error & progress bar right above bottom bar
    errorLbl_ = new QLabel(this);
    errorLbl_->setWordWrap(true);
    errorLbl_->setAlignment(Qt::AlignCenter);
    errorLbl_->setStyleSheet(u"color: #EF4444; font-size: 12.5px; font-weight: 600; padding: 6px 32px;"_s);
    errorLbl_->setVisible(false);
    root->addWidget(errorLbl_);

    progressBar_ = new QProgressBar(this);
    progressBar_->setFixedHeight(4);
    progressBar_->setTextVisible(false);
    progressBar_->setVisible(false);
    root->addWidget(progressBar_);

    // Edge-to-edge bottom bar: Left (Back), Center (Modern Dots), Right (Selanjutnya / Setup & Migrasi)
    bottomBar_ = new QWidget(this);
    bottomBar_->setFixedHeight(74);
    auto* botLay = new QHBoxLayout(bottomBar_);
    botLay->setContentsMargins(32, 0, 32, 0);
    botLay->setSpacing(12);

    auto* leftSlot = new QWidget(bottomBar_);
    leftSlot->setFixedWidth(160);
    auto* leftLay = new QHBoxLayout(leftSlot);
    leftLay->setContentsMargins(0, 0, 0, 0);
    backBtn_ = new QPushButton(u"Kembali"_s, leftSlot);
    backBtn_->setFixedSize(116, 42);
    backBtn_->setCursor(Qt::PointingHandCursor);
    connect(backBtn_, &QPushButton::clicked, this, [this]() { goToStep(0); });
    leftLay->addWidget(backBtn_);
    leftLay->addStretch(1);

    auto* dotsWrap = new QWidget(bottomBar_);
    auto* dotsLay = new QHBoxLayout(dotsWrap);
    dotsLay->setContentsMargins(0, 0, 0, 0);
    dotsLay->setSpacing(8);
    dot1_ = new QWidget(dotsWrap);
    dot2_ = new QWidget(dotsWrap);
    dotsLay->addWidget(dot1_);
    dotsLay->addWidget(dot2_);

    auto* rightSlot = new QWidget(bottomBar_);
    rightSlot->setFixedWidth(160);
    auto* rightLay = new QHBoxLayout(rightSlot);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->addStretch(1);

    nextBtn_ = new QPushButton(u"Selanjutnya"_s, rightSlot);
    nextBtn_->setObjectName(u"PrimaryBtn"_s);
    nextBtn_->setFixedSize(140, 42);
    nextBtn_->setCursor(Qt::PointingHandCursor);
    connect(nextBtn_, &QPushButton::clicked, this, &InitialSetupPage::onNextFromPath);

    submitBtn_ = new QPushButton(u"Setup & Migrasi"_s, rightSlot);
    submitBtn_->setObjectName(u"PrimaryBtn"_s);
    submitBtn_->setFixedSize(156, 42);
    submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_, &QPushButton::clicked, this, &InitialSetupPage::onCreateSetup);

    rightLay->addWidget(nextBtn_);
    rightLay->addWidget(submitBtn_);

    botLay->addWidget(leftSlot);
    botLay->addStretch(1);
    botLay->addWidget(dotsWrap, 0, Qt::AlignCenter);
    botLay->addStretch(1);
    botLay->addWidget(rightSlot);
    root->addWidget(bottomBar_);

    setThemeMode(mode_);
    refreshFromConfig();
}

void InitialSetupPage::setThemeMode(ThemeMode mode) {
    mode_ = mode;
    updateStepVisuals();
}

void InitialSetupPage::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (stepStack_->currentIndex() == 0) {
            onNextFromPath();
        } else {
            onCreateSetup();
        }
        return;
    }
    QWidget::keyPressEvent(event);
}

void InitialSetupPage::updateStepVisuals() {
    const auto c = SalaryTheme::colors(mode_);
    const int step = stepStack_ ? stepStack_->currentIndex() : 0;

    if (topBar_) {
        topBar_->setStyleSheet(u"background-color: %1; border-bottom: 1px solid %2;"_s
                                   .arg(c.surface.name(), c.border.name()));
    }
    if (bottomBar_) {
        bottomBar_->setStyleSheet(u"background-color: %1; border-top: 1px solid %2;"_s
                                      .arg(c.surface.name(), c.border.name()));
    }
    if (stepCountLbl_) {
        stepCountLbl_->setText(step == 0 ? u"Langkah 1 dari 2"_s : u"Langkah 2 dari 2"_s);
        stepCountLbl_->setStyleSheet(
            u"color: %1; font-size: 12px; font-weight: 600;"_s.arg(c.textSecondary.name()));
    }

    const QString activeDot =
        u"background-color: %1; border-radius: 4px;"_s.arg(c.accent.name());
    const QString idleDot =
        u"background-color: %1; border-radius: 4px;"_s.arg(c.border.name());

    if (dot1_ && dot2_) {
        if (step == 0) {
            dot1_->setFixedSize(28, 8);
            dot1_->setStyleSheet(activeDot);
            dot2_->setFixedSize(8, 8);
            dot2_->setStyleSheet(idleDot);
        } else {
            dot1_->setFixedSize(8, 8);
            dot1_->setStyleSheet(idleDot);
            dot2_->setFixedSize(28, 8);
            dot2_->setStyleSheet(activeDot);
        }
    }

    if (backBtn_) backBtn_->setVisible(step == 1);
    if (nextBtn_) nextBtn_->setVisible(step == 0);
    if (submitBtn_) submitBtn_->setVisible(step == 1);
}

void InitialSetupPage::goToStep(int step) {
    errorLbl_->setVisible(false);
    stepStack_->setCurrentIndex(step);
    updateStepVisuals();
    if (step == 0) {
        dbPathEdit_->setFocus();
    } else {
        dbPassEdit_->setFocus();
    }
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
