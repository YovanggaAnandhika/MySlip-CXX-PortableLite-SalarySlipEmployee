#pragma once

#include "views/theme/SalaryTheme.h"

#include <QDialog>

class QLabel;
class QLineEdit;

namespace salaryreport::views {

class SuperAdminSeedDialog : public QDialog {
    Q_OBJECT
public:
    explicit SuperAdminSeedDialog(ThemeMode theme, QWidget* parent = nullptr);
    QString username() const;
    QString password() const;

private slots:
    void validateAndAccept();

private:
    QLineEdit* usernameEdit_{nullptr};
    QLineEdit* passwordEdit_{nullptr};
    QLineEdit* confirmEdit_{nullptr};
    QLabel* errorLbl_{nullptr};
};

} // namespace salaryreport::views
