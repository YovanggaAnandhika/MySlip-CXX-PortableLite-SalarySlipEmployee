#pragma once

#include "modules/salary/SalaryModels.h"
#include "views/theme/SalaryTheme.h"

#include <QVector>
#include <QWidget>
#include <atomic>
#include <memory>

class QTableWidget;

namespace salaryreport::views {

class PaginationBar;

class SalaryBatchListPanel : public QWidget {
    Q_OBJECT
public:
    explicit SalaryBatchListPanel(const QString& corpId, const QString& branchId, const QString& corpName,
                                  const QString& branchName, const QString& accountId, ThemeMode mode,
                                  QWidget* parent = nullptr);

    void setTenantContext(const QString& corpId, const QString& branchId, const QString& corpName,
                          const QString& branchName);

signals:
    void openBatchRequested(const QString& batchId, const QString& batchLabel);
    void openBlankSlipPreviewRequested();
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private slots:
    void onImportCsv();
    void onDownloadTemplateCsv();
    void refresh();

private:
    void openManualBatchFormTab(const modules::salary::InvoiceSalaryRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    QString corpName_;
    QString branchName_;
    QString accountId_;
    ThemeMode mode_{ThemeMode::Dark};
    QVector<modules::salary::InvoiceSalaryRecord> batches_;
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
    std::shared_ptr<std::atomic_uint64_t> loadGen_{std::make_shared<std::atomic_uint64_t>(0)};
};

} // namespace salaryreport::views
