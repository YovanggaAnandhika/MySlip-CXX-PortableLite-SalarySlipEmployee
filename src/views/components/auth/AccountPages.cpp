#include "views/components/auth/AccountPages.h"

#include "core/crypto/PasswordHasher.h"
#include "modules/auth/AuthRepository.h"
#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::auth {

// 1. Accounts
AccountListPage::AccountListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Karyawan & Akun"_s,
        u"Data karyawan, email slip, tanggal lahir & role"_s,
        {u"ID Karyawan"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Lengkap"_s, u"Email Slip Gaji"_s, u"Tgl Lahir"_s,
         u"Divisi"_s, u"Jabatan"_s, u"Role"_s},
        3, u"Tambah Karyawan Baru"_s, [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Karyawan"_s,
                                              u"Hapus %1 (%2)?"_s.arg(items_[r].fullName, items_[r].employeeCode), mode_,
                                              this, true)) {
                modules::auth::AuthRepository().deleteAccount(items_[r].id);
                refresh();
            }
        },
        {}, &pagination_);
    refresh();
}

void AccountListPage::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
    refresh();
}

void AccountListPage::refresh() {
    items_ = modules::auth::AuthRepository().listAccounts(corpId_, branchId_);
    table_->setRowCount(0);
    const auto range = computePageRange(pagination_, items_.size());
    for (int i = range.offset; i < range.end; ++i) {
        const auto& a = items_[i];
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(a.employeeCode));
        table_->setItem(r, 1, new QTableWidgetItem(a.corporationName));
        table_->setItem(r, 2, new QTableWidgetItem(a.branchName));
        table_->setItem(r, 3, new QTableWidgetItem(a.fullName));
        table_->setItem(r, 4, new QTableWidgetItem(a.email));
        table_->setItem(r, 5, new QTableWidgetItem(a.birthDate));
        table_->setItem(r, 6, new QTableWidgetItem(a.divisionName));
        table_->setItem(r, 7, new QTableWidgetItem(a.jobTitleName));
        table_->setItem(r, 8, new QTableWidgetItem(a.roleNames.join(u", "_s)));
    }
    fitTableColumnsToContent(table_);
}

