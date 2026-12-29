#include "views/components/master/tabs/DepartmentListTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/common/LookupRepository.h"
#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QGridLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::master {

DepartmentListTab::DepartmentListTab(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"Kode"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Departemen"_s, u"Deskripsi"_s}, 4,
        [this]() { refreshData(); },
        [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Departemen"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::organization::OrganizationRepository().deleteDepartment(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString DepartmentListTab::addTooltip() const {
    return u"Tambah Departemen Baru"_s;
}

void DepartmentListTab::onAddRequested() {
    openForm(nullptr);
}

void DepartmentListTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void DepartmentListTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct DeptPageBundle {
        modules::PagedResult<modules::organization::DepartmentRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> DeptPageBundle {
            DeptPageBundle b;
            b.paged = modules::organization::OrganizationRepository().listDepartmentsPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& d : b.paged.items) {
                corpIds.append(d.corporationId);
                branchIds.append(d.branchId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            return b;
        },
        [this](const DeptPageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& d : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(d.code));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(d.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(d.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(d.name));
                table_->setItem(r, 4, new QTableWidgetItem(d.description));
            }
            fitTableColumnsToContent(table_);
        });
}

void DepartmentListTab::openForm(const modules::organization::DepartmentRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"dept:edit:%1"_s.arg(existing->id) : u"dept:new"_s;
    const QString title = isEdit ? u"Edit Departemen: %1"_s.arg(existing->code) : u"Tambah Departemen"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Data master departemen"_s, u"SIMPAN DEPARTEMEN"_s);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* descE = new QLineEdit(isEdit ? existing->description : QString(), f.body);
    f.grid->addWidget(makeFieldBlock(u"Kode Departemen"_s, codeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Departemen"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Deskripsi"_s, descE, f.body), 1, 0, 1, 2);

    const QString id = isEdit ? existing->id : QString();
    QPointer<DepartmentListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = targetCorpId, branchId = targetBranchId, codeE, nameE, descE, mode = mode_]() {
                if (codeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Kode dan Nama Departemen wajib diisi."_s, mode, host);
                    return;
                }
                modules::organization::DepartmentRecord r;
                r.id = id;
                r.corporationId = corpId;
                r.branchId = branchId;
                r.code = codeE->text();
                r.name = nameE->text();
                r.description = descE->text();
                modules::organization::OrganizationRepository().upsertDepartment(r);
                if (self) {
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
