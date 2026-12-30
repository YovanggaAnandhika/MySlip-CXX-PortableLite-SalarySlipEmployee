#pragma once

#include "modules/auth/AccountSpreadsheetImporter.h"
#include "views/theme/SalaryTheme.h"

#include <QVector>
#include <QWidget>

class QLabel;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class QTableWidget;

namespace salaryreport::views::auth {

class AccountExcelImportTab final : public QWidget {
    Q_OBJECT
public:
    explicit AccountExcelImportTab(const QString& corpId, const QString& branchId, ThemeMode mode,
                                   QWidget* parent = nullptr);

signals:
    void importCompleted();
    void closeRequested();

private:
    void openFilePicker();
    void startParsingFile(const QString& filePath);
    void renderPreview();
    void onSaveImport();

    QString corpId_;
    QString branchId_;
    ThemeMode mode_{ThemeMode::Dark};
    QString filePath_;
    modules::auth::AccountImportParseResult parseResult_;

    QStackedWidget* stack_{nullptr};
    QWidget* dropZone_{nullptr};
    QLabel* dropTitleLbl_{nullptr};
    QLabel* dropSubLbl_{nullptr};
    QProgressBar* progressBar_{nullptr};
    QLabel* statusLbl_{nullptr};

    QLabel* summaryLbl_{nullptr};
    QTableWidget* previewTable_{nullptr};
    QPushButton* reuploadBtn_{nullptr};
    QPushButton* saveBtn_{nullptr};
};

} // namespace salaryreport::views::auth
