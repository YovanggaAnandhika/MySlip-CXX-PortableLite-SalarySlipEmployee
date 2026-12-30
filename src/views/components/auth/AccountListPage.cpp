#include "views/components/auth/AccountPages.h"

#include "core/async/AsyncTaskRunner.h"
#include "core/crypto/PasswordHasher.h"
#include "modules/auth/AccountSpreadsheetImporter.h"
#include "modules/auth/AuthRepository.h"
#include "modules/auth/AuthService.h"
#include "modules/common/LookupRepository.h"
#include "modules/organization/OrganizationRepository.h"
#include "modules/salary/SalaryXlsxCodec.h"
#include "views/components/auth/AccountExcelImportTab.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::auth {

namespace {
struct AccountPageBundle {
    modules::PagedResult<modules::auth::AccountRecord> paged;
    QHash<QString, QString> corpNames;
    QHash<QString, QString> branchNames;
    QHash<QString, QString> divNames;
    QHash<QString, QString> jobNames;
    QHash<QString, QStringList> roleNames;
};
} // namespace

AccountListPage::AccountListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Karyawan & Akun"_s, u"Data karyawan, email slip, tanggal lahir & role"_s,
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
                const QString id = items_[r].id;
                core::AsyncTaskRunner::run(
                    this, [id]() { return modules::auth::AuthRepository().deleteAccount(id); },
                    [this](const database::DbResult&) { refresh(); });
            }
        },
        {}, &pagination_, {},
        {{u"master.account.manage"_s, u"auth.account.create"_s},
         {u"master.account.manage"_s, u"auth.account.edit"_s},
         {u"master.account.manage"_s, u"auth.account.delete"_s}});

    if (auto* headerBar = findChild<QWidget*>(u"PanelHeaderBar"_s)) {
        if (auto* barLay = qobject_cast<QHBoxLayout*>(headerBar->layout())) {
            auto* exportBtn = createIconActionBtn(MenuIconKind::DownloadPdf,
                                                  u"Export Data Karyawan / Template Excel (.xlsx)"_s, headerBar);
            auto* importBtn =
                createIconActionBtn(MenuIconKind::UploadCsv, u"Import Karyawan dari Excel (.xlsx / .xls)"_s, headerBar);
            connect(exportBtn, &QPushButton::clicked, this, &AccountListPage::onExportExcel);
            connect(importBtn, &QPushButton::clicked, this, &AccountListPage::onImportExcel);
            const bool canImport = modules::auth::AuthService::hasAnyPermission(
                {u"master.account.manage"_s, u"auth.account.create"_s, u"auth.account.edit"_s});
            importBtn->setVisible(canImport);
            barLay->insertWidget(1, exportBtn);
            barLay->insertWidget(2, importBtn);
        }
    }
    refresh();
}

void AccountListPage::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
    refresh();
}

