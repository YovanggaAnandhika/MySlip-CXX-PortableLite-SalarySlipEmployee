#include "views/components/auth/AccountPages.h"

#include "modules/auth/AuthService.h"
#include "views/components/auth/tabs/AccountRoleJunctionTab.h"
#include "views/components/auth/tabs/PermissionListTab.h"
#include "views/components/auth/tabs/RoleGroupListTab.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/common/tabs/LazySubTabHost.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::auth {

RoleListPage::RoleListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* headerBar = new QWidget(this);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* bar = new QHBoxLayout(headerBar);
    bar->setContentsMargins(20, 12, 20, 12);
    bar->setSpacing(8);
    bar->addWidget(
        createPanelTitleBlock(u"Role & Daftar Permission"_s,
                              u"Kelola grup role, akses akun (junction), dan master permission"_s, headerBar),
        1);

    auto* refBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang Tab Aktif"_s, headerBar);
    auto* addBtn = createIconActionBtn(MenuIconKind::Add, u"Tambah Data"_s, headerBar, true);
    bar->addWidget(refBtn);
    bar->addWidget(addBtn);
    root->addWidget(headerBar);

    tabHost_ = new LazySubTabHost(this);
    connect(refBtn, &QPushButton::clicked, tabHost_, &LazySubTabHost::refreshActive);
    connect(addBtn, &QPushButton::clicked, tabHost_, &LazySubTabHost::triggerAdd);
    connect(tabHost_, &LazySubTabHost::pageCreated, this, [this](int, ISubTabPage* page) {
        if (!page) return;
        connect(page, &ISubTabPage::openFormTabRequested, this, &RoleListPage::openFormTabRequested);
        connect(page, &ISubTabPage::closeFormTabRequested, this, &RoleListPage::closeFormTabRequested);
    });

    tabHost_->bindAddButton(addBtn);
    struct RoleTabRule {
        SubTabDescriptor desc;
        QStringList perms;
        QStringList addPerms;
    };
    const QList<RoleTabRule> allTabs = {
        {{u"role_groups"_s, u"Grup"_s, u"Tambah Grup Role Baru"_s,
          [this](QWidget* p) { return new RoleGroupListTab(corpId_, branchId_, mode_, p); }},
         {u"master.account.manage"_s, u"auth.role.view"_s, u"auth.role.manage"_s},
         {u"master.account.manage"_s, u"auth.role.manage"_s}},
        {{u"account_roles"_s, u"Akses Akun"_s, u"Tambah Akses Role Akun"_s,
          [this](QWidget* p) { return new AccountRoleJunctionTab(corpId_, branchId_, mode_, p); }},
         {u"master.account.manage"_s, u"auth.role.view"_s, u"auth.role.manage"_s},
         {u"master.account.manage"_s, u"auth.role.manage"_s}},
        {{u"permissions"_s, u"Permission"_s, u"Tambah Permission Baru"_s,
          [this](QWidget* p) { return new PermissionListTab(corpId_, branchId_, mode_, p); }},
         {u"master.account.manage"_s, u"auth.role.view"_s, u"auth.permission.manage"_s},
         {u"master.account.manage"_s, u"auth.permission.manage"_s}},
    };

    QList<SubTabDescriptor> allowedTabs;
    QList<QStringList> allowedAddPerms;
    for (const auto& t : allTabs) {
        if (modules::auth::AuthService::hasAnyPermission(t.perms)) {
            allowedTabs.append(t.desc);
            allowedAddPerms.append(t.addPerms);
        }
    }
    connect(tabHost_, &LazySubTabHost::activeTabChanged, this,
            [addBtn, allowedAddPerms](int idx, ISubTabPage*, const QString&) {
                const bool canAdd = (idx >= 0 && idx < allowedAddPerms.size())
                                        ? modules::auth::AuthService::hasAnyPermission(allowedAddPerms[idx])
                                        : false;
                addBtn->setVisible(canAdd);
            });
    addBtn->setVisible(!allowedAddPerms.isEmpty() && modules::auth::AuthService::hasAnyPermission(allowedAddPerms.first()));
    tabHost_->setTabs(allowedTabs);

    root->addWidget(tabHost_, 1);
}

void RoleListPage::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
    if (tabHost_) tabHost_->setTenantContext(corpId, branchId);
}

void RoleListPage::refresh() {
    if (tabHost_) tabHost_->refreshActive();
}

} // namespace salaryreport::views::auth
