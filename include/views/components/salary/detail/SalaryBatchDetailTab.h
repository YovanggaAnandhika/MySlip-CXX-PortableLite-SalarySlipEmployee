#pragma once

#include "modules/salary/SalaryModels.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>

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

private:
    void renderCurrentPage();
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
};

} // namespace salaryreport::views
