#include "views/pages/auth/InitialSetupPage.h"

#include "core/async/AsyncTaskRunner.h"
#include "database/DatabaseManager.h"
#include "database/LocalDbConfig.h"
#include "database/MigrationRunner.h"
#include "views/components/layout/controls/ToggleSwitch.h"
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

struct PasswordStrengthInfo {
    int score{0}; // 0..4
    bool isWeak{true};
    QString label;
    QString colorHex;
};

PasswordStrengthInfo evaluatePasswordStrength(const QString& pass) {
    if (pass.isEmpty()) return {0, true, {}, {}};
    if (pass.size() < 4) return {1, true, u"Terlalu Pendek"_s, u"#EF4444"_s};

    bool hasUpper = false;
    bool hasLower = false;
    bool hasDigit = false;
    bool hasSymbol = false;
    for (const QChar ch : pass) {
        if (ch.isUpper()) hasUpper = true;
        else if (ch.isLower()) hasLower = true;
        else if (ch.isDigit()) hasDigit = true;
        else hasSymbol = true;
    }

    int score = 0;
    if (pass.size() >= 8) ++score;
    if (pass.size() >= 12) ++score;
    if (hasUpper && hasLower) ++score;
    if (hasDigit || hasSymbol) ++score;

    if (score <= 1) return {1, true, u"Lemah"_s, u"#EF4444"_s};
    if (score == 2) return {2, true, u"Kurang Kuat"_s, u"#D97706"_s};
    if (score == 3) return {3, false, u"Kuat"_s, u"#16A34A"_s};
    return {4, false, u"Sangat Kuat"_s, u"#16A34A"_s};
}

QLabel* makeStepLogo(QWidget* parent) {
    auto* lbl = new QLabel(parent);
    lbl->setFixedSize(52, 52);
    lbl->setAlignment(Qt::AlignCenter);
    QPixmap pm(104, 104);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    QSvgRenderer renderer(u":/icons/app_logo.svg"_s);
    renderer.render(&p, QRectF(0, 0, 104, 104));
    pm.setDevicePixelRatio(2.0);
    lbl->setPixmap(pm);
    return lbl;
}

} // namespace

