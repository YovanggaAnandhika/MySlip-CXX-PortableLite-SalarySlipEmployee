#pragma once

#include "modules/master/MasterConfigModels.h"
#include "views/components/common/tabs/ISubTabPage.h"
#include "views/theme/SalaryTheme.h"

#include <QVector>
#include <atomic>
#include <memory>

class QTableWidget;

namespace salaryreport::views {
class PaginationBar;
}

namespace salaryreport::views::master {

class SalaryComponentListTab : public ISubTabPage {
    Q_OBJECT
public:
    explicit SalaryComponentListTab(const QString& corpId, const QString& branchId, ThemeMode mode,
                                    QWidget* parent = nullptr);

    void refreshData() override;
    QString addTooltip() const override;
    void onAddRequested() override;
    void setTenantContext(const QString& corpId, const QString& branchId) override;

private:
    void openForm(const modules::master::SalaryComponentRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::master::SalaryComponentRecord> items_;
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
    std::shared_ptr<std::atomic_uint64_t> loadGen_{std::make_shared<std::atomic_uint64_t>(0)};
};

} // namespace salaryreport::views::master