void AccountListPage::refresh() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> AccountPageBundle {
            AccountPageBundle b;
            b.paged = modules::auth::AuthRepository().listAccountsPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds, divIds, jobIds, accIds;
            for (const auto& a : b.paged.items) {
                corpIds.append(a.corporationId);
                branchIds.append(a.branchId);
                divIds.append(a.divisionId);
                jobIds.append(a.jobTitleId);
                accIds.append(a.id);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            b.divNames = lookup.resolveDivisionNames(divIds);
            b.jobNames = lookup.resolveJobTitleNames(jobIds);
            b.roleNames = lookup.resolveAccountRoleNames(accIds);
            return b;
        },
        [this](const AccountPageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& a : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(a.employeeCode));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(a.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(a.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(a.fullName));
                table_->setItem(r, 4, new QTableWidgetItem(a.email));
                table_->setItem(r, 5, new QTableWidgetItem(a.birthDate));
                table_->setItem(r, 6, new QTableWidgetItem(b.divNames.value(a.divisionId)));
                table_->setItem(r, 7, new QTableWidgetItem(b.jobNames.value(a.jobTitleId)));
                table_->setItem(r, 8, new QTableWidgetItem(b.roleNames.value(a.id).join(u", "_s)));
            }
            fitTableColumnsToContent(table_);
        });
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
    passE->setPlaceholderText(isEdit ? u"Password baru (opsional)"_s : u"Password"_s);
    attachPasswordToggle(passE);

    auto* deptSuggest = new RelationSuggestInput(u"Cari & pilih departemen..."_s, f.body);
    auto* divSuggest = new RelationSuggestInput(u"Cari & pilih divisi..."_s, f.body);
    auto* jobSuggest = new RelationSuggestInput(u"Cari & pilih jabatan..."_s, f.body);
    auto* roleSuggest = new RelationSuggestInput(u"Cari & pilih role..."_s, f.body);
    auto* activeSwitch = new ToggleSwitch(f.body);
    activeSwitch->setChecked(isEdit ? existing->isActive : true, false);

    struct FormRelBundle {
        QVector<SuggestOption> depts, divs, jobs, roles;
        QStringList existRoles;
    };
    const QString existAccId = isEdit ? existing->id : QString();
    const QString existDeptId = isEdit ? existing->departmentId : QString();
    const QString existDivId = isEdit ? existing->divisionId : QString();
    const QString existJobId = isEdit ? existing->jobTitleId : QString();

    core::AsyncTaskRunner::run(
        host,
        [targetCorpId, targetBranchId, isEdit, existAccId]() -> FormRelBundle {
            FormRelBundle b;
            modules::organization::OrganizationRepository orgRepo;
            for (const auto& d : orgRepo.listDepartments(targetCorpId, targetBranchId))
                b.depts.append({d.id, u"%1 — %2"_s.arg(d.code, d.name), d.code});
            for (const auto& v : orgRepo.listDivisions(targetCorpId, targetBranchId))
                b.divs.append({v.id, u"%1 — %2"_s.arg(v.code, v.name), v.code});
            for (const auto& j : orgRepo.listJobTitles(targetCorpId, targetBranchId))
                b.jobs.append({j.id, u"%1 — %2"_s.arg(j.code, j.name), j.code});
            modules::auth::AuthRepository authRepo;
            for (const auto& r : authRepo.listRoles(targetCorpId, targetBranchId))
                b.roles.append({r.id, u"%1 — %2"_s.arg(r.code, r.name), r.code});
            if (isEdit) b.existRoles = authRepo.getAccountRoleIds(existAccId);
            return b;
        },
        [deptSuggest, divSuggest, jobSuggest, roleSuggest, existDeptId, existDivId, existJobId](const FormRelBundle& b) {
            deptSuggest->setOptions(b.depts);
            if (!existDeptId.isEmpty()) deptSuggest->setSelectedId(existDeptId);
            divSuggest->setOptions(b.divs);
            if (!existDivId.isEmpty()) divSuggest->setSelectedId(existDivId);
            jobSuggest->setOptions(b.jobs);
            if (!existJobId.isEmpty()) jobSuggest->setSelectedId(existJobId);
            roleSuggest->setOptions(b.roles);
            if (!b.existRoles.isEmpty()) roleSuggest->setSelectedId(b.existRoles.first());
        });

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

    QPointer<AccountListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, existAccId, key, isEdit, corpId = targetCorpId, branchId = targetBranchId, empCodeE, userE,
             nameE, emailE, birthE, passE, deptSuggest, divSuggest, jobSuggest, roleSuggest, activeSwitch,
             submitBtn = f.submitButton, mode = mode_]() {
                if (empCodeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"ID Karyawan dan Nama Lengkap wajib diisi."_s, mode,
                                                 host);
                    return;
                }
                modules::auth::AccountRecord acc;
                acc.id = existAccId;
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
                const QString passText = passE->text();
                const QStringList rids = roleSuggest->selectedId().isEmpty()
                                             ? QStringList{}
                                             : QStringList{roleSuggest->selectedId()};

                submitBtn->setEnabled(false);
                core::AsyncTaskRunner::run(
                    host,
                    [isEdit, acc, passText, rids]() {
                        modules::auth::AuthRepository repo;
                        if (isEdit) {
                            const QString newHash =
                                passText.isEmpty() ? QString() : core::PasswordHasher::hashPassword(passText);
                            return repo.updateAccount(acc, newHash, rids);
                        }
                        const QString hash =
                            core::PasswordHasher::hashPassword(passText.isEmpty() ? u"123456"_s : passText);
                        return repo.createAccount(acc, hash, rids);
                    },
                    [self, host, key, submitBtn, mode](const database::DbResult& res) {
                        submitBtn->setEnabled(true);
                        if (!res.ok) {
                            FramelessModalDialog::notice(u"Gagal Menyimpan"_s, res.error, mode, host);
                            return;
                        }
                        if (self) {
                            self->refresh();
                            emit self->closeFormTabRequested(key);
                        }
                    });
            });
    emit openFormTabRequested(key, title, host);
}

