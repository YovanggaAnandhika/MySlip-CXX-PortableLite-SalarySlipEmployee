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

class CorporationListTab : public ISubTabPage {
    Q_OBJECT
public:
    explicit CorporationListTab(ThemeMode mode, QWidget* parent = nullptr);

    void refreshData() override;
    QString addTooltip() const override;
    void onAddRequested() override;

private:
    void openForm(const modules::organization::CorporationRecord* existing = nullptr);
    ThemeMode mode_;
    QVector<modules::organization::CorporationRecord> items_;
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
};

} // namespace salaryreport::views::master
