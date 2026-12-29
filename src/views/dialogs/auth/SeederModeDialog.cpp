#include "views/dialogs/auth/SeederModeDialog.h"

#include <QEvent>
#include <QFrame>
#include <QKeyEvent>
#include <QLabel>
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
    auto* subLbl = new QLabel(u"Gunakan ↑ / ↓ untuk memilih, Enter untuk menjalankan, Esc untuk batal."_s, header);
    subLbl->setWordWrap(true);
    subLbl->setStyleSheet(u"font-size: 12px; color: %1; border: none;"_s.arg(p.textSecondary.name()));
    hCol->addWidget(titleLbl);
    hCol->addWidget(subLbl);

    options_ = {
        {Mode::Base, u"Data Kosong (Base)"_s,
         u"Akun admin (admin/admin123), role, permissions, perusahaan & cabang utama, komponen gaji, pajak, dan mapping Excel dasar."_s},
        {Mode::Demo, u"Full Demo (40 Karyawan & Gaji)"_s,
         u"Seluruh data base ditambah struktur departemen/divisi/jabatan, 40 akun karyawan lengkap email & tgl lahir, SMTP demo, serta 2 batch gaji (Nov & Des 2026) 80 slip."_s},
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
        {Mode::Latest, u"Migrasi Terbaru (Auto-Migrasi Aktif)"_s,
         u"Nonaktif: seluruh migrasi skema dijalankan otomatis saat setup awal."_s},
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
        const bool isDisabled = (opt.mode == Mode::Latest);
        auto* item = new QListWidgetItem(list_);
        if (isDisabled) {
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled & ~Qt::ItemIsSelectable);
        }
        auto* rowCard = new QFrame(list_);
        rowCard->setObjectName(u"MigrateListCard"_s);
        auto* col = new QVBoxLayout(rowCard);
        col->setContentsMargins(20, 14, 20, 14);
        col->setSpacing(4);

        auto* t = new QLabel(opt.title, rowCard);
        t->setStyleSheet(u"font-size: 14px; font-weight: 700; color: %1; border: none; background: transparent;"_s.arg(
            isDisabled ? p.textSecondary.name() : p.textPrimary.name()));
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
    selectedMode_ = Mode::ResetAll;
    list_->setCurrentRow(1);

    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row < options_.size() && options_[row].mode != Mode::Latest) {
            selectedMode_ = options_[row].mode;
            updateCardVisuals();
        }
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
        if (it && (it->flags() & Qt::ItemIsEnabled)) acceptSelection();
    });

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
        const bool disabled = (options_[i].mode == Mode::Latest);
        const bool active = (!disabled && i == activeRow);
        w->setStyleSheet(u"QFrame#MigrateListCard { background-color: %1; border: none; border-radius: 0px; "
                         "border-bottom: 1px solid %2; border-left: %3px solid %4; }"_s
                             .arg(disabled ? p.bgPrimary.name() : (active ? p.surfaceHover.name() : p.surface.name()),
                                  p.border.name())
                             .arg(active ? 4 : 0)
                             .arg(p.accent.name()));
        w->setEnabled(!disabled);
    }
}

void MigrateModeDialog::acceptSelection() {
    const int row = list_->currentRow();
    if (row >= 0 && row < options_.size() && options_[row].mode != Mode::Latest) {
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

} // namespace salaryreport::views
