#include "views/components/auth/tabs/RoleGroupListTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/common/LookupRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::auth {

RoleGroupListTab::RoleGroupListTab(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"Kode Role"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Role"_s, u"Deskripsi"_s, u"System?"_s}, 4,
        [this]() { refreshData(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r < 0 || r >= items_.size()) return;
            if (items_[r].isSystem) {
                FramelessModalDialog::notice(u"Tidak Diizinkan"_s, u"Role sistem tidak dapat dihapus."_s, mode_, this);
                return;
            }
            if (FramelessModalDialog::confirm(u"Hapus Grup Role"_s, u"Hapus role %1?"_s.arg(items_[r].name), mode_,
                                              this, true)) {
                modules::auth::AuthRepository().deleteRole(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString RoleGroupListTab::addTooltip() const {
    return u"Tambah Grup Role Baru"_s;
}

void RoleGroupListTab::onAddRequested() {
    openForm(nullptr);
}

void RoleGroupListTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void RoleGroupListTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct RolePageBundle {
        modules::PagedResult<modules::auth::RoleRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> RolePageBundle {
            RolePageBundle b;
            b.paged = modules::auth::AuthRepository().listRolesPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& ro : b.paged.items) {
                corpIds.append(ro.corporationId);
                branchIds.append(ro.branchId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            return b;
        },
        [this](const RolePageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& ro : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(ro.code));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(ro.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(ro.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(ro.name));
                table_->setItem(r, 4, new QTableWidgetItem(ro.description));
                table_->setItem(r, 5, new QTableWidgetItem(ro.isSystem ? u"Ya"_s : u"Tidak"_s));
            }
            fitTableColumnsToContent(table_);
        });
}

void RoleGroupListTab::openForm(const modules::auth::RoleRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"role:edit:%1"_s.arg(existing->id) : u"role:new"_s;
    const QString title = isEdit ? u"Edit Grup Role: %1"_s.arg(existing->code) : u"Tambah Grup Role"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Grup role dan daftar izin akses"_s,
                                   isEdit ? u"SIMPAN PERUBAHAN ROLE"_s : u"SIMPAN ROLE BARU"_s);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* descE = new QLineEdit(isEdit ? existing->description : QString(), f.body);
    f.grid->addWidget(makeFieldBlock(u"Kode Role"_s, codeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Role"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Deskripsi"_s, descE, f.body), 1, 0, 1, 2);

    auto* permTitle = new QLabel(u"Daftar Permission"_s, f.body);
    permTitle->setObjectName(u"FormFieldLabel"_s);
    f.bodyLayout->addWidget(permTitle);

    modules::auth::AuthRepository repo;
    const auto allPerms = repo.listPermissions(targetCorpId, targetBranchId);
    const QSet<QString> checkedIds = isEdit ? repo.getRolePermissionIds(existing->id) : QSet<QString>{};
    QVector<ToggleSwitch*> permSwitches;
    for (const auto& p : allPerms) {
        auto* row = new QWidget(f.body);
        auto* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 4, 0, 4);
        rl->setSpacing(12);
        auto* sw = new ToggleSwitch(row);
        sw->setProperty("permId", p.id);
        sw->setChecked(checkedIds.contains(p.id), false);
        auto* lbl = new QLabel(u"[%1] %2 — %3"_s.arg(p.groupCode, p.name, p.description), row);
        lbl->setWordWrap(true);
        rl->addWidget(sw, 0, Qt::AlignVCenter);
        rl->addWidget(lbl, 1);
        f.bodyLayout->addWidget(row);
        permSwitches.append(sw);
    }

    const QString id = isEdit ? existing->id : QString();
    const bool sysFlag = isEdit ? existing->isSystem : false;
    QPointer<RoleGroupListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, sysFlag, corpId = targetCorpId, branchId = targetBranchId, codeE, nameE, descE,
             permSwitches, mode = mode_]() {
                if (codeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Kode Role dan Nama Role wajib diisi."_s, mode, host);
                    return;
                }
                modules::auth::RoleRecord r;
                r.id = id;
                r.corporationId = corpId;
                r.branchId = branchId;
                r.code = codeE->text();
                r.name = nameE->text();
                r.description = descE->text();
                r.isSystem = sysFlag;

                QStringList pids;
                for (auto* sw : permSwitches) {
                    if (sw->isChecked()) pids.append(sw->property("permId").toString());
                }
                const auto res = modules::auth::AuthRepository().upsertRole(r, pids);
                if (!res.ok) {
                    FramelessModalDialog::notice(u"Gagal Menyimpan Role"_s, res.error, mode, host);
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