void AccountListPage::onExportExcel() {
    QString outPath = QFileDialog::getSaveFileName(this, u"Export Data Karyawan (.xlsx)"_s,
                                                   defaultSaveFilePath(u"Data_Karyawan.xlsx"_s),
                                                   u"Excel Workbook (*.xlsx)"_s);
    if (outPath.isEmpty()) return;
    if (!outPath.endsWith(u".xlsx"_s, Qt::CaseInsensitive)) outPath += u".xlsx"_s;

    core::AsyncTaskRunner::run(
        this,
        [corpId = corpId_, branchId = branchId_, outPath]() -> QString {
            modules::auth::AuthRepository authRepo;
            const auto accounts = authRepo.listAccounts(corpId, branchId);
            modules::organization::OrganizationRepository orgRepo;
            QHash<QString, QString> deptMap, divMap, jobMap;
            for (const auto& d : orgRepo.listDepartments(corpId, branchId)) deptMap.insert(d.id, d.name);
            for (const auto& d : orgRepo.listDivisions(corpId, branchId)) divMap.insert(d.id, d.name);
            for (const auto& j : orgRepo.listJobTitles(corpId, branchId)) jobMap.insert(j.id, j.name);

            QStringList accIds;
            for (const auto& a : accounts) accIds.append(a.id);
            const auto roleMap = modules::common::LookupRepository().resolveAccountRoleNames(accIds);

            QVector<QStringList> rows;
            rows.reserve(accounts.size());
            for (const auto& a : accounts) {
                const QString roleStr = roleMap.value(a.id).isEmpty() ? u"EMPLOYEE"_s : roleMap.value(a.id).first();
                rows.append({
                    a.employeeCode,
                    a.username,
                    a.fullName,
                    a.email,
                    a.birthDate,
                    deptMap.value(a.departmentId),
                    divMap.value(a.divisionId),
                    jobMap.value(a.jobTitleId),
                    roleStr,
                    QString(),
                    a.isActive ? u"YA"_s : u"TIDAK"_s,
                });
            }
            if (rows.isEmpty()) {
                rows.append({u"EMP-001"_s, u"emp_001"_s, u"Contoh Karyawan"_s, u"emp001@example.com"_s,
                             u"1995-05-15"_s, u"Teknologi & Produk"_s, u"IT"_s, u"Software Engineer"_s,
                             u"EMPLOYEE"_s, QString(), u"YA"_s});
            }

            QString err;
            if (!modules::salary::SalaryXlsxCodec::writeTemplateXlsx(
                    outPath, modules::auth::AccountSpreadsheetImporter::standardHeaders(), rows, &err)) {
                return err.isEmpty() ? u"Gagal menyimpan file Excel."_s : err;
            }
            return {};
        },
        [this, outPath](const QString& err) {
            if (!err.isEmpty()) {
                FramelessModalDialog::notice(u"Gagal Export Excel"_s, err, mode_, this);
                return;
            }
            FramelessModalDialog::notice(u"Export Berhasil"_s, u"Data karyawan disimpan ke:\n%1"_s.arg(outPath), mode_,
                                         this);
        });
}

void AccountListPage::onImportExcel() {
    QString targetCorpId;
    QString targetBranchId;
    if (!ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) {
        return;
    }

    const QString tabKey = u"import:accounts:%1:%2"_s.arg(targetCorpId, targetBranchId);
    auto* tab = new AccountExcelImportTab(targetCorpId, targetBranchId, mode_, this);
    QPointer<AccountListPage> self(this);
    connect(tab, &AccountExcelImportTab::importCompleted, this, [self]() {
        if (self) self->refresh();
    });
    connect(tab, &AccountExcelImportTab::closeRequested, this, [self, tabKey]() {
        if (self) emit self->closeFormTabRequested(tabKey);
    });
    emit openFormTabRequested(tabKey, u"Import Excel Karyawan"_s, tab);
}

} // namespace salaryreport::views::auth
