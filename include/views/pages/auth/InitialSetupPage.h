#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;

namespace salaryreport::views {

class InitialSetupPage : public QWidget {
    Q_OBJECT
public:
    explicit InitialSetupPage(QWidget* parent = nullptr);
    void refreshFromConfig();

signals:
    void setupCompleted();
    void backToLogin();

private slots:
    void onCreateSetup();

private:
    QLineEdit* dbPathEdit_{nullptr};
    QLineEdit* dbPassEdit_{nullptr};
    QLineEdit* corpCodeEdit_{nullptr};
    QLineEdit* corpNameEdit_{nullptr};
    QLineEdit* branchCodeEdit_{nullptr};
    QLineEdit* branchNameEdit_{nullptr};
    QLineEdit* adminUserEdit_{nullptr};
    QLineEdit* adminNameEdit_{nullptr};
    QLineEdit* adminEmailEdit_{nullptr};
    QLineEdit* adminPassEdit_{nullptr};
    QLabel* errorLbl_{nullptr};
};

} // namespace salaryreport::views
