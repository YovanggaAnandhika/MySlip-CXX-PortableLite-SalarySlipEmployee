#pragma once

#include "views/components/common/tabs/ISubTabPage.h"

#include <QHash>
#include <QList>
#include <QPointer>
#include <QString>
#include <QWidget>
#include <functional>

class QPushButton;
class QStackedWidget;
class QTabBar;

namespace salaryreport::views {

struct SubTabDescriptor {
    QString id;
    QString label;
    QString addTooltip;
    std::function<ISubTabPage*(QWidget* parent)> factory;
};

class LazySubTabHost : public QWidget {
    Q_OBJECT
public:
    explicit LazySubTabHost(QWidget* parent = nullptr);

    void setTabs(QList<SubTabDescriptor> descriptors);
    void setCurrentIndex(int index);
    int currentIndex() const;
    ISubTabPage* activePage();

    void refreshActive();
    void setTenantContext(const QString& corpId, const QString& branchId);
    void triggerAdd();
    void bindAddButton(QPushButton* addBtn);

signals:
    void pageCreated(int index, ISubTabPage* page);
    void activeTabChanged(int index, ISubTabPage* page, const QString& addTooltip);

private:
    ISubTabPage* ensurePage(int index);
    void activateIndex(int index);

    QTabBar* tabBar_{nullptr};
    QWidget* tabBarWrapper_{nullptr};
    QStackedWidget* stack_{nullptr};
    QPointer<QPushButton> addBtn_;
    QList<SubTabDescriptor> descriptors_;
    QHash<int, ISubTabPage*> pages_;
    QHash<int, bool> dirty_;
};

} // namespace salaryreport::views
