#pragma once

#include <QString>
#include <QWidget>

namespace salaryreport::views {

class ISubTabPage : public QWidget {
    Q_OBJECT
public:
    explicit ISubTabPage(QWidget* parent = nullptr) : QWidget(parent) {}
    ~ISubTabPage() override = default;

    virtual void refreshData() = 0;
    virtual QString addTooltip() const = 0;
    virtual void onAddRequested() = 0;

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);
};

} // namespace salaryreport::views