void AccountListPage::openForm(const modules::auth::AccountRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"account:edit:%1"_s.arg(existing->id) : u"account:new"_s;
    const QString title = isEdit ? u"Edit Karyawan: %1"_s.arg(existing->employeeCode) : u"Tambah Karyawan Baru"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title,
                                   u"Data akun, email pengiriman slip PDF, tanggal lahir & penempatan organisasi"_s,
                                   isEdit ? u"SIMPAN PERUBAHAN KARYAWAN"_s : u"SIMPAN KARYAWAN BARU"_s);

    auto* empCodeE = new QLineEdit(isEdit ? existing->employeeCode : QString(), f.body);
    auto* userE = new QLineEdit(isEdit ? existing->username : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->fullName : QString(), f.body);
    auto* emailE = new QLineEdit(isEdit ? existing->email : QString(), f.body);
    auto* birthE = new QLineEdit(isEdit ? existing->birthDate : QString(), f.body);
    birthE->setPlaceholderText(u"YYYY-MM-DD"_s);
    auto* passE = new QLineEdit(f.body);
    passE->setPlaceholderText(isEdit ? u"Kosongkan jika tidak mengubah password"_s : u"Password login akun"_s);
    attachPasswordToggle(passE);

    modules::organization::OrganizationRepository orgRepo;
    auto* deptSuggest = new RelationSuggestInput(u"Cari & pilih departemen..."_s, f.body);
    QVector<SuggestOption> deptOpts;
    for (const auto& d : orgRepo.listDepartments(targetCorpId, targetBranchId)) {
        deptOpts.append({d.id, u"%1 — %2"_s.arg(d.code, d.name), d.code});
    }
    deptSuggest->setOptions(deptOpts);
    if (isEdit && !existing->departmentId.isEmpty()) deptSuggest->setSelectedId(existing->departmentId);

    auto* divSuggest = new RelationSuggestInput(u"Cari & pilih divisi..."_s, f.body);
    QVector<SuggestOption> divOpts;
    for (const auto& v : orgRepo.listDivisions(targetCorpId, targetBranchId)) {
        divOpts.append({v.id, u"%1 — %2"_s.arg(v.code, v.name), v.code});
    }
    divSuggest->setOptions(divOpts);
    if (isEdit && !existing->divisionId.isEmpty()) divSuggest->setSelectedId(existing->divisionId);

    auto* jobSuggest = new RelationSuggestInput(u"Cari & pilih jabatan..."_s, f.body);
    QVector<SuggestOption> jobOpts;
    for (const auto& j : orgRepo.listJobTitles(targetCorpId, targetBranchId)) {
        jobOpts.append({j.id, u"%1 — %2"_s.arg(j.code, j.name), j.code});
    }
    jobSuggest->setOptions(jobOpts);
    if (isEdit && !existing->jobTitleId.isEmpty()) jobSuggest->setSelectedId(existing->jobTitleId);

    auto* roleSuggest = new RelationSuggestInput(u"Cari & pilih role..."_s, f.body);
    QVector<SuggestOption> roleOpts;
    const QStringList existRoles = isEdit ? modules::auth::AuthRepository().getAccountRoleIds(existing->id) : QStringList{};
    for (const auto& r : modules::auth::AuthRepository().listRoles(targetCorpId, targetBranchId)) {
        roleOpts.append({r.id, u"%1 — %2"_s.arg(r.code, r.name), r.code});
    }
    roleSuggest->setOptions(roleOpts);
    if (!existRoles.isEmpty()) roleSuggest->setSelectedId(existRoles.first());

    auto* activeSwitch = new ToggleSwitch(f.body);
    activeSwitch->setChecked(isEdit ? existing->isActive : true, false);

    f.grid->addWidget(makeFieldBlock(u"ID Karyawan"_s, empCodeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Username"_s, userE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Nama Lengkap"_s, nameE, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Email Tujuan Slip Gaji"_s, emailE, f.body, true), 1, 1);
    f.grid->addWidget(makeFieldBlock(u"Tanggal Lahir"_s, birthE, f.body, true), 2, 0);
    f.grid->addWidget(makeFieldBlock(u"Password Login"_s, passE, f.body, !isEdit), 2, 1);
    f.grid->addWidget(makeFieldBlock(u"Departemen"_s, deptSuggest, f.body), 3, 0);
    f.grid->addWidget(makeFieldBlock(u"Divisi"_s, divSuggest, f.body), 3, 1);
    f.grid->addWidget(makeFieldBlock(u"Jabatan"_s, jobSuggest, f.body), 4, 0);
    f.grid->addWidget(makeFieldBlock(u"Role Hak Akses"_s, roleSuggest, f.body), 4, 1);
    f.grid->addWidget(makeToggleBlock(u"Status Akun Aktif"_s, activeSwitch, f.body), 5, 0);

    const QString id = isEdit ? existing->id : QString();
    QPointer<AccountListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, isEdit, corpId = targetCorpId, branchId = targetBranchId, empCodeE, userE, nameE, emailE,
             birthE, passE, deptSuggest, divSuggest, jobSuggest, roleSuggest, activeSwitch, mode = mode_]() {
                if (empCodeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"ID Karyawan dan Nama Lengkap wajib diisi."_s, mode,
                                                 host);
                    return;
                }
                modules::auth::AccountRecord acc;
                acc.id = id;
                acc.corporationId = corpId;
                acc.branchId = branchId;
                acc.departmentId = deptSuggest->selectedId();
                acc.divisionId = divSuggest->selectedId();
                acc.jobTitleId = jobSuggest->selectedId();
                acc.employeeCode = empCodeE->text();
                acc.username = userE->text().trimmed().isEmpty() ? empCodeE->text() : userE->text();
                acc.fullName = nameE->text();
                acc.email = emailE->text();
                acc.birthDate = birthE->text();
                acc.isActive = activeSwitch->isChecked();

                const QStringList rids = roleSuggest->selectedId().isEmpty()
                                             ? QStringList{}
                                             : QStringList{roleSuggest->selectedId()};
                modules::auth::AuthRepository repo;
                database::DbResult res;
                if (isEdit) {
                    const QString newHash =
                        passE->text().isEmpty() ? QString() : core::PasswordHasher::hashPassword(passE->text());
                    res = repo.updateAccount(acc, newHash, rids);
                } else {
                    const QString hash =
                        core::PasswordHasher::hashPassword(passE->text().isEmpty() ? u"123456"_s : passE->text());
                    res = repo.createAccount(acc, hash, rids);
                }
                if (!res.ok) {
                    FramelessModalDialog::notice(u"Gagal Menyimpan"_s, res.error, mode, host);
                    return;
                }
                if (self) {
                    self->refresh();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

// 2. Roles & Permissions
RoleListPage::RoleListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Role & Daftar Permission"_s,
        u"Role hak akses & daftar permission"_s,
        {u"Kode Role"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Role"_s, u"Deskripsi"_s, u"System?"_s}, 4, u"Tambah Role Baru"_s,
        [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        {}, {}, &pagination_);
    refresh();
}

void RoleListPage::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
    refresh();
}

void RoleListPage::refresh() {
    items_ = modules::auth::AuthRepository().listRoles(corpId_, branchId_);
    table_->setRowCount(0);
    const auto range = computePageRange(pagination_, items_.size());
    for (int i = range.offset; i < range.end; ++i) {
        const auto& ro = items_[i];
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(ro.code));
        table_->setItem(r, 1, new QTableWidgetItem(ro.corporationName));
        table_->setItem(r, 2, new QTableWidgetItem(ro.branchName));
        table_->setItem(r, 3, new QTableWidgetItem(ro.name));
        table_->setItem(r, 4, new QTableWidgetItem(ro.description));
        table_->setItem(r, 5, new QTableWidgetItem(ro.isSystem ? u"Ya"_s : u"Tidak"_s));
    }
    fitTableColumnsToContent(table_);
}

