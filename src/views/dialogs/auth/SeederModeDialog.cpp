#include "views/dialogs/auth/SeederModeDialog.h"


#include <QEvent>
#include <QFrame>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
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

    auto* cardsHost = new QWidget(card);
    auto* cardsLayout = new QVBoxLayout(cardsHost);
    cardsLayout->setContentsMargins(0, 0, 0, 0);
    cardsLayout->setSpacing(0);

    for (int i = 0; i < options_.size(); ++i) {
        const auto& opt = options_[i];
        auto* rowCard = new QFrame(cardsHost);
        rowCard->setObjectName(u"SeederListCard"_s);
        rowCard->setCursor(Qt::PointingHandCursor);
        rowCard->setProperty("seederIndex", i);
        rowCard->installEventFilter(this);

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

        cardsLayout->addWidget(rowCard);
        cards_.push_back(rowCard);
    }

    activeIndex_ = 1; // Default ke Demo agar langsung siap pakai 40 karyawan
    selectedMode_ = options_[activeIndex_].mode;

    runBtn_ = new QPushButton(u"ISI DATA AWAL"_s, card);
    runBtn_->setCursor(Qt::PointingHandCursor);
    runBtn_->setStyleSheet(
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-top: 1px solid %2; "
        "border-radius: 0px; min-height: 44px; max-height: 44px; font-size: 12px; font-weight: 700; letter-spacing: 0.8px; }"
        "QPushButton:hover { background-color: %3; }"_s.arg(p.accent.name(), p.border.name(), p.accentHover.name()));
    connect(runBtn_, &QPushButton::clicked, this, &SeederModeDialog::acceptSelection);

    root->addWidget(header);
    root->addWidget(cardsHost);
    root->addWidget(runBtn_);

    updateCardVisuals();
    setFocusPolicy(Qt::StrongFocus);
    setFocus();
}

void SeederModeDialog::updateCardVisuals() {
    const auto p = SalaryTheme::colors(theme_);
    for (int i = 0; i < cards_.size(); ++i) {
        QFrame* w = cards_[i];
        if (!w) continue;
        const bool active = (i == activeIndex_);
        w->setStyleSheet(u"QFrame#SeederListCard { background-color: %1; border: none; border-radius: 0px; "
                         "border-bottom: 1px solid %2; border-left: %3px solid %4; }"_s
                             .arg(active ? p.surfaceHover.name() : p.surface.name(), p.border.name())
                             .arg(active ? 4 : 0)
                             .arg(p.accent.name()));
    }
}

void SeederModeDialog::acceptSelection() {
    if (activeIndex_ >= 0 && activeIndex_ < options_.size()) selectedMode_ = options_[activeIndex_].mode;
    accept();
}

bool SeederModeDialog::eventFilter(QObject* watched, QEvent* event) {
    if (auto* card = qobject_cast<QFrame*>(watched)) {
        const QVariant idxVar = card->property("seederIndex");
        if (idxVar.isValid()) {
            const int idx = idxVar.toInt();
            if (event->type() == QEvent::MouseButtonPress) {
                activeIndex_ = idx;
                selectedMode_ = options_[activeIndex_].mode;
                updateCardVisuals();
                setFocus();
                return true;
            }
            if (event->type() == QEvent::MouseButtonDblClick) {
                activeIndex_ = idx;
                acceptSelection();
                return true;
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}

void SeederModeDialog::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Up && !options_.isEmpty()) {
        activeIndex_ = (activeIndex_ - 1 + options_.size()) % options_.size();
        selectedMode_ = options_[activeIndex_].mode;
        updateCardVisuals();
        return;
    }
    if (event->key() == Qt::Key_Down && !options_.isEmpty()) {
        activeIndex_ = (activeIndex_ + 1) % options_.size();
        selectedMode_ = options_[activeIndex_].mode;
        updateCardVisuals();
        return;
    }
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
