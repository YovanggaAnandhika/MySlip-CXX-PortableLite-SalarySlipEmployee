#pragma once

#include "views/theme/SalaryTheme.h"

#include <QWidget>

namespace salaryreport::views {
class LazySubTabHost;
}

namespace salaryreport::views::master {

class MasterPanel : public QWidget {
    Q_OBJECT
public:
    explicit MasterPanel(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent = nullptr);
    void setTenantContext(const QString& corpId, const QString& branchId);

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    LazySubTabHost* tabHost_{nullptr};
};

} // namespace salaryreport::views::master