void RoleListPage::openForm(const modules::auth::RoleRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"role:edit:%1"_s.arg(existing->id) : u"role:new"_s;
    const QString title = isEdit ? u"Edit Role: %1"_s.arg(existing->code) : u"Tambah Role Baru"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Role dan daftar izin akses"_s,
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
    QPointer<RoleListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, sysFlag, corpId = targetCorpId, branchId = targetBranchId, codeE, nameE, descE, permSwitches,
             mode = mode_]() {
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
                    self->refresh();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

// 3. Sessions
SessionListPage::SessionListPage(const QString& corpId, const QString& branchId, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* headerBar = new QWidget(this);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* bar = new QHBoxLayout(headerBar);
    bar->setContentsMargins(20, 12, 20, 12);
    bar->addWidget(createPanelTitleBlock(u"Sesi Login Aktif"_s,
                                         u"Monitoring perangkat dan sesi aktif pengguna"_s, headerBar),
                   1);
    auto* refBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang"_s, headerBar);
    connect(refBtn, &QPushButton::clicked, this, &SessionListPage::refresh);
    bar->addWidget(refBtn);
    root->addWidget(headerBar);

    table_ = createCleanTable(
        {u"Username"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama"_s, u"Terminal"_s, u"Device"_s, u"Kedaluwarsa"_s}, 5, this);
    pagination_ = new PaginationBar(this);
    connect(pagination_, &PaginationBar::pageChanged, this, [this](int, int) { refresh(); });
    connect(table_, &QTableWidget::cellDoubleClicked, this,
            [this](int r, int) { openSessionDetail((pagination_ ? pagination_->offset() : 0) + r); });
    attachTableContextMenu(table_,
                           {.onRefresh = [this]() { refresh(); },
                            .detailLabel = u"Lihat Detail Sesi"_s,
                            .onDetail = [this](int r) {
                                openSessionDetail((pagination_ ? pagination_->offset() : 0) + r);
                            }});
    root->addWidget(table_, 1);
    root->addWidget(pagination_);
    refresh();
}

void SessionListPage::openSessionDetail(int row) {
    if (row < 0 || row >= sessions_.size()) return;
    const auto& s = sessions_[row];
    const QString key = u"session:detail:%1"_s.arg(s.id);
    const QList<QPair<QString, QString>> fields = {
        {u"ID Sesi"_s, s.id},
        {u"Username"_s, s.username},
        {u"Nama Lengkap"_s, s.fullName},
        {u"Kode Karyawan"_s, s.employeeCode},
        {u"Perusahaan"_s, s.corpName},
        {u"Cabang"_s, s.branchName},
        {u"Terminal ID"_s, s.terminalId},
        {u"Perangkat"_s, s.deviceLabel},
        {u"Status"_s, u"AKTIF"_s},
        {u"Kedaluwarsa"_s, s.expiresAt},
    };
    auto* tab = createRecordDetailTab(u"Detail Sesi Login — %1"_s.arg(s.username),
                                      u"%1 · %2"_s.arg(s.fullName, s.deviceLabel), fields, this);
    emit openFormTabRequested(key, u"Sesi: %1"_s.arg(s.username), tab);
}

void SessionListPage::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
    refresh();
}

void SessionListPage::refresh() {
    table_->setRowCount(0);
    sessions_ = modules::auth::AuthRepository().listActiveSessions(corpId_, branchId_);
    const auto range = computePageRange(pagination_, sessions_.size());
    for (int i = range.offset; i < range.end; ++i) {
        const auto& s = sessions_[i];
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(s.username));
        table_->setItem(r, 1, new QTableWidgetItem(s.corpName));
        table_->setItem(r, 2, new QTableWidgetItem(s.branchName));
        table_->setItem(r, 3, new QTableWidgetItem(s.fullName));
        table_->setItem(r, 4, new QTableWidgetItem(s.terminalId));
        table_->setItem(r, 5, new QTableWidgetItem(s.deviceLabel));
        table_->setItem(r, 6, new QTableWidgetItem(s.expiresAt));
    }
    fitTableColumnsToContent(table_);
}

} // namespace salaryreport::views::auth
