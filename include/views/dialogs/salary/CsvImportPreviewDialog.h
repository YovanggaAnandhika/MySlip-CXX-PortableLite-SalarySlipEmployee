#pragma once

#include "modules/salary/SalaryModels.h"
#include "views/dialogs/common/FramelessModalDialog.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QSpinBox;
class QTableWidget;

namespace salaryreport::views {

class PaginationBar;

class CsvImportPreviewDialog : public FramelessModalDialog {
    Q_OBJECT
public:
    explicit CsvImportPreviewDialog(const QString& corpId, const QString& branchId, const QString& csvFilePath,
                                    ThemeMode mode, QWidget* parent = nullptr);

    int selectedMonth() const;
    int selectedYear() const;
    QString sourceFilename() const { return sourceFilename_; }
    QVector<modules::salary::InvoiceSalaryItemRecord> parsedItems() const { return items_; }

private:
    void reloadPreview();
    void renderCurrentPage();

    QString corpId_;
    QString branchId_;
    QString csvFilePath_;
    QString sourceFilename_;
    QVector<modules::salary::InvoiceSalaryItemRecord> items_;

    QComboBox* monthCombo_{nullptr};
    QSpinBox* yearSpin_{nullptr};
    QDoubleSpinBox* ppnSpin_{nullptr};
    QLabel* summaryLbl_{nullptr};
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
};

} // namespace salaryreport::views