InitialSetupPage::InitialSetupPage(QWidget* parent) : QWidget(parent) {
    setObjectName(u"InitialSetupPage"_s);
    setFocusPolicy(Qt::StrongFocus);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top bar (edge-to-edge full width, clean text only)
    topBar_ = new QWidget(this);
    topBar_->setObjectName(u"WizardTopBar"_s);
    topBar_->setAttribute(Qt::WA_StyledBackground, true);
    topBar_->setFixedHeight(58);
    auto* topLay = new QHBoxLayout(topBar_);
    topLay->setContentsMargins(32, 0, 32, 0);
    topLay->setSpacing(12);

    auto* title = new QLabel(u"Setup Awal %1"_s.arg(QStringLiteral(SALARYREPORT_APP_NAME)), topBar_);
    title->setStyleSheet(u"font-size: 15px; font-weight: 800; letter-spacing: 0.2px;"_s);

    stepCountLbl_ = new QLabel(u"Langkah 1 dari 2"_s, topBar_);
    stepCountLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    topLay->addWidget(title);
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

    p1Lay->addWidget(makeStepLogo(box1), 0, Qt::AlignCenter);
    p1Lay->addSpacing(6);

    auto* p1Title = new QLabel(u"Lokasi Penyimpanan Database"_s, box1);
    p1Title->setStyleSheet(u"font-size: 24px; font-weight: 800; letter-spacing: -0.3px;"_s);
    p1Title->setAlignment(Qt::AlignCenter);
    p1Lay->addWidget(p1Title);

    auto* p1Desc = new QLabel(
        u"Pilih lokasi penyimpanan file database. Default menggunakan folder AppData sistem."_s, box1);
    p1Desc->setObjectName(u"MutedLbl"_s);
    p1Desc->setWordWrap(true);
    p1Desc->setAlignment(Qt::AlignCenter);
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

    p2Lay->addWidget(makeStepLogo(box2), 0, Qt::AlignCenter);
    p2Lay->addSpacing(6);

    auto* p2Title = new QLabel(u"Atur Passphrase Enkripsi"_s, box2);
    p2Title->setStyleSheet(u"font-size: 24px; font-weight: 800; letter-spacing: -0.3px;"_s);
    p2Title->setAlignment(Qt::AlignCenter);
    p2Lay->addWidget(p2Title);

    auto* p2Desc = new QLabel(
        u"Bahkan pembuat aplikasi tidak tahu apa passwordnya. Harap simpan baik-baik untuk mencegah kehilangan data."_s,
        box2);
    p2Desc->setObjectName(u"MutedLbl"_s);
    p2Desc->setWordWrap(true);
    p2Desc->setAlignment(Qt::AlignCenter);
    p2Desc->setStyleSheet(u"font-size: 13px;"_s);
    p2Lay->addWidget(p2Desc);
    p2Lay->addSpacing(14);

    auto* lblPass = new QLabel(u"PASSPHRASE ENKRIPSI *"_s, box2);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    p2Lay->addWidget(lblPass);

    dbPassEdit_ = new QLineEdit(box2);
    dbPassEdit_->setObjectName(u"DbPassEdit"_s);
    dbPassEdit_->setFixedHeight(44);
    dbPassEdit_->setPlaceholderText(u"Minimal 4 karakter (wajib)"_s);
    attachPasswordToggle(dbPassEdit_);
    p2Lay->addWidget(dbPassEdit_);

    // Real-time password strength indicator
    strengthWrap_ = new QWidget(box2);
    strengthWrap_->setVisible(false);
    auto* strLay = new QHBoxLayout(strengthWrap_);
    strLay->setContentsMargins(0, 2, 0, 2);
    strLay->setSpacing(6);
    for (int i = 0; i < 4; ++i) {
        strengthSegs_[i] = new QWidget(strengthWrap_);
        strengthSegs_[i]->setFixedHeight(5);
        strLay->addWidget(strengthSegs_[i], 1);
    }
    strengthLbl_ = new QLabel(strengthWrap_);
    strengthLbl_->setMinimumWidth(84);
    strengthLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    strLay->addWidget(strengthLbl_);
    p2Lay->addWidget(strengthWrap_);

    // Modern toggle switch to approve weak / kurang kuat passphrase
    weakApproveRow_ = new QWidget(box2);
    weakApproveRow_->setObjectName(u"WeakPassApproveRow"_s);
    weakApproveRow_->setVisible(false);
    auto* weakLay = new QHBoxLayout(weakApproveRow_);
    weakLay->setContentsMargins(12, 8, 12, 8);
    weakLay->setSpacing(10);
    weakApproveSwitch_ = new ToggleSwitch(weakApproveRow_);
    weakApproveSwitch_->setObjectName(u"WeakPassApproveSwitch"_s);
    auto* weakLbl = new QLabel(u"Setujui penggunaan password lemah"_s, weakApproveRow_);
    weakLbl->setStyleSheet(u"font-size: 12.5px; font-weight: 600;"_s);
    weakLay->addWidget(weakApproveSwitch_);
    weakLay->addWidget(weakLbl, 1);
    p2Lay->addWidget(weakApproveRow_);
    p2Lay->addSpacing(4);

    auto* lblConfirm = new QLabel(u"KONFIRMASI PASSPHRASE *"_s, box2);
    lblConfirm->setObjectName(u"FormFieldLabel"_s);
    p2Lay->addWidget(lblConfirm);

    dbPassConfirmEdit_ = new QLineEdit(box2);
    dbPassConfirmEdit_->setObjectName(u"DbPassConfirmEdit"_s);
    dbPassConfirmEdit_->setFixedHeight(44);
    dbPassConfirmEdit_->setPlaceholderText(u"Ulangi passphrase..."_s);
    attachPasswordToggle(dbPassConfirmEdit_);
    p2Lay->addWidget(dbPassConfirmEdit_);

    // Modern green match indicator
    matchIndicator_ = new QWidget(box2);
    matchIndicator_->setObjectName(u"PassMatchIndicator"_s);
    matchIndicator_->setVisible(false);
    auto* matchLay = new QHBoxLayout(matchIndicator_);
    matchLay->setContentsMargins(10, 6, 10, 6);
    matchLay->setSpacing(8);
    matchDot_ = new QWidget(matchIndicator_);
    matchDot_->setFixedSize(8, 8);
    matchLbl_ = new QLabel(matchIndicator_);
    matchLay->addWidget(matchDot_);
    matchLay->addWidget(matchLbl_, 1);
    p2Lay->addWidget(matchIndicator_);

    connect(dbPassEdit_, &QLineEdit::textChanged, this, &InitialSetupPage::updatePasswordFeedback);
    connect(dbPassConfirmEdit_, &QLineEdit::textChanged, this, &InitialSetupPage::updatePasswordFeedback);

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

    // Edge-to-edge bottom bar: 20% Left (Back), 60% Center (Modern Dots), 20% Right (Selanjutnya / Setup & Migrasi)
    bottomBar_ = new QWidget(this);
    bottomBar_->setObjectName(u"WizardBottomBar"_s);
    bottomBar_->setAttribute(Qt::WA_StyledBackground, true);
    bottomBar_->setFixedHeight(56);
    auto* botLay = new QHBoxLayout(bottomBar_);
    botLay->setContentsMargins(0, 0, 0, 0);
    botLay->setSpacing(0);

    auto* leftSlot = new QWidget(bottomBar_);
    leftSlot->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* leftLay = new QHBoxLayout(leftSlot);
    leftLay->setContentsMargins(0, 0, 0, 0);
    leftLay->setSpacing(0);
    backBtn_ = new QPushButton(u"Kembali"_s, leftSlot);
    backBtn_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    backBtn_->setCursor(Qt::PointingHandCursor);
    connect(backBtn_, &QPushButton::clicked, this, [this]() { goToStep(0); });
    leftLay->addWidget(backBtn_);

    auto* centerSlot = new QWidget(bottomBar_);
    centerSlot->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* centerLay = new QHBoxLayout(centerSlot);
    centerLay->setContentsMargins(0, 0, 0, 0);
    centerLay->setSpacing(8);
    centerLay->addStretch(1);
    dot1_ = new QWidget(centerSlot);
    dot2_ = new QWidget(centerSlot);
    centerLay->addWidget(dot1_);
    centerLay->addWidget(dot2_);
    centerLay->addStretch(1);

    auto* rightSlot = new QWidget(bottomBar_);
    rightSlot->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* rightLay = new QHBoxLayout(rightSlot);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(0);

    nextBtn_ = new QPushButton(u"Selanjutnya"_s, rightSlot);
    nextBtn_->setObjectName(u"WizardPrimaryBtn"_s);
    nextBtn_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    nextBtn_->setCursor(Qt::PointingHandCursor);
    connect(nextBtn_, &QPushButton::clicked, this, &InitialSetupPage::onNextFromPath);

    submitBtn_ = new QPushButton(u"Setup && Migrasi"_s, rightSlot);
    submitBtn_->setObjectName(u"WizardPrimaryBtn"_s);
    submitBtn_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    submitBtn_->setCursor(Qt::PointingHandCursor);
    connect(submitBtn_, &QPushButton::clicked, this, &InitialSetupPage::onCreateSetup);

    rightLay->addWidget(nextBtn_);
    rightLay->addWidget(submitBtn_);

    botLay->addWidget(leftSlot, 2);   // 20%
    botLay->addWidget(centerSlot, 6); // 60%
    botLay->addWidget(rightSlot, 2);  // 20%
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
        topBar_->setStyleSheet(u"QWidget#WizardTopBar { background-color: %1; border-bottom: 1px solid %2; }"_s
                                   .arg(c.surface.name(), c.border.name()));
    }
    if (bottomBar_) {
        bottomBar_->setStyleSheet(u"QWidget#WizardBottomBar { background-color: %1; border-top: 1px solid %2; }"_s
                                      .arg(c.surface.name(), c.border.name()));
    }
    const QString backStyle =
        u"QPushButton { background-color: transparent; color: %1; border: none; border-radius: 0px; "
        "font-size: 13px; font-weight: 600; } "
        "QPushButton:hover { background-color: %2; }"_s.arg(c.textPrimary.name(), c.surfaceHover.name());
    const QString primaryFlatStyle =
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-radius: 0px; "
        "font-size: 13px; font-weight: 700; } "
        "QPushButton:hover:!disabled { background-color: %2; } "
        "QPushButton:disabled { opacity: 0.55; }"_s.arg(c.accent.name(), c.accentHover.name());
    if (backBtn_) backBtn_->setStyleSheet(backStyle);
    if (nextBtn_) nextBtn_->setStyleSheet(primaryFlatStyle);
    if (submitBtn_) submitBtn_->setStyleSheet(primaryFlatStyle);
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
    updatePasswordFeedback();
}

