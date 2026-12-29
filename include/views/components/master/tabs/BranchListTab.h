#pragma once

#include "modules/organization/OrganizationModels.h"
#include "views/components/common/tabs/ISubTabPage.h"
#include "views/theme/SalaryTheme.h"

#include <QVector>

class QTableWidget;

namespace salaryreport::views {
class PaginationBar;
}

namespace salaryreport::views::master {

class BranchListTab : public ISubTabPage {
    Q_OBJECT
public:
    explicit BranchListTab(const QString& corpId, ThemeMode mode, QWidget* parent = nullptr);

    void refreshData() override;
    QString addTooltip() const override;
    void onAddRequested() override;
    void setTenantContext(const QString& corpId, const QString& branchId) override;

private:
    void openForm(const modules::organization::BranchRecord* existing = nullptr);
    QString corpId_;
    ThemeMode mode_;
    QVector<modules::organization::BranchRecord> items_;
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
};

} // namespace salaryreport::views::master
