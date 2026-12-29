#pragma once

#include "modules/salary/SalaryModels.h"
#include "views/theme/SalaryTheme.h"

#include <QVector>
#include <QWidget>
#include <atomic>
#include <memory>

class QDoubleSpinBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;

namespace salaryreport::views {

class PaginationBar;
class RelationSuggestInput;

class SalaryExcelImportTab final : public QWidget {
    Q_OBJECT
public:
    explicit SalaryExcelImportTab(const QString& corpId, const QString& branchId, const QString& accountId,
                                  ThemeMode mode, QWidget* parent = nullptr);

signals:
    void batchSaved(const QString& batchId, const QString& periodLabel);
    void closeRequested();

private:
    void openFilePicker();
    void startParsingFile(const QString& filePath);
    void renderPreviewPage();
    void onSaveBatch();

    QString corpId_;
    QString branchId_;
    QString accountId_;
    ThemeMode mode_{ThemeMode::Dark};
    QString filePath_;
    modules::salary::CsvParseResult parseResult_;

    QStackedWidget* stageStack_{nullptr};
    QWidget* dropZone_{nullptr};
    QProgressBar* progressBar_{nullptr};
    QLabel* dropStatusLbl_{nullptr};

    QPushButton* changeFileBtn_{nullptr};
    QPushButton* saveBtn_{nullptr};
    RelationSuggestInput* monthSuggest_{nullptr};
    QSpinBox* yearSpin_{nullptr};
    QDoubleSpinBox* ppnSpin_{nullptr};
    QLabel* summaryLbl_{nullptr};
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
    std::shared_ptr<std::atomic_uint64_t> parseGen_{std::make_shared<std::atomic_uint64_t>(0)};
};

} // namespace salaryreport::views
