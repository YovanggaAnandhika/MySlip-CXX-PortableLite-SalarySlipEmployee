#include "views/components/auth/tabs/PermissionListTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/common/LookupRepository.h"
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

namespace salaryreport::views::auth {

PermissionListTab::PermissionListTab(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"Kode"_s, u"Perusahaan"_s, u"Cabang"_s, u"Grup"_s, u"Nama Permission"_s, u"Deskripsi"_s}, 5,
        [this]() { refreshData(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Permission"_s, u"Hapus permission %1?"_s.arg(items_[r].code),
                                              mode_, this, true)) {
                modules::auth::AuthRepository().deletePermission(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString PermissionListTab::addTooltip() const {
    return u"Tambah Permission Baru"_s;
}

void PermissionListTab::onAddRequested() {
    openForm(nullptr);
}

void PermissionListTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void PermissionListTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct PermPageBundle {
        modules::PagedResult<modules::auth::PermissionListItem> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> PermPageBundle {
            PermPageBundle b;
            b.paged = modules::auth::AuthRepository().listPermissionsPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& p : b.paged.items) {
                corpIds.append(p.corporationId);
                branchIds.append(p.branchId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            return b;
        },
        [this](const PermPageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& p : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(p.code));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(p.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(p.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(p.groupCode));
                table_->setItem(r, 4, new QTableWidgetItem(p.name));
                table_->setItem(r, 5, new QTableWidgetItem(p.description));
            }
            fitTableColumnsToContent(table_);
        });
}

void PermissionListTab::openForm(const modules::auth::PermissionListItem* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"perm:edit:%1"_s.arg(existing->id) : u"perm:new"_s;
    const QString title = isEdit ? u"Edit Permission: %1"_s.arg(existing->code) : u"Tambah Permission"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Daftar izin akses modul aplikasi"_s,
                                   isEdit ? u"SIMPAN PERUBAHAN PERMISSION"_s : u"SIMPAN PERMISSION BARU"_s);

    auto* groupE = new QLineEdit(isEdit ? existing->groupCode : QString(), f.body);
    groupE->setPlaceholderText(u"PAYROLL / AUTH / MASTER / SMTP"_s);
    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    codeE->setPlaceholderText(u"salary.view / auth.manage"_s);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* descE = new QLineEdit(isEdit ? existing->description : QString(), f.body);

    f.grid->addWidget(makeFieldBlock(u"Grup"_s, groupE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Kode Permission"_s, codeE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Nama Permission"_s, nameE, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Deskripsi"_s, descE, f.body), 1, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<PermissionListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = targetCorpId, branchId = targetBranchId, groupE, codeE, nameE, descE,
             mode = mode_]() {
                if (groupE->text().trimmed().isEmpty() || codeE->text().trimmed().isEmpty() ||
                    nameE->text().trimmed().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Grup, Kode, dan Nama Permission wajib diisi."_s, mode,
                                                 host);
                    return;
                }
                modules::auth::PermissionListItem p;
                p.id = id;
                p.corporationId = corpId;
                p.branchId = branchId;
                p.groupCode = groupE->text();
                p.code = codeE->text();
                p.name = nameE->text();
                p.description = descE->text();

                const auto res = modules::auth::AuthRepository().upsertPermission(p);
                if (!res.ok) {
                    FramelessModalDialog::notice(u"Gagal Menyimpan Permission"_s, res.error, mode, host);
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
