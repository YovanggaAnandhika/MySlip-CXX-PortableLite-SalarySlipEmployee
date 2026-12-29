#pragma once

#include <QString>
#include <QVariant>
#include <QVector>
#include <QWidget>

class QCompleter;
class QLineEdit;
class QStandardItemModel;

namespace salaryreport::views {

struct SuggestOption {
    QString id;
    QString label;
    QVariant extra;
};

class RelationSuggestInput : public QWidget {
    Q_OBJECT
public:
    explicit RelationSuggestInput(const QString& placeholder, QWidget* parent = nullptr);
    ~RelationSuggestInput() override;

    void setOptions(const QVector<SuggestOption>& options);
    void setSelectedId(const QString& id);
    QString selectedId() const { return selectedId_; }
    QString selectedLabel() const;
    QVariant selectedExtra() const { return selectedExtra_; }
    QLineEdit* lineEdit() const { return edit_; }

signals:
    void selectionChanged(const QString& id, const QString& label);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void populateModel(int limit);
    void showDefaultSuggestions();

    QLineEdit* edit_{nullptr};
    QStandardItemModel* model_{nullptr};
    QCompleter* completer_{nullptr};
    QVector<SuggestOption> options_;
    QString selectedId_;
    QVariant selectedExtra_;
    bool showingDefaultTen_{false};
};

} // namespace salaryreport::views
