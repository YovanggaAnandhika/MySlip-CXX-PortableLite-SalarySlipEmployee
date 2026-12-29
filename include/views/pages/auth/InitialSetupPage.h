#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;

namespace salaryreport::views {

class InitialSetupPage : public QWidget {
    Q_OBJECT
public:
    explicit InitialSetupPage(QWidget* parent = nullptr);
    void refreshFromConfig();

signals:
    void setupCompleted();

private slots:
    void onCreateSetup();

private:
    QLineEdit* dbPathEdit_{nullptr};
    QLineEdit* dbPassEdit_{nullptr};
    QLineEdit* dbPassConfirmEdit_{nullptr};
    QProgressBar* progressBar_{nullptr};
    QLabel* errorLbl_{nullptr};
    QPushButton* submitBtn_{nullptr};
};

} // namespace salaryreport::views
