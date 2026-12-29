#include "views/dialogs/auth/SeederModeDialog.h"

#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

SeederModeDialog::SeederModeDialog(ThemeMode theme, QWidget* parent) : QDialog(parent), theme_(theme) {
    setWindowTitle(u"Pilih Jenis Seeder"_s);
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setModal(true);
    setFixedWidth(480);

    const auto p = SalaryTheme::colors(theme_);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* card = new QFrame(this);
    card->setObjectName(u"SeederDialogCard"_s);
    card->setStyleSheet(
        u"QFrame#SeederDialogCard { background-color: %1; border: 1px solid %2; border-radius: 0px; }"_s.arg(
            p.bgSecondary.name(), p.border.name()));
    outer->addWidget(card);

    auto* root = new QVBoxLayout(card);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* header = new QFrame(card);
    header->setStyleSheet(
        u"QFrame { background: transparent; border: none; border-bottom: 1px solid %1; }"_s.arg(p.border.name()));
    auto* hCol = new QVBoxLayout(header);
    hCol->setContentsMargins(24, 18, 24, 16);
    hCol->setSpacing(4);

    auto* titleLbl = new QLabel(u"Pilih Jenis Data Awal"_s, header);
    titleLbl->setStyleSheet(u"font-size: 17px; font-weight: bold; color: %1; border: none;"_s.arg(p.textPrimary.name()));
    auto* subLbl = new QLabel(u"Gunakan ↑ / ↓ untuk memilih, Enter konfirmasi, Esc batal."_s, header);
    subLbl->setWordWrap(true);
    subLbl->setStyleSheet(u"font-size: 12px; color: %1; border: none;"_s.arg(p.textSecondary.name()));
    hCol->addWidget(titleLbl);
    hCol->addWidget(subLbl);

    options_ = {
        {Mode::Base, u"Data Kosong (Base)"_s,
         u"Akun Super Admin, role, permissions, komponen gaji, pajak, dan mapping Excel dasar."_s},
        {Mode::Demo, u"Full Demo (40 Karyawan & Gaji)"_s,
         u"Seluruh data base ditambah perusahaan & cabang, struktur divisi/jabatan, 40 akun karyawan, SMTP demo, serta 2 batch gaji (Nov & Des 2026)."_s},
    };

    list_ = new QListWidget(card);
    list_->setFrameShape(QFrame::NoFrame);
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setSpacing(0);
    list_->setStyleSheet(u"QListWidget { background: transparent; border: none; outline: none; }"
                         u"QListWidget::item { background: transparent; border: none; padding: 0px; }"_s);
    list_->installEventFilter(this);

    constexpr int kCardHeight = 90;
    for (const auto& opt : options_) {
        auto* item = new QListWidgetItem(list_);
        auto* rowCard = new QFrame(list_);
        rowCard->setObjectName(u"SeederListCard"_s);
        auto* col = new QVBoxLayout(rowCard);
        col->setContentsMargins(20, 14, 20, 14);
        col->setSpacing(4);

        auto* t = new QLabel(opt.title, rowCard);
        t->setStyleSheet(u"font-size: 14px; font-weight: 700; color: %1; border: none; background: transparent;"_s.arg(
            p.textPrimary.name()));
        auto* d = new QLabel(opt.description, rowCard);
        d->setWordWrap(true);
        d->setStyleSheet(u"font-size: 11.5px; color: %1; border: none; background: transparent;"_s.arg(
            p.textSecondary.name()));
        col->addWidget(t);
        col->addWidget(d);

        item->setSizeHint(QSize(0, kCardHeight));
        list_->addItem(item);
        list_->setItemWidget(item, rowCard);
    }

    list_->setFixedHeight(kCardHeight * options_.size());
    list_->setCurrentRow(1); // Default ke Demo agar langsung siap pakai 40 karyawan

    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row < options_.size()) {
            selectedMode_ = options_[row].mode;
            updateCardVisuals();
        }
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) { acceptSelection(); });

    runBtn_ = new QPushButton(u"ISI DATA AWAL"_s, card);
    runBtn_->setCursor(Qt::PointingHandCursor);
    runBtn_->setStyleSheet(
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-top: 1px solid %2; "
        "border-radius: 0px; min-height: 44px; max-height: 44px; font-size: 12px; font-weight: 700; letter-spacing: 0.8px; }"
        "QPushButton:hover { background-color: %3; }"_s.arg(p.accent.name(), p.border.name(), p.accentHover.name()));
    connect(runBtn_, &QPushButton::clicked, this, &SeederModeDialog::acceptSelection);

    root->addWidget(header);
    root->addWidget(list_);
    root->addWidget(runBtn_);

    updateCardVisuals();
    list_->setFocus();
}

