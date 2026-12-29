#pragma once

#include "database/LocalDbConfig.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>

class QLabel;
class QLineEdit;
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
    bool isOpen() const { return isOpen_; }

signals:
    void saved(const database::LocalDbConfig& config);
    void databaseReady();
    void closed();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void setupUi();
    void applyTheme();
    void loadFromSettings();
    void onBrowseSqlite();
    void onTestAndSave(bool runMigrate);

    ThemeMode theme_{ThemeMode::Dark};
    bool isOpen_{false};
    QWidget* overlay_{nullptr};
    QPropertyAnimation* slideAnim_{nullptr};

    QLabel* titleLbl_{nullptr};
    QLabel* subLbl_{nullptr};
    QLineEdit* sqlitePathEdit_{nullptr};
    QPushButton* browseBtn_{nullptr};
    QLineEdit* passphraseEdit_{nullptr};
    QLabel* statusLbl_{nullptr};
    QPushButton* testBtn_{nullptr};
    QPushButton* migrateBtn_{nullptr};
    QPushButton* seedBtn_{nullptr};
    QPushButton* saveBtn_{nullptr};
    QPushButton* closeBtn_{nullptr};
};

} // namespace salaryreport::views
