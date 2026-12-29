#include "views/components/common/tabs/LazySubTabHost.h"

#include "views/components/common/WorkspaceUiUtils.h"

#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTabBar>
#include <QVBoxLayout>

namespace salaryreport::views {

LazySubTabHost::LazySubTabHost(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    tabBar_ = ui_utils::createSubTabBar({}, this, &tabBarWrapper_);
    stack_ = new QStackedWidget(this);

    root->addWidget(tabBarWrapper_);
    root->addWidget(stack_, 1);

    connect(tabBar_, &QTabBar::currentChanged, this, &LazySubTabHost::activateIndex);
}

void LazySubTabHost::setTabs(QList<SubTabDescriptor> descriptors) {
    const QSignalBlocker blocker(tabBar_);
    while (tabBar_->count() > 0) tabBar_->removeTab(0);
    while (stack_->count() > 0) {
        QWidget* w = stack_->widget(0);
        stack_->removeWidget(w);
        w->deleteLater();
    }
    pages_.clear();
    dirty_.clear();
    descriptors_ = std::move(descriptors);

    for (int i = 0; i < descriptors_.size(); ++i) {
        tabBar_->addTab(descriptors_[i].label);
        stack_->addWidget(new QWidget(stack_));
        dirty_.insert(i, true);
    }

    if (!descriptors_.isEmpty()) {
        tabBar_->setCurrentIndex(0);
        activateIndex(0);
    }
}

void LazySubTabHost::setCurrentIndex(int index) {
    if (index >= 0 && index < tabBar_->count()) {
        tabBar_->setCurrentIndex(index);
    }
}

int LazySubTabHost::currentIndex() const {
    return tabBar_ ? tabBar_->currentIndex() : -1;
}

ISubTabPage* LazySubTabHost::activePage() {
    return ensurePage(currentIndex());
}

ISubTabPage* LazySubTabHost::ensurePage(int index) {
    if (index < 0 || index >= descriptors_.size()) return nullptr;
    if (auto* existing = pages_.value(index, nullptr)) return existing;
    if (!descriptors_[index].factory) return nullptr;

    ISubTabPage* page = descriptors_[index].factory(stack_);
    if (!page) return nullptr;

    QWidget* placeholder = stack_->widget(index);
    stack_->insertWidget(index, page);
    if (placeholder) {
        stack_->removeWidget(placeholder);
        placeholder->deleteLater();
    }
    pages_.insert(index, page);
    dirty_.insert(index, true);
    emit pageCreated(index, page);
    return page;
}

void LazySubTabHost::activateIndex(int index) {
    if (index < 0 || index >= descriptors_.size()) return;

    ISubTabPage* page = ensurePage(index);
    stack_->setCurrentIndex(index);
    if (page && dirty_.value(index, true)) {
        page->refreshData();
        dirty_.insert(index, false);
    }
    const QString tip =
        !descriptors_[index].addTooltip.isEmpty() ? descriptors_[index].addTooltip : (page ? page->addTooltip() : QString());
    if (addBtn_ && !tip.isEmpty()) {
        addBtn_->setToolTip(tip);
    }
    emit activeTabChanged(index, page, tip);
}

void LazySubTabHost::refreshActive() {
    const int idx = currentIndex();
    if (idx < 0) return;
    if (ISubTabPage* page = ensurePage(idx)) {
        page->refreshData();
        dirty_.insert(idx, false);
    }
}

void LazySubTabHost::setTenantContext(const QString& corpId, const QString& branchId) {
    const int cur = currentIndex();
    for (int i = 0; i < descriptors_.size(); ++i) {
        if (auto* page = pages_.value(i, nullptr)) {
            page->setTenantContext(corpId, branchId);
            dirty_.insert(i, i != cur);
            if (i == cur) {
                page->refreshData();
            }
        } else {
            dirty_.insert(i, true);
        }
    }
}

void LazySubTabHost::triggerAdd() {
    if (ISubTabPage* page = activePage()) {
        page->onAddRequested();
    }
}

void LazySubTabHost::bindAddButton(QPushButton* addBtn) {
    addBtn_ = addBtn;
    const int idx = currentIndex();
    if (addBtn_ && idx >= 0 && idx < descriptors_.size()) {
        if (!descriptors_[idx].addTooltip.isEmpty()) {
            addBtn_->setToolTip(descriptors_[idx].addTooltip);
        }
    }
}

} // namespace salaryreport::views