void SeederModeDialog::updateCardVisuals() {
    const int activeRow = list_->currentRow();
    const auto p = SalaryTheme::colors(theme_);
    for (int i = 0; i < list_->count(); ++i) {
        QWidget* w = list_->itemWidget(list_->item(i));
        if (!w) continue;
        const bool active = (i == activeRow);
        w->setStyleSheet(u"QFrame#SeederListCard { background-color: %1; border: none; border-radius: 0px; "
                         "border-bottom: 1px solid %2; border-left: %3px solid %4; }"_s
                             .arg(active ? p.surfaceHover.name() : p.surface.name(), p.border.name())
                             .arg(active ? 4 : 0)
                             .arg(p.accent.name()));
    }
}

void SeederModeDialog::acceptSelection() {
    const int row = list_->currentRow();
    if (row >= 0 && row < options_.size()) selectedMode_ = options_[row].mode;
    accept();
}

bool SeederModeDialog::eventFilter(QObject* watched, QEvent* event) {
    if (watched == list_ && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            acceptSelection();
            return true;
        }
        if (ke->key() == Qt::Key_Escape) {
            reject();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void SeederModeDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        reject();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        acceptSelection();
        return;
    }
    QDialog::keyPressEvent(event);
}

// MigrateModeDialog
MigrateModeDialog::MigrateModeDialog(ThemeMode theme, QWidget* parent) : QDialog(parent), theme_(theme) {
    setWindowTitle(u"Pilih Mode Migrasi"_s);
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setModal(true);
    setFixedWidth(480);

    const auto p = SalaryTheme::colors(theme_);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* card = new QFrame(this);
    card->setObjectName(u"MigrateDialogCard"_s);
    card->setStyleSheet(
        u"QFrame#MigrateDialogCard { background-color: %1; border: 1px solid %2; border-radius: 0px; }"_s.arg(
            p.bgSecondary.name(), p.border.name()));
    outer->addWidget(card);

    auto* root = new QVBoxLayout(card);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* header = new QFrame(card);
    header->setStyleSheet(
        u"QFrame { background: transparent; border: none; border-bottom: 1px solid %1; }"_s.arg(p.border.name()));
    auto* hCol = new QVBoxLayout(header);
    hCol->setContentsMargins(24, 18, 24, 16);
    hCol->setSpacing(4);

    auto* titleLbl = new QLabel(u"Pilih Mode Migrasi Database"_s, header);
    titleLbl->setStyleSheet(u"font-size: 17px; font-weight: bold; color: %1; border: none;"_s.arg(p.textPrimary.name()));
    auto* subLbl = new QLabel(u"Jalankan file migrasi .up.sql atau reset penuh lewat .down.sql → .up.sql."_s, header);
    subLbl->setWordWrap(true);
    subLbl->setStyleSheet(u"font-size: 12px; color: %1; border: none;"_s.arg(p.textSecondary.name()));
    hCol->addWidget(titleLbl);
    hCol->addWidget(subLbl);

    options_ = {
        {Mode::Latest, u"Migrasi Terbaru (.up.sql)"_s,
         u"Menerapkan migrasi skema baru secara aman tanpa menghapus data yang sudah ada."_s},
        {Mode::ResetAll, u"Migrate Fresh (Hapus DB & Setup Ulang)"_s,
         u"Menghapus seluruh file database secara bersih dan kembali ke halaman Setup Awal."_s},
    };

    list_ = new QListWidget(card);
    list_->setFrameShape(QFrame::NoFrame);
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setSpacing(0);
    list_->setStyleSheet(u"QListWidget { background: transparent; border: none; outline: none; }"
                         u"QListWidget::item { background: transparent; border: none; padding: 0px; }"_s);
    list_->installEventFilter(this);

    constexpr int kCardHeight = 84;
    for (int idx = 0; idx < options_.size(); ++idx) {
        const auto& opt = options_[idx];
        auto* item = new QListWidgetItem(list_);
        auto* rowCard = new QFrame(list_);
        rowCard->setObjectName(u"MigrateListCard"_s);
        auto* col = new QVBoxLayout(rowCard);
        col->setContentsMargins(20, 14, 20, 14);
        col->setSpacing(4);

        auto* t = new QLabel(opt.title, rowCard);
        t->setStyleSheet(u"font-size: 14px; font-weight: 700; color: %1; border: none; background: transparent;"_s.arg(
            p.textPrimary.name()));
        auto* d = new QLabel(opt.description, rowCard);
        d->setWordWrap(true);
        d->setStyleSheet(u"font-size: 11.5px; color: %1; border: none; background: transparent;"_s.arg(
            p.textSecondary.name()));
        col->addWidget(t);
        col->addWidget(d);

        item->setSizeHint(QSize(0, kCardHeight));
        list_->addItem(item);
        list_->setItemWidget(item, rowCard);
    }

    list_->setFixedHeight(kCardHeight * options_.size());
    selectedMode_ = Mode::Latest;
    list_->setCurrentRow(0);

    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row < options_.size()) {
            selectedMode_ = options_[row].mode;
            updateCardVisuals();
        }
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) { acceptSelection(); });

    runBtn_ = new QPushButton(u"JALANKAN MIGRASI"_s, card);
    runBtn_->setCursor(Qt::PointingHandCursor);
    runBtn_->setStyleSheet(
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-top: 1px solid %2; "
        "border-radius: 0px; min-height: 44px; max-height: 44px; font-size: 12px; font-weight: 700; letter-spacing: 0.8px; }"
        "QPushButton:hover { background-color: %3; }"_s.arg(p.accent.name(), p.border.name(), p.accentHover.name()));
    connect(runBtn_, &QPushButton::clicked, this, &MigrateModeDialog::acceptSelection);

    root->addWidget(header);
    root->addWidget(list_);
    root->addWidget(runBtn_);

    updateCardVisuals();
    list_->setFocus();
}

