#include "views/components/common/RelationSuggestInput.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCompleter>
#include <QEvent>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListView>
#include <QMouseEvent>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTimer>

namespace salaryreport::views {

RelationSuggestInput::RelationSuggestInput(const QString& placeholder, QWidget* parent) : QWidget(parent) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    edit_ = new QLineEdit(this);
    edit_->setPlaceholderText(placeholder);
    edit_->setClearButtonEnabled(true);
    edit_->setFixedHeight(34);
    edit_->installEventFilter(this);
    layout->addWidget(edit_);

    model_ = new QStandardItemModel(this);
    completer_ = new QCompleter(model_, this);
    completer_->setCaseSensitivity(Qt::CaseInsensitive);
    completer_->setFilterMode(Qt::MatchContains);
    completer_->setCompletionMode(QCompleter::PopupCompletion);
    completer_->setMaxVisibleItems(10);

    auto* popup = new QListView();
    popup->setUniformItemSizes(true);
    completer_->setPopup(popup);
    edit_->setCompleter(completer_);
    if (qApp) {
        qApp->installEventFilter(this);
    }

    connect(edit_, &QLineEdit::textEdited, this, [this](const QString& text) {
        if (text.trimmed().isEmpty()) {
            showDefaultSuggestions();
            return;
        }
        if (showingDefaultTen_) {
            populateModel(-1);
        }
        completer_->setCompletionPrefix(text);
        completer_->complete();
    });

    connect(edit_, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (text.trimmed().isEmpty() && (!selectedId_.isEmpty() || !selectedExtra_.isNull())) {
            selectedId_.clear();
            selectedExtra_.clear();
            emit selectionChanged(QString(), QString());
        }
    });

    connect(completer_, QOverload<const QModelIndex&>::of(&QCompleter::activated), this,
            [this](const QModelIndex& index) {
                const QString id = index.data(Qt::UserRole).toString();
                const QString label = index.data(Qt::DisplayRole).toString();
                selectedId_ = id;
                selectedExtra_ = index.data(Qt::UserRole + 1);
                edit_->setText(label);
                emit selectionChanged(selectedId_, label);
            });
}

RelationSuggestInput::~RelationSuggestInput() {
    if (qApp) {
        qApp->removeEventFilter(this);
    }
    if (edit_) {
        edit_->removeEventFilter(this);
    }
}

bool RelationSuggestInput::eventFilter(QObject* watched, QEvent* event) {
    if (completer_ && completer_->popup() && completer_->popup()->isVisible()) {
        const auto type = event->type();
        if (type == QEvent::MouseButtonPress || type == QEvent::NonClientAreaMouseButtonPress) {
            const auto* me = static_cast<QMouseEvent*>(event);
            const QPoint gPos = me->globalPosition().toPoint();
            const QRect editRect(edit_->mapToGlobal(QPoint(0, 0)), edit_->size());
            const QRect popupRect(completer_->popup()->mapToGlobal(QPoint(0, 0)), completer_->popup()->size());
            if (!editRect.contains(gPos) && !popupRect.contains(gPos)) {
                completer_->popup()->hide();
                edit_->clearFocus();
            }
        } else if (type == QEvent::ApplicationDeactivate ||
                   (type == QEvent::WindowDeactivate && watched == edit_->window())) {
            completer_->popup()->hide();
        }
    }
    if (watched == edit_) {
        if (event->type() == QEvent::FocusIn || event->type() == QEvent::MouseButtonPress) {
            if (edit_->text().trimmed().isEmpty() && !options_.isEmpty()) {
                QTimer::singleShot(0, this, &RelationSuggestInput::showDefaultSuggestions);
            }
        } else if (event->type() == QEvent::FocusOut) {
            QTimer::singleShot(80, this, [this]() {
                if (!edit_ || !completer_ || !completer_->popup()) return;
                auto* popup = completer_->popup();
                if (!edit_->hasFocus() && !popup->hasFocus() && popup->isVisible()) {
                    popup->hide();
                }
            });
        }
    }
    return QWidget::eventFilter(watched, event);
}

void RelationSuggestInput::populateModel(int limit) {
    model_->clear();
    const int count = (limit > 0) ? qMin(limit, options_.size()) : options_.size();
    showingDefaultTen_ = (limit > 0 && options_.size() > limit);
    for (int i = 0; i < count; ++i) {
        const auto& opt = options_.at(i);
        auto* item = new QStandardItem(opt.label);
        item->setData(opt.id, Qt::UserRole);
        item->setData(opt.extra, Qt::UserRole + 1);
        model_->appendRow(item);
    }
}

void RelationSuggestInput::showDefaultSuggestions() {
    if (!edit_ || !edit_->hasFocus() || options_.isEmpty()) return;
    populateModel(10);
    completer_->setCompletionPrefix(QString());
    completer_->complete();
}

void RelationSuggestInput::setOptions(const QVector<SuggestOption>& options) {
    options_ = options;
    populateModel(edit_ && !edit_->text().trimmed().isEmpty() ? -1 : 10);
}

void RelationSuggestInput::setSelectedId(const QString& id) {
    selectedId_.clear();
    selectedExtra_.clear();
    if (id.isEmpty()) {
        edit_->clear();
        return;
    }
    for (const auto& opt : options_) {
        if (opt.id == id) {
            selectedId_ = opt.id;
            selectedExtra_ = opt.extra;
            edit_->setText(opt.label);
            return;
        }
    }
}

QString RelationSuggestInput::selectedLabel() const {
    return edit_->text().trimmed();
}

} // namespace salaryreport::views
