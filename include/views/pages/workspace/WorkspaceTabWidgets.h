#pragma once

#include "views/theme/SalaryTheme.h"

#include <QTabBar>
#include <QWidget>
#include <functional>

class QLabel;
class QScrollArea;
class QStackedWidget;

namespace salaryreport::views {

class WorkspaceTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit WorkspaceTabBar(QWidget* parent = nullptr);
    void setThemeColors(const ThemeColors& colors);
    QSize tabSizeHint(int index) const override;
    QSize minimumTabSizeHint(int index) const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void tabLayoutChange() override;

private:
    void paintTab(QPainter& painter, int index);
    ThemeColors colors_{SalaryTheme::colors(ThemeMode::Light)};
};

class WorkspaceEmptyState : public QWidget {
    Q_OBJECT
public:
    explicit WorkspaceEmptyState(const std::function<void(int, const QString&)>& openFn, QWidget* parent = nullptr);
};

class WorkspaceTabWidget : public QWidget {
    Q_OBJECT
public:
    explicit WorkspaceTabWidget(QWidget* parent = nullptr);

    int addTab(QWidget* page, const QString& label);
    void removeTab(int index);
    int count() const;
    int currentIndex() const;
    void setCurrentIndex(int index);
    QWidget* widget(int index) const;
    int indexOf(QWidget* page) const;
    QTabBar* tabBar() const { return bar_; }

    void setThemeMode(ThemeMode mode);
    void setEmptyOverlay(QWidget* overlay);
    void setEmptyState(bool empty);

signals:
    void currentChanged(int index);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void syncTabBarWidth();

    QScrollArea* tabScroll_{nullptr};
    WorkspaceTabBar* bar_{nullptr};
    QStackedWidget* stack_{nullptr};
    QWidget* emptyOverlay_{nullptr};
    bool isEmpty_{true};
    ThemeColors colors_{SalaryTheme::colors(ThemeMode::Light)};
};

class TabWheelScrollFilter final : public QObject {
public:
    explicit TabWheelScrollFilter(QScrollArea* scrollArea);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QScrollArea* scrollArea_{nullptr};
};

} // namespace salaryreport::views
