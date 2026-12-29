#include "views/components/auth/tabs/AccountRoleJunctionTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/common/LookupRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QGridLayout>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::auth {

AccountRoleJunctionTab::AccountRoleJunctionTab(const QString& corpId, const QString& branchId, ThemeMode mode,
                                               QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"ID Karyawan"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Karyawan"_s, u"Kode Role"_s, u"Nama Role"_s}, 3,
        [this]() { refreshData(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(
                    u"Hapus Akses Akun"_s,
                    u"Cabut role ini dari akun terpilih?"_s, mode_, this, true)) {
                modules::auth::AuthRepository().deleteAccountRole(items_[r].accountId, items_[r].roleId);
                refreshData();
            }
        },
        &pagination_);
}

QString AccountRoleJunctionTab::addTooltip() const {
    return u"Tambah Akses Role Akun"_s;
}

void AccountRoleJunctionTab::onAddRequested() {
    openForm(nullptr);
}

void AccountRoleJunctionTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void AccountRoleJunctionTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct JunctionPageBundle {
        modules::PagedResult<modules::auth::AccountRoleJunctionRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
        QHash<QString, modules::common::AccountSummary> accSummaries;
        QHash<QString, modules::common::RoleSummary> roleSummaries;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> JunctionPageBundle {
            JunctionPageBundle b;
            b.paged = modules::auth::AuthRepository().listAccountRoleJunctionsPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds, accIds, roleIds;
            for (const auto& j : b.paged.items) {
                corpIds.append(j.corporationId);
                branchIds.append(j.branchId);
                accIds.append(j.accountId);
                roleIds.append(j.roleId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            b.accSummaries = lookup.resolveAccountSummaries(accIds);
            b.roleSummaries = lookup.resolveRoleSummaries(roleIds);
            return b;
        },
        [this](const JunctionPageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& j : items_) {
                const auto acc = b.accSummaries.value(j.accountId);
                const auto ro = b.roleSummaries.value(j.roleId);
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(acc.employeeCode));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(j.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(j.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(acc.fullName));
                table_->setItem(r, 4, new QTableWidgetItem(ro.code));
                table_->setItem(r, 5, new QTableWidgetItem(ro.name));
            }
            fitTableColumnsToContent(table_);
        });
}

void AccountRoleJunctionTab::openForm(const modules::auth::AccountRoleJunctionRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key =
        isEdit ? u"accrole:edit:%1:%2"_s.arg(existing->accountId, existing->roleId) : u"accrole:new"_s;
    const QString title =
        isEdit ? u"Edit Akses Akun"_s : u"Tambah Akses Akun"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Relasi akun karyawan ke grup role"_s,
                                   isEdit ? u"SIMPAN PERUBAHAN AKSES"_s : u"SIMPAN AKSES AKUN"_s);

    modules::auth::AuthRepository repo;
    auto* accSuggest = new RelationSuggestInput(u"Cari & pilih karyawan..."_s, f.body);
    QVector<SuggestOption> accOpts;
    for (const auto& a : repo.listAccounts(targetCorpId, targetBranchId)) {
        accOpts.append({a.id, u"%1 — %2"_s.arg(a.employeeCode, a.fullName), a.employeeCode});
    }
    accSuggest->setOptions(accOpts);
    if (isEdit && !existing->accountId.isEmpty()) accSuggest->setSelectedId(existing->accountId);

    auto* roleSuggest = new RelationSuggestInput(u"Cari & pilih grup role..."_s, f.body);
    QVector<SuggestOption> roleOpts;
    for (const auto& r : repo.listRoles(targetCorpId, targetBranchId)) {
        roleOpts.append({r.id, u"%1 — %2"_s.arg(r.code, r.name), r.code});
    }
    roleSuggest->setOptions(roleOpts);
    if (isEdit && !existing->roleId.isEmpty()) roleSuggest->setSelectedId(existing->roleId);

    f.grid->addWidget(makeFieldBlock(u"Akun Karyawan"_s, accSuggest, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Grup Role"_s, roleSuggest, f.body, true), 0, 1);

    const QString oldAccId = isEdit ? existing->accountId : QString();
    const QString oldRoleId = isEdit ? existing->roleId : QString();
    QPointer<AccountRoleJunctionTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, key, oldAccId, oldRoleId, corpId = targetCorpId, branchId = targetBranchId, accSuggest,
             roleSuggest, mode = mode_]() {
                if (accSuggest->selectedId().isEmpty() || roleSuggest->selectedId().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Akun Karyawan dan Grup Role wajib dipilih."_s, mode,
                                                 host);
                    return;
                }
                const auto res = modules::auth::AuthRepository().upsertAccountRole(
                    oldAccId, oldRoleId, accSuggest->selectedId(), roleSuggest->selectedId(), corpId, branchId);
                if (!res.ok) {
                    FramelessModalDialog::notice(u"Gagal Menyimpan"_s, res.error, mode, host);
                    return;
                }
                if (self) {
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::auth
