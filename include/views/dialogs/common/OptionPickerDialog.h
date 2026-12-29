#pragma once

#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/SalaryTheme.h"

#include <QEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QVector>

namespace salaryreport::views {

class OptionPickerDialog final : public FramelessModalDialog {
    Q_OBJECT
public:
    struct Item {
        QString id;
        QString title;
        QString subtitle;
    };

    OptionPickerDialog(const QString& title, const QString& subtitle, const QVector<Item>& items,
                       const QString& currentId, bool allowReset, ThemeMode mode, QWidget* parent = nullptr)
        : FramelessModalDialog(title, mode, parent), items_(items) {
        setMinimumSize(440, 390);
        setMaximumHeight(540);

        const auto c = SalaryTheme::colors(mode);
        bodyLayout()->setContentsMargins(0, 14, 0, 0);
        bodyLayout()->setSpacing(10);

        auto* headerWrap = new QWidget(bodyWidget());
        auto* headerLay = new QVBoxLayout(headerWrap);
        headerLay->setContentsMargins(20, 0, 20, 0);
        headerLay->setSpacing(6);

        auto* subLbl = new QLabel(subtitle, headerWrap);
        subLbl->setWordWrap(true);
        subLbl->setObjectName(QStringLiteral("MutedLbl"));

        searchEdit_ = new QLineEdit(headerWrap);
        searchEdit_->setPlaceholderText(QStringLiteral("Ketik untuk mencari..."));
        searchEdit_->setClearButtonEnabled(true);
        searchEdit_->setFixedHeight(36);

        headerLay->addWidget(subLbl);
        headerLay->addWidget(searchEdit_);

        listWidget_ = new QListWidget(bodyWidget());
        listWidget_->setStyleSheet(
            QStringLiteral("QListWidget { background-color: %1; border: none; border-top: 1px solid %2; "
                           "border-radius: 0px; padding: 4px 0px; outline: none; }"
                           "QListWidget::item { padding: 10px 20px; border-radius: 0px; color: %3; font-size: 13px; "
                           "font-weight: 600; }"
                           "QListWidget::item:selected { background-color: %4; color: #FFFFFF; }")
                .arg(c.surface.name(), c.border.name(), c.textPrimary.name(), c.accent.name()));

        populateList(QString(), currentId);

        connect(searchEdit_, &QLineEdit::textChanged, this,
                [this, currentId](const QString& text) { populateList(text, currentId); });
        connect(listWidget_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) { acceptCurrent(); });
        searchEdit_->installEventFilter(this);
        listWidget_->installEventFilter(this);

        bodyLayout()->addWidget(headerWrap);
        bodyLayout()->addWidget(listWidget_, 1);

        auto* cancelBtn = addFooterButton(QStringLiteral("BATAL"), false, false);
        connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

        if (allowReset) {
            auto* resetBtn = addFooterButton(QStringLiteral("RESET DEFAULT"), false, true);
            connect(resetBtn, &QPushButton::clicked, this, [this]() {
                resetRequested_ = true;
                accept();
            });
        }

        auto* selectBtn = addFooterButton(QStringLiteral("PILIH"), true, false);
        connect(selectBtn, &QPushButton::clicked, this, [this]() { acceptCurrent(); });

        searchEdit_->setFocus();
        QTimer::singleShot(0, searchEdit_, [this]() {
            if (searchEdit_) searchEdit_->setFocus();
        });
    }

    QString selectedId() const { return selectedId_; }
    QString selectedTitle() const { return selectedTitle_; }
    bool resetRequested() const { return resetRequested_; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if ((watched == searchEdit_ || watched == listWidget_) && event->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if (ke->key() == Qt::Key_Down) {
                const int cur = listWidget_->currentRow();
                if (cur + 1 < listWidget_->count()) listWidget_->setCurrentRow(cur + 1);
                return true;
            }
            if (ke->key() == Qt::Key_Up) {
                const int cur = listWidget_->currentRow();
                if (cur > 0) listWidget_->setCurrentRow(cur - 1);
                return true;
            }
            if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                acceptCurrent();
                return true;
            }
        }
        return FramelessModalDialog::eventFilter(watched, event);
    }

private:
    void populateList(const QString& filter, const QString& currentId) {
        listWidget_->clear();
        const QString needle = filter.trimmed();
        int matchRow = -1;
        for (const auto& item : items_) {
            if (!needle.isEmpty() && !item.title.contains(needle, Qt::CaseInsensitive) &&
                !item.subtitle.contains(needle, Qt::CaseInsensitive)) {
                continue;
            }
            const QString label =
                item.subtitle.isEmpty() ? item.title : QStringLiteral("%1  (%2)").arg(item.title, item.subtitle);
            auto* row = new QListWidgetItem(label, listWidget_);
            row->setData(Qt::UserRole, item.id);
            row->setData(Qt::UserRole + 1, item.title);
            if (item.id == currentId) matchRow = listWidget_->count() - 1;
        }
        if (listWidget_->count() > 0) {
            listWidget_->setCurrentRow(matchRow >= 0 ? matchRow : 0);
        }
    }

    void acceptCurrent() {
        auto* row = listWidget_->currentItem();
        if (!row) return;
        selectedId_ = row->data(Qt::UserRole).toString();
        selectedTitle_ = row->data(Qt::UserRole + 1).toString();
        accept();
    }

    QVector<Item> items_;
    QLineEdit* searchEdit_{nullptr};
    QListWidget* listWidget_{nullptr};
    QString selectedId_;
    QString selectedTitle_;
    bool resetRequested_{false};
};

} // namespace salaryreport::views
