#pragma once

#include "modules/salary/SalaryModels.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>
#include <atomic>
#include <memory>

class QLabel;
class QTableWidget;

namespace salaryreport::views {

class PaginationBar;

class SalaryBatchDetailTab : public QWidget {
    Q_OBJECT
public:
    explicit SalaryBatchDetailTab(const QString& batchId, const QString& corpName, const QString& branchName,
                                  ThemeMode mode, QWidget* parent = nullptr);

    QString batchId() const { return batchId_; }

public slots:
    void refresh();

signals:
    void openSlipDetailRequested(const QString& itemId, const QString& tabTitle);
    void openBlankSlipPreviewRequested();
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void renderCurrentPage();
    void openManualSlipFormTab(const QString& existingItemId = {});
    void onDownloadPdfForItem(const QString& itemId);
    void onSendEmailForItem(const QString& itemId);

    QString batchId_;
    QString corpName_;
    QString branchName_;
    ThemeMode mode_{ThemeMode::Dark};
    modules::salary::InvoiceSalaryRecord batch_;
    QVector<modules::salary::InvoiceSalaryItemRecord> items_;

    QLabel* headerLbl_{nullptr};
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
    std::shared_ptr<std::atomic_uint64_t> loadGen_{std::make_shared<std::atomic_uint64_t>(0)};
};

} // namespace salaryreport::views
