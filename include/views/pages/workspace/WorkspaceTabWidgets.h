#pragma once

#include "views/theme/SalaryTheme.h"

#include <QTabBar>
#include <QTabWidget>
#include <functional>

class QLabel;

namespace salaryreport::views {

class WorkspaceTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit WorkspaceTabBar(QWidget* parent = nullptr);
    void setThemeColors(const ThemeColors& colors);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void paintTab(QPainter& painter, int index);
    ThemeColors colors_{SalaryTheme::colors(ThemeMode::Dark)};
};

class WorkspaceEmptyState : public QWidget {
    Q_OBJECT
public:
    explicit WorkspaceEmptyState(const std::function<void(int, const QString&)>& openFn, QWidget* parent = nullptr);
};

class WorkspaceTabWidget : public QTabWidget {
    Q_OBJECT
public:
    explicit WorkspaceTabWidget(QWidget* parent = nullptr);

    void setThemeMode(ThemeMode mode);
    void setEmptyOverlay(QWidget* overlay);
    void setEmptyState(bool empty);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    WorkspaceTabBar* bar_{nullptr};
    QWidget* emptyOverlay_{nullptr};
    bool isEmpty_{true};
};

class TabWheelScrollFilter final : public QObject {
public:
    explicit TabWheelScrollFilter(QTabBar* bar);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QTabBar* bar_{nullptr};
};

} // namespace salaryreport::views
