#pragma once

#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryModels.h"
#include "views/theme/SalaryTheme.h"

#include <QImage>
#include <QPoint>
#include <QWidget>

class QComboBox;
class QFrame;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace salaryreport::views {

class SalarySlipDetailTab : public QWidget {
    Q_OBJECT
public:
    explicit SalarySlipDetailTab(const QString& itemId, const QString& corpName, const QString& branchName,
                                 ThemeMode mode, QWidget* parent = nullptr);

    static SalarySlipDetailTab* createBlankTemplatePreview(const QString& corpName, const QString& branchName,
                                                           ThemeMode mode, QWidget* parent = nullptr);

    void setThemeMode(ThemeMode mode);

signals:
    void itemUpdated(const QString& batchId);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    SalarySlipDetailTab(const QString& itemId, const QString& corpName, const QString& branchName, ThemeMode mode,
                        bool isBlankTemplate, QWidget* parent);

    void setupUi();
    void loadData();
    void rebuildDetailSheet();
    void refreshPreviewImage();
    void updatePreviewPixmap();
    void applyThemeToPreviewPane();

    void onDownloadPdf();
    void onSendEmail();
    void onCopySummary();

    QString itemId_;
    QString corpName_;
    QString branchName_;
    ThemeMode mode_{ThemeMode::Dark};
    bool isBlankTemplate_{false};

    modules::salary::InvoiceSalaryRecord batch_;
    modules::salary::InvoiceSalaryItemRecord item_;
    QImage previewImage_;

    bool fitToWidth_{true};
    double zoomFactor_{1.0};
    modules::salary::PdfPaperSize paperSize_{modules::salary::PdfPaperSize::A4};
    bool panning_{false};
    QPoint panStartPos_;
    int panStartH_{0};
    int panStartV_{0};

    QLabel* headerTitleLbl_{nullptr};
    QLabel* headerSubLbl_{nullptr};

    QScrollArea* detailScroll_{nullptr};
    QWidget* detailCanvas_{nullptr};
    QVBoxLayout* detailLayout_{nullptr};

    QWidget* previewToolbar_{nullptr};
    QLabel* previewMetaLbl_{nullptr};
    QComboBox* paperSizeCombo_{nullptr};
    QLabel* zoomLbl_{nullptr};
    QPushButton* fitBtn_{nullptr};
    QScrollArea* previewScroll_{nullptr};
    QFrame* paperFrame_{nullptr};
    QLabel* paperImgLbl_{nullptr};
    QPushButton* bottomDownloadBtn_{nullptr};
    QPushButton* bottomEmailBtn_{nullptr};
};

} // namespace salaryreport::views
