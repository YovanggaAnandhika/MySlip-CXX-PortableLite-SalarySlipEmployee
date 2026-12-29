#include "views/components/master/MasterPanel.h"

#include "modules/auth/AuthService.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/common/tabs/LazySubTabHost.h"
#include "views/components/master/tabs/BranchListTab.h"
#include "views/components/master/tabs/CorporationListTab.h"
#include "views/components/master/tabs/CsvMappingListTab.h"
#include "views/components/master/tabs/DepartmentListTab.h"
#include "views/components/master/tabs/DivisionListTab.h"
#include "views/components/master/tabs/JobTitleListTab.h"
#include "views/components/master/tabs/SalaryComponentListTab.h"
#include "views/components/master/tabs/TaxConfigListTab.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::master {

MasterPanel::MasterPanel(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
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
        createPanelTitleBlock(u"Master Data & Pengaturan"_s,
                              u"Kelola perusahaan, cabang, struktur organisasi, komponen gaji, tarif pajak & kolom Excel/CSV"_s,
                              headerBar),
        1);

    auto* refBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang Tab Aktif"_s, headerBar);
    auto* addBtn = createIconActionBtn(MenuIconKind::Add, u"Tambah Data Master"_s, headerBar, true);
    bar->addWidget(refBtn);
    bar->addWidget(addBtn);
    root->addWidget(headerBar);

    tabHost_ = new LazySubTabHost(this);
    connect(refBtn, &QPushButton::clicked, tabHost_, &LazySubTabHost::refreshActive);
    connect(addBtn, &QPushButton::clicked, tabHost_, &LazySubTabHost::triggerAdd);
    connect(tabHost_, &LazySubTabHost::pageCreated, this, [this](int, ISubTabPage* page) {
        if (!page) return;
        connect(page, &ISubTabPage::openFormTabRequested, this, &MasterPanel::openFormTabRequested);
        connect(page, &ISubTabPage::closeFormTabRequested, this, &MasterPanel::closeFormTabRequested);
    });

    tabHost_->bindAddButton(addBtn);
    struct MasterTabRule {
        SubTabDescriptor desc;
        QStringList perms;
    };
    const QList<MasterTabRule> allTabs = {
        {{u"corporations"_s, u"Perusahaan"_s, u"Tambah Perusahaan Baru"_s,
          [this](QWidget* p) { return new CorporationListTab(mode_, p); }},
         {u"master.org.manage"_s, u"master.corp.manage"_s}},
        {{u"branches"_s, u"Cabang"_s, u"Tambah Cabang Baru"_s,
          [this](QWidget* p) { return new BranchListTab(corpId_, mode_, p); }},
         {u"master.org.manage"_s, u"master.branch.manage"_s}},
        {{u"departments"_s, u"Departemen"_s, u"Tambah Departemen Baru"_s,
          [this](QWidget* p) { return new DepartmentListTab(corpId_, branchId_, mode_, p); }},
         {u"master.org.manage"_s, u"master.dept.manage"_s}},
        {{u"divisions"_s, u"Divisi"_s, u"Tambah Divisi Baru"_s,
          [this](QWidget* p) { return new DivisionListTab(corpId_, branchId_, mode_, p); }},
         {u"master.org.manage"_s, u"master.division.manage"_s}},
        {{u"job_titles"_s, u"Jabatan"_s, u"Tambah Jabatan Baru"_s,
          [this](QWidget* p) { return new JobTitleListTab(corpId_, branchId_, mode_, p); }},
         {u"master.org.manage"_s, u"master.job.manage"_s}},
        {{u"salary_components"_s, u"Komponen Gaji"_s, u"Tambah Komponen Gaji"_s,
          [this](QWidget* p) { return new SalaryComponentListTab(corpId_, branchId_, mode_, p); }},
         {u"master.org.manage"_s, u"master.component.manage"_s}},
        {{u"tax_configs"_s, u"Pengaturan Pajak"_s, u"Tambah Konfigurasi Pajak"_s,
          [this](QWidget* p) { return new TaxConfigListTab(corpId_, branchId_, mode_, p); }},
         {u"master.org.manage"_s, u"master.tax.manage"_s}},
        {{u"csv_mappings"_s, u"Kolom Excel / CSV"_s, u"Tambah Mapping Kolom Excel"_s,
          [this](QWidget* p) { return new CsvMappingListTab(corpId_, branchId_, mode_, p); }},
         {u"master.org.manage"_s, u"master.csv_mapping.manage"_s}},
    };

    QList<SubTabDescriptor> allowedTabs;
    for (const auto& t : allTabs) {
        if (modules::auth::AuthService::hasAnyPermission(t.perms)) {
            allowedTabs.append(t.desc);
        }
    }
    addBtn->setVisible(!allowedTabs.isEmpty());
    tabHost_->setTabs(allowedTabs);

    root->addWidget(tabHost_, 1);
}

void MasterPanel::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
    if (tabHost_) {
        tabHost_->setTenantContext(corpId_, branchId_);
    }
}

} // namespace salaryreport::views::master
