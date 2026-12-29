#pragma once

#include "modules/auth/AuthModels.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;

namespace salaryreport::views {

class LocalConfigDrawer;

class LoginPage : public QWidget {
    Q_OBJECT
public:
    explicit LoginPage(ThemeMode mode, QWidget* parent = nullptr);

    void setThemeMode(ThemeMode mode);
    void refreshDbStatus();
    void resetForm();

signals:
    void loginSucceeded(const modules::auth::SessionRecord& session);
    void initialSetupRequested();
    void migrateFreshRequested();
    void themeToggleRequested();

private slots:
    void onLoginClicked();

private:
    ThemeMode mode_{ThemeMode::Light};
    LocalConfigDrawer* drawer_{nullptr};
    QLabel* dbStatusLbl_{nullptr};
    QLineEdit* usernameEdit_{nullptr};
    QLineEdit* passwordEdit_{nullptr};
    QLabel* errorLbl_{nullptr};
    QPushButton* loginBtn_{nullptr};
    QPushButton* setupBtn_{nullptr};
    QPushButton* configBtn_{nullptr};
};

} // namespace salaryreport::views