void InitialSetupPage::updatePasswordFeedback() {
    if (!dbPassEdit_ || !dbPassConfirmEdit_) return;
    const auto c = SalaryTheme::colors(mode_);
    const QString pass = dbPassEdit_->text();
    const QString confirm = dbPassConfirmEdit_->text();
    const auto st = evaluatePasswordStrength(pass);

    if (pass.isEmpty()) {
        strengthWrap_->setVisible(false);
        weakApproveRow_->setVisible(false);
        weakApproveSwitch_->setChecked(false, false);
    } else {
        strengthWrap_->setVisible(true);
        for (int i = 0; i < 4; ++i) {
            const QString segCol = (i < st.score) ? st.colorHex : c.border.name();
            strengthSegs_[i]->setStyleSheet(
                u"background-color: %1; border-radius: 2px;"_s.arg(segCol));
        }
        strengthLbl_->setText(st.label);
        strengthLbl_->setStyleSheet(
            u"color: %1; font-size: 12px; font-weight: 700;"_s.arg(st.colorHex));

        if (st.isWeak) {
            weakApproveRow_->setVisible(true);
            weakApproveRow_->setStyleSheet(
                u"QWidget#WeakPassApproveRow { background-color: %1; border: 1px solid %2; border-radius: 8px; }"_s
                    .arg(c.surface.name(), c.border.name()));
        } else {
            weakApproveRow_->setVisible(false);
            weakApproveSwitch_->setChecked(false, false);
        }
    }

    if (confirm.isEmpty()) {
        matchIndicator_->setVisible(false);
    } else if (pass == confirm) {
        matchIndicator_->setVisible(true);
        matchIndicator_->setStyleSheet(
            u"QWidget#PassMatchIndicator { background-color: rgba(22, 163, 74, 0.10); "
            "border: 1px solid rgba(22, 163, 74, 0.35); border-radius: 6px; }"_s);
        matchDot_->setStyleSheet(u"background-color: #16A34A; border-radius: 4px;"_s);
        matchLbl_->setText(u"Passphrase cocok"_s);
        matchLbl_->setStyleSheet(u"color: #16A34A; font-size: 12px; font-weight: 700;"_s);
    } else {
        matchIndicator_->setVisible(true);
        matchIndicator_->setStyleSheet(
            u"QWidget#PassMatchIndicator { background-color: rgba(220, 38, 38, 0.08); "
            "border: 1px solid rgba(220, 38, 38, 0.30); border-radius: 6px; }"_s);
        matchDot_->setStyleSheet(u"background-color: #DC2626; border-radius: 4px;"_s);
        matchLbl_->setText(u"Passphrase belum sama"_s);
        matchLbl_->setStyleSheet(u"color: #DC2626; font-size: 12px; font-weight: 600;"_s);
    }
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
    if (weakApproveSwitch_) weakApproveSwitch_->setChecked(false, false);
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
    if (evaluatePasswordStrength(pass).isWeak && (!weakApproveSwitch_ || !weakApproveSwitch_->isChecked())) {
        errorLbl_->setText(
            u"Passphrase masih lemah atau kurang kuat. Perkuat passphrase atau aktifkan persetujuan password lemah."_s);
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
