#pragma once

#include "views/theme/SalaryTheme.h"

#include <QMainWindow>

class QStackedWidget;

namespace salaryreport::views {

class InitialSetupPage;
class LoginPage;
class SalaryWorkspacePage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    void applyTheme(ThemeMode mode);
    void toggleTheme();
    void tryAutoOpenDatabase();

    ThemeMode mode_{ThemeMode::Light};
    QStackedWidget* stack_{nullptr};
    LoginPage* loginPage_{nullptr};
    InitialSetupPage* initialSetupPage_{nullptr};
    SalaryWorkspacePage* workspacePage_{nullptr};
};

} // namespace salaryreport::views