void MigrateModeDialog::updateCardVisuals() {
    const int activeRow = list_->currentRow();
    const auto p = SalaryTheme::colors(theme_);
    for (int i = 0; i < list_->count(); ++i) {
        QWidget* w = list_->itemWidget(list_->item(i));
        if (!w) continue;
        const bool active = (i == activeRow);
        w->setStyleSheet(u"QFrame#MigrateListCard { background-color: %1; border: none; border-radius: 0px; "
                         "border-bottom: 1px solid %2; border-left: %3px solid %4; }"_s
                             .arg(active ? p.surfaceHover.name() : p.surface.name(), p.border.name())
                             .arg(active ? 4 : 0)
                             .arg(p.accent.name()));
    }
}

void MigrateModeDialog::acceptSelection() {
    const int row = list_->currentRow();
    if (row >= 0 && row < options_.size()) {
        selectedMode_ = options_[row].mode;
        accept();
    }
}

bool MigrateModeDialog::eventFilter(QObject* watched, QEvent* event) {
    if (watched == list_ && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            acceptSelection();
            return true;
        }
        if (ke->key() == Qt::Key_Escape) {
            reject();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void MigrateModeDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        reject();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        acceptSelection();
        return;
    }
    QDialog::keyPressEvent(event);
}

SuperAdminSeedDialog::SuperAdminSeedDialog(ThemeMode theme, QWidget* parent) : QDialog(parent) {
    setWindowTitle(u"Akun Super Admin"_s);
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setModal(true);
    setFixedWidth(440);

    const auto p = SalaryTheme::colors(theme);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* card = new QFrame(this);
    card->setObjectName(u"SuperAdminSeedCard"_s);
    card->setStyleSheet(
        u"QFrame#SuperAdminSeedCard { background-color: %1; border: 1px solid %2; border-radius: 0px; }"_s.arg(
            p.bgSecondary.name(), p.border.name()));
    outer->addWidget(card);

    auto* root = new QVBoxLayout(card);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* header = new QFrame(card);
    header->setStyleSheet(
        u"QFrame { background: transparent; border: none; border-bottom: 1px solid %1; }"_s.arg(p.border.name()));
    auto* hCol = new QVBoxLayout(header);
    hCol->setContentsMargins(24, 18, 24, 14);
    hCol->setSpacing(4);
    auto* titleLbl = new QLabel(u"Akun Super Admin"_s, header);
    titleLbl->setStyleSheet(
        u"font-size: 16px; font-weight: 700; color: %1; border: none;"_s.arg(p.textPrimary.name()));
    auto* subLbl = new QLabel(u"Tentukan username dan password untuk login pertama."_s, header);
    subLbl->setWordWrap(true);
    subLbl->setStyleSheet(u"font-size: 12px; color: %1; border: none;"_s.arg(p.textSecondary.name()));
    hCol->addWidget(titleLbl);
    hCol->addWidget(subLbl);
    root->addWidget(header);

    auto* body = new QWidget(card);
    auto* form = new QVBoxLayout(body);
    form->setContentsMargins(24, 18, 24, 18);
    form->setSpacing(8);

    auto* lblUser = new QLabel(u"USERNAME SUPER ADMIN *"_s, body);
    lblUser->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblUser);
    usernameEdit_ = new QLineEdit(body);
    usernameEdit_->setObjectName(u"SeedAdminUserEdit"_s);
    usernameEdit_->setFixedHeight(40);
    usernameEdit_->setText(u"superadmin"_s);
    usernameEdit_->setPlaceholderText(u"Username"_s);
    form->addWidget(usernameEdit_);

    auto* lblPass = new QLabel(u"PASSWORD SUPER ADMIN *"_s, body);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPass);
    passwordEdit_ = new QLineEdit(body);
    passwordEdit_->setObjectName(u"SeedAdminPassEdit"_s);
    passwordEdit_->setFixedHeight(40);
    passwordEdit_->setPlaceholderText(u"Password"_s);
    attachPasswordToggle(passwordEdit_);
    form->addWidget(passwordEdit_);

    auto* lblConfirm = new QLabel(u"KONFIRMASI PASSWORD *"_s, body);
    lblConfirm->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblConfirm);
    confirmEdit_ = new QLineEdit(body);
    confirmEdit_->setObjectName(u"SeedAdminConfirmEdit"_s);
    confirmEdit_->setFixedHeight(40);
    confirmEdit_->setPlaceholderText(u"Konfirmasi password"_s);
    attachPasswordToggle(confirmEdit_);
    form->addWidget(confirmEdit_);

    errorLbl_ = new QLabel(body);
    errorLbl_->setWordWrap(true);
    errorLbl_->setStyleSheet(u"color: #EF4444; font-size: 12px; font-weight: 600;"_s);
    errorLbl_->setVisible(false);
    form->addWidget(errorLbl_);

    root->addWidget(body);

    auto* footer = new QHBoxLayout();
    footer->setContentsMargins(0, 0, 0, 0);
    footer->setSpacing(0);

    auto* cancelBtn = new QPushButton(u"Batal"_s, card);
    cancelBtn->setFixedHeight(46);
    cancelBtn->setCursor(Qt::PointingHandCursor);
    cancelBtn->setStyleSheet(
        u"QPushButton { background-color: %1; color: %2; border: none; border-top: 1px solid %3; "
        "border-radius: 0px; font-size: 13px; font-weight: 600; } "
        "QPushButton:hover { background-color: %4; }"_s.arg(p.surface.name(), p.textPrimary.name(),
                                                            p.border.name(), p.surfaceHover.name()));
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    auto* okBtn = new QPushButton(u"Jalankan Seeder"_s, card);
    okBtn->setFixedHeight(46);
    okBtn->setCursor(Qt::PointingHandCursor);
    okBtn->setStyleSheet(
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-top: 1px solid %1; "
        "border-radius: 0px; font-size: 13px; font-weight: 700; } "
        "QPushButton:hover { background-color: %2; }"_s.arg(p.accent.name(), p.accentHover.name()));
    connect(okBtn, &QPushButton::clicked, this, &SuperAdminSeedDialog::validateAndAccept);

    footer->addWidget(cancelBtn, 1);
    footer->addWidget(okBtn, 1);
    root->addLayout(footer);

    connect(usernameEdit_, &QLineEdit::returnPressed, this, [this]() { passwordEdit_->setFocus(); });
    connect(passwordEdit_, &QLineEdit::returnPressed, this, [this]() { confirmEdit_->setFocus(); });
    connect(confirmEdit_, &QLineEdit::returnPressed, this, &SuperAdminSeedDialog::validateAndAccept);

    passwordEdit_->setFocus();
}

