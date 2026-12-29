#pragma once

#include "views/theme/SalaryTheme.h"

#include <QWidget>

class QTableWidget;

namespace salaryreport::views {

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

private slots:
    void onImportCsv();
    void onDownloadBlankPdf();
    void refresh();

private:
    QString corpId_;
    QString branchId_;
    QString corpName_;
    QString branchName_;
    QString accountId_;
    ThemeMode mode_{ThemeMode::Dark};
    QTableWidget* table_{nullptr};
};

} // namespace salaryreport::views
