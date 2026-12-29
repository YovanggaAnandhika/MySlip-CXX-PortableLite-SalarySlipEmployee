#pragma once

#include "views/theme/SalaryTheme.h"

#include <QWidget>

class QKeyEvent;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QStackedWidget;

namespace salaryreport::views {

class ToggleSwitch;

class InitialSetupPage : public QWidget {
    Q_OBJECT
public:
    explicit InitialSetupPage(QWidget* parent = nullptr);
    void refreshFromConfig();
    void setThemeMode(ThemeMode mode);

signals:
    void setupCompleted();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void goToStep(int step);
    void onNextFromPath();
    void onCreateSetup();
    void updatePasswordFeedback();

private:
    void updateStepVisuals();
    void setErrorMessage(const QString& msg);

    ThemeMode mode_{ThemeMode::Light};
    QWidget* topBar_{nullptr};
    QWidget* bottomBar_{nullptr};
    QLabel* stepCountLbl_{nullptr};
    QWidget* dot1_{nullptr};
    QWidget* dot2_{nullptr};
    QStackedWidget* stepStack_{nullptr};
    QLineEdit* dbPathEdit_{nullptr};
    QLineEdit* dbPassEdit_{nullptr};
    QLineEdit* dbPassConfirmEdit_{nullptr};
    QWidget* strengthWrap_{nullptr};
    QWidget* strengthSegs_[4]{nullptr, nullptr, nullptr, nullptr};
    QLabel* strengthLbl_{nullptr};
    QWidget* weakApproveRow_{nullptr};
    ToggleSwitch* weakApproveSwitch_{nullptr};
    QWidget* matchIndicator_{nullptr};
    QWidget* matchDot_{nullptr};
    QLabel* matchLbl_{nullptr};
    QProgressBar* progressBar_{nullptr};
    QLabel* errorLbl1_{nullptr};
    QLabel* errorLbl2_{nullptr};
    QPushButton* backBtn_{nullptr};
    QPushButton* nextBtn_{nullptr};
    QPushButton* submitBtn_{nullptr};
};

} // namespace salaryreport::views