QString SuperAdminSeedDialog::username() const {
    return usernameEdit_->text().trimmed();
}

QString SuperAdminSeedDialog::password() const {
    return passwordEdit_->text();
}

void SuperAdminSeedDialog::validateAndAccept() {
    errorLbl_->setVisible(false);
    if (usernameEdit_->text().trimmed().isEmpty()) {
        errorLbl_->setText(u"Username Super Admin wajib diisi."_s);
        errorLbl_->setVisible(true);
        usernameEdit_->setFocus();
        return;
    }
    if (passwordEdit_->text().size() < 4) {
        errorLbl_->setText(u"Password minimal 4 karakter."_s);
        errorLbl_->setVisible(true);
        passwordEdit_->setFocus();
        return;
    }
    if (passwordEdit_->text() != confirmEdit_->text()) {
        errorLbl_->setText(u"Konfirmasi password tidak sama."_s);
        errorLbl_->setVisible(true);
        confirmEdit_->setFocus();
        return;
    }
    accept();
}

DbPassphraseDialog::DbPassphraseDialog(const QString& dbPath, ThemeMode theme, QWidget* parent)
    : QDialog(parent), theme_(theme) {
    setWindowTitle(u"Passphrase Database"_s);
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setModal(true);
    setFixedWidth(440);

    const auto p = SalaryTheme::colors(theme_);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* card = new QFrame(this);
    card->setObjectName(u"DbPassphraseCard"_s);
    card->setStyleSheet(
        u"QFrame#DbPassphraseCard { background-color: %1; border: 1px solid %2; border-radius: 0px; }"_s.arg(
            p.bgSecondary.name(), p.border.name()));
    outer->addWidget(card);

    auto* root = new QVBoxLayout(card);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* header = new QFrame(card);
    header->setStyleSheet(
        u"QFrame { background: transparent; border: none; border-bottom: 1px solid %1; }"_s.arg(p.border.name()));
    auto* hCol = new QVBoxLayout(header);
    hCol->setContentsMargins(24, 18, 24, 14);
    hCol->setSpacing(4);
    auto* titleLbl = new QLabel(u"Masukkan Passphrase"_s, header);
    titleLbl->setStyleSheet(
        u"font-size: 16px; font-weight: 700; color: %1; border: none;"_s.arg(p.textPrimary.name()));
    auto* subLbl = new QLabel(dbPath, header);
    subLbl->setWordWrap(true);
    subLbl->setStyleSheet(u"font-size: 11.5px; color: %1; border: none;"_s.arg(p.textSecondary.name()));
    hCol->addWidget(titleLbl);
    hCol->addWidget(subLbl);
    root->addWidget(header);

    auto* body = new QWidget(card);
    auto* form = new QVBoxLayout(body);
    form->setContentsMargins(24, 18, 24, 18);
    form->setSpacing(8);

    auto* lblPass = new QLabel(u"PASSPHRASE DATABASE *"_s, body);
    lblPass->setObjectName(u"FormFieldLabel"_s);
    form->addWidget(lblPass);

    passEdit_ = new QLineEdit(body);
    passEdit_->setObjectName(u"SwitchDbPassEdit"_s);
    passEdit_->setFixedHeight(40);
    passEdit_->setPlaceholderText(u"Passphrase"_s);
    attachPasswordToggle(passEdit_);
    form->addWidget(passEdit_);
    root->addWidget(body);

    auto* footer = new QHBoxLayout();
    footer->setContentsMargins(0, 0, 0, 0);
    footer->setSpacing(0);

    auto* cancelBtn = new QPushButton(u"Batal"_s, card);
    cancelBtn->setFixedHeight(46);
    cancelBtn->setCursor(Qt::PointingHandCursor);
    cancelBtn->setStyleSheet(
        u"QPushButton { background-color: %1; color: %2; border: none; border-top: 1px solid %3; "
        "border-radius: 0px; font-size: 13px; font-weight: 600; } "
        "QPushButton:hover { background-color: %4; }"_s.arg(p.surface.name(), p.textPrimary.name(),
                                                            p.border.name(), p.surfaceHover.name()));
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    auto* okBtn = new QPushButton(u"Buka Database"_s, card);
    okBtn->setFixedHeight(46);
    okBtn->setCursor(Qt::PointingHandCursor);
    okBtn->setStyleSheet(
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-top: 1px solid %1; "
        "border-radius: 0px; font-size: 13px; font-weight: 700; } "
        "QPushButton:hover { background-color: %2; }"_s.arg(p.accent.name(), p.accentHover.name()));
    connect(okBtn, &QPushButton::clicked, this, &DbPassphraseDialog::validateAndAccept);
    connect(passEdit_, &QLineEdit::returnPressed, this, &DbPassphraseDialog::validateAndAccept);

    footer->addWidget(cancelBtn, 1);
    footer->addWidget(okBtn, 1);
    root->addLayout(footer);

    passEdit_->setFocus();
}

QString DbPassphraseDialog::passphrase() const {
    return passEdit_->text();
}

void DbPassphraseDialog::validateAndAccept() {
    if (passEdit_->text().isEmpty()) {
        FramelessModalDialog::notice(u"Passphrase Diperlukan"_s,
                                     u"Database terenkripsi wajib menggunakan passphrase."_s, theme_, this);
        passEdit_->setFocus();
        return;
    }
    accept();
}

} // namespace salaryreport::views
