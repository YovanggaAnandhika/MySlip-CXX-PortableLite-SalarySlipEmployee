#include "views/components/auth/AccountPages.h"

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
    tabHost_->setTabs({
        {u"role_groups"_s, u"Grup"_s, u"Tambah Grup Role Baru"_s,
         [this](QWidget* p) { return new RoleGroupListTab(corpId_, branchId_, mode_, p); }},
        {u"account_roles"_s, u"Akses Akun"_s, u"Tambah Akses Role Akun"_s,
         [this](QWidget* p) { return new AccountRoleJunctionTab(corpId_, branchId_, mode_, p); }},
        {u"permissions"_s, u"Permission"_s, u"Tambah Permission Baru"_s,
         [this](QWidget* p) { return new PermissionListTab(corpId_, branchId_, mode_, p); }},
    });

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
