#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QStackedWidget;

namespace salaryreport::views {

class InitialSetupPage : public QWidget {
    Q_OBJECT
public:
    explicit InitialSetupPage(QWidget* parent = nullptr);
    void refreshFromConfig();

signals:
    void setupCompleted();

private slots:
    void goToStep(int step);
    void onNextFromPath();
    void onCreateSetup();

private:
    QLabel* step1Badge_{nullptr};
    QLabel* step2Badge_{nullptr};
    QStackedWidget* stepStack_{nullptr};
    QLineEdit* dbPathEdit_{nullptr};
    QLineEdit* dbPassEdit_{nullptr};
    QLineEdit* dbPassConfirmEdit_{nullptr};
    QProgressBar* progressBar_{nullptr};
    QLabel* errorLbl_{nullptr};
    QPushButton* backBtn_{nullptr};
    QPushButton* nextBtn_{nullptr};
    QPushButton* submitBtn_{nullptr};
};

} // namespace salaryreport::views
