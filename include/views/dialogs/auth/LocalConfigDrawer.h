#pragma once

#include "database/LocalDbConfig.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>

class QLabel;
class QPropertyAnimation;
class QPushButton;

namespace salaryreport::views {

class LocalConfigDrawer : public QWidget {
    Q_OBJECT
public:
    explicit LocalConfigDrawer(ThemeMode initialTheme, QWidget* parent = nullptr);

    void setThemeMode(ThemeMode mode);
    void openDrawer();
    void closeDrawer();
    void refreshState();
    bool isOpen() const { return isOpen_; }

signals:
    void databaseReady();
    void migrateFreshCompleted();
    void closed();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void setupUi();
    void applyTheme();
    void loadFromSettings();
    void updateSeederVisibility();
    bool hasSeededAccounts() const;

    ThemeMode theme_{ThemeMode::Dark};
    bool isOpen_{false};
    QWidget* overlay_{nullptr};
    QPropertyAnimation* slideAnim_{nullptr};

    QLabel* titleLbl_{nullptr};
    QLabel* subLbl_{nullptr};
    QLabel* dbPathValueLbl_{nullptr};
    QLabel* statusLbl_{nullptr};
    QPushButton* chooseDbBtn_{nullptr};
    QPushButton* migrateBtn_{nullptr};
    QPushButton* seedBtn_{nullptr};
    QPushButton* doneBtn_{nullptr};
    QPushButton* closeBtn_{nullptr};
};

} // namespace salaryreport::views
