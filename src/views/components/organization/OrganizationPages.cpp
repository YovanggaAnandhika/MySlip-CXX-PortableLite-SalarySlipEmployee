#include "views/components/organization/OrganizationPages.h"

#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::organization {

// 1. Corporations
CorporationListPage::CorporationListPage(ThemeMode mode, QWidget* parent) : QWidget(parent), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Perusahaan (Corporations)"_s,
        u"Kelola master entitas perusahaan (2× klik atau klik kanan untuk ubah/hapus)"_s,
        {u"Kode"_s, u"Nama Perusahaan"_s, u"NPWP"_s, u"Email"_s, u"Telepon"_s}, 1, u"Tambah Perusahaan Baru"_s,
        [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Perusahaan"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::organization::OrganizationRepository().deleteCorporation(items_[r].id);
                refresh();
            }
        });
    refresh();
}

void CorporationListPage::refresh() {
    items_ = modules::organization::OrganizationRepository().listCorporations();
    table_->setRowCount(0);
    for (const auto& c : items_) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(c.code));
        table_->setItem(r, 1, new QTableWidgetItem(c.name));
        table_->setItem(r, 2, new QTableWidgetItem(c.npwp));
        table_->setItem(r, 3, new QTableWidgetItem(c.email));
        table_->setItem(r, 4, new QTableWidgetItem(c.phone));
    }
    fitTableColumnsToContent(table_);
}

void CorporationListPage::openForm(const modules::organization::CorporationRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"corp:edit:%1"_s.arg(existing->id) : u"corp:new"_s;
    const QString title = isEdit ? u"Edit Perusahaan: %1"_s.arg(existing->code) : u"Tambah Perusahaan"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Data entitas perusahaan (corporations)"_s, u"SIMPAN PERUSAHAAN"_s);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* npwpE = new QLineEdit(isEdit ? existing->npwp : QString(), f.body);
    auto* emailE = new QLineEdit(isEdit ? existing->email : QString(), f.body);
    auto* phoneE = new QLineEdit(isEdit ? existing->phone : QString(), f.body);
    auto* addrE = new QLineEdit(isEdit ? existing->address : QString(), f.body);

    f.grid->addWidget(makeFieldBlock(u"Kode Perusahaan"_s, codeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Perusahaan"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"NPWP"_s, npwpE, f.body), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Email"_s, emailE, f.body), 1, 1);
    f.grid->addWidget(makeFieldBlock(u"Telepon"_s, phoneE, f.body), 2, 0);
    f.grid->addWidget(makeFieldBlock(u"Alamat"_s, addrE, f.body), 2, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<CorporationListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host, [self, host, id, key, codeE, nameE, npwpE, emailE, phoneE, addrE, mode = mode_]() {
        if (codeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
            FramelessModalDialog::notice(u"Validasi"_s, u"Kode dan Nama Perusahaan wajib diisi."_s, mode, host);
            return;
        }
        modules::organization::CorporationRecord r;
        r.id = id;
        r.code = codeE->text();
        r.name = nameE->text();
        r.npwp = npwpE->text();
        r.email = emailE->text();
        r.phone = phoneE->text();
        r.address = addrE->text();
        modules::organization::OrganizationRepository().upsertCorporation(r);
        if (self) {
            self->refresh();
            emit self->closeFormTabRequested(key);
        }
    });
    emit openFormTabRequested(key, title, host);
}

// 2. Branches
BranchListPage::BranchListPage(const QString& corpId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Cabang (Branches)"_s, u"Kelola kantor cabang di bawah perusahaan aktif"_s,
        {u"Kode"_s, u"Nama Cabang"_s, u"Pusat?"_s, u"Email"_s, u"Telepon"_s}, 1, u"Tambah Cabang Baru"_s,
        [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Cabang"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this, true)) {
                modules::organization::OrganizationRepository().deleteBranch(items_[r].id);
                refresh();
            }
        });
    refresh();
}

void BranchListPage::refresh() {
    items_ = modules::organization::OrganizationRepository().listBranches(corpId_);
    table_->setRowCount(0);
    for (const auto& b : items_) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(b.code));
        table_->setItem(r, 1, new QTableWidgetItem(b.name));
        table_->setItem(r, 2, new QTableWidgetItem(b.isHeadOffice ? u"Ya"_s : u"Tidak"_s));
        table_->setItem(r, 3, new QTableWidgetItem(b.email));
        table_->setItem(r, 4, new QTableWidgetItem(b.phone));
    }
    fitTableColumnsToContent(table_);
}

void BranchListPage::openForm(const modules::organization::BranchRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"branch:edit:%1"_s.arg(existing->id) : u"branch:new"_s;
    const QString title = isEdit ? u"Edit Cabang: %1"_s.arg(existing->code) : u"Tambah Cabang"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Data kantor cabang (branches)"_s, u"SIMPAN CABANG"_s);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* emailE = new QLineEdit(isEdit ? existing->email : QString(), f.body);
    auto* phoneE = new QLineEdit(isEdit ? existing->phone : QString(), f.body);
    auto* addrE = new QLineEdit(isEdit ? existing->address : QString(), f.body);
    auto* hoSwitch = new ToggleSwitch(f.body);
    hoSwitch->setChecked(isEdit && existing->isHeadOffice, false);

    f.grid->addWidget(makeFieldBlock(u"Kode Cabang"_s, codeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Cabang"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Email"_s, emailE, f.body), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Telepon"_s, phoneE, f.body), 1, 1);
    f.grid->addWidget(makeFieldBlock(u"Alamat"_s, addrE, f.body), 2, 0);
    f.grid->addWidget(makeToggleBlock(u"Kantor Pusat (Head Office)"_s, hoSwitch, f.body), 2, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<BranchListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host, [self, host, id, key, corpId = corpId_, codeE, nameE, emailE, phoneE, addrE, hoSwitch, mode = mode_]() {
        if (codeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
            FramelessModalDialog::notice(u"Validasi"_s, u"Kode dan Nama Cabang wajib diisi."_s, mode, host);
            return;
        }
        modules::organization::BranchRecord r;
        r.id = id;
        r.corporationId = corpId;
        r.code = codeE->text();
        r.name = nameE->text();
        r.email = emailE->text();
        r.phone = phoneE->text();
        r.address = addrE->text();
        r.isHeadOffice = hoSwitch->isChecked();
        modules::organization::OrganizationRepository().upsertBranch(r);
        if (self) {
            self->refresh();
            emit self->closeFormTabRequested(key);
        }
    });
    emit openFormTabRequested(key, title, host);
}

// 3. Departments
DepartmentListPage::DepartmentListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Departemen"_s, u"Master data departemen (accounts_departments)"_s,
        {u"Kode"_s, u"Nama Departemen"_s, u"Deskripsi"_s}, 2, u"Tambah Departemen Baru"_s,
        [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Departemen"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::organization::OrganizationRepository().deleteDepartment(items_[r].id);
                refresh();
            }
        });
    refresh();
}

void DepartmentListPage::refresh() {
    items_ = modules::organization::OrganizationRepository().listDepartments(corpId_, branchId_);
    table_->setRowCount(0);
    for (const auto& d : items_) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(d.code));
        table_->setItem(r, 1, new QTableWidgetItem(d.name));
        table_->setItem(r, 2, new QTableWidgetItem(d.description));
    }
    fitTableColumnsToContent(table_);
}

void DepartmentListPage::openForm(const modules::organization::DepartmentRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"dept:edit:%1"_s.arg(existing->id) : u"dept:new"_s;
    const QString title = isEdit ? u"Edit Departemen: %1"_s.arg(existing->code) : u"Tambah Departemen"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Kelola master departemen"_s, u"SIMPAN DEPARTEMEN"_s);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* descE = new QLineEdit(isEdit ? existing->description : QString(), f.body);
    f.grid->addWidget(makeFieldBlock(u"Kode Departemen"_s, codeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Departemen"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Deskripsi"_s, descE, f.body), 1, 0, 1, 2);

    const QString id = isEdit ? existing->id : QString();
    QPointer<DepartmentListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host, [self, host, id, key, corpId = corpId_, branchId = branchId_, codeE, nameE, descE, mode = mode_]() {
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
            self->refresh();
            emit self->closeFormTabRequested(key);
        }
    });
    emit openFormTabRequested(key, title, host);
}

// 4. Divisions
DivisionListPage::DivisionListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Divisi"_s, u"Master data divisi (accounts_divisions)"_s,
        {u"Kode"_s, u"Nama Divisi"_s, u"Departemen"_s, u"Deskripsi"_s}, 3, u"Tambah Divisi Baru"_s,
        [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Divisi"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this, true)) {
                modules::organization::OrganizationRepository().deleteDivision(items_[r].id);
                refresh();
            }
        });
    refresh();
}

void DivisionListPage::refresh() {
    items_ = modules::organization::OrganizationRepository().listDivisions(corpId_, branchId_);
    table_->setRowCount(0);
    for (const auto& v : items_) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(v.code));
        table_->setItem(r, 1, new QTableWidgetItem(v.name));
        table_->setItem(r, 2, new QTableWidgetItem(v.departmentName));
        table_->setItem(r, 3, new QTableWidgetItem(v.description));
    }
    fitTableColumnsToContent(table_);
}

void DivisionListPage::openForm(const modules::organization::DivisionRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"div:edit:%1"_s.arg(existing->id) : u"div:new"_s;
    const QString title = isEdit ? u"Edit Divisi: %1"_s.arg(existing->code) : u"Tambah Divisi"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Kelola master divisi"_s, u"SIMPAN DIVISI"_s);

    auto* deptSuggest = new RelationSuggestInput(u"Cari & pilih departemen..."_s, f.body);
    QVector<SuggestOption> deptOpts;
    for (const auto& d : modules::organization::OrganizationRepository().listDepartments(corpId_, branchId_)) {
        deptOpts.append({d.id, u"%1 — %2"_s.arg(d.code, d.name), d.code});
    }
    deptSuggest->setOptions(deptOpts);
    if (isEdit && !existing->departmentId.isEmpty()) deptSuggest->setSelectedId(existing->departmentId);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* descE = new QLineEdit(isEdit ? existing->description : QString(), f.body);
    f.grid->addWidget(makeFieldBlock(u"Departemen Induk"_s, deptSuggest, f.body), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Kode Divisi"_s, codeE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Nama Divisi"_s, nameE, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Deskripsi"_s, descE, f.body), 1, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<DivisionListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host, [self, host, id, key, corpId = corpId_, branchId = branchId_, deptSuggest, codeE, nameE, descE, mode = mode_]() {
        if (codeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
            FramelessModalDialog::notice(u"Validasi"_s, u"Kode dan Nama Divisi wajib diisi."_s, mode, host);
            return;
        }
        modules::organization::DivisionRecord r;
        r.id = id;
        r.corporationId = corpId;
        r.branchId = branchId;
        r.departmentId = deptSuggest->selectedId();
        r.code = codeE->text();
        r.name = nameE->text();
        r.description = descE->text();
        modules::organization::OrganizationRepository().upsertDivision(r);
        if (self) {
            self->refresh();
            emit self->closeFormTabRequested(key);
        }
    });
    emit openFormTabRequested(key, title, host);
}

// 5. Job Titles
JobTitleListPage::JobTitleListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Jabatan (Job Title)"_s, u"Master data jabatan karyawan (accounts_job_titles)"_s,
        {u"Kode"_s, u"Nama Jabatan"_s, u"Level"_s, u"Divisi"_s}, 1, u"Tambah Jabatan Baru"_s,
        [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Jabatan"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this, true)) {
                modules::organization::OrganizationRepository().deleteJobTitle(items_[r].id);
                refresh();
            }
        });
    refresh();
}

void JobTitleListPage::refresh() {
    items_ = modules::organization::OrganizationRepository().listJobTitles(corpId_, branchId_);
    table_->setRowCount(0);
    for (const auto& j : items_) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(j.code));
        table_->setItem(r, 1, new QTableWidgetItem(j.name));
        table_->setItem(r, 2, new QTableWidgetItem(j.level));
        table_->setItem(r, 3, new QTableWidgetItem(j.divisionName));
    }
    fitTableColumnsToContent(table_);
}

void JobTitleListPage::openForm(const modules::organization::JobTitleRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"job:edit:%1"_s.arg(existing->id) : u"job:new"_s;
    const QString title = isEdit ? u"Edit Jabatan: %1"_s.arg(existing->code) : u"Tambah Jabatan"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Kelola master jabatan"_s, u"SIMPAN JABATAN"_s);

    auto* divSuggest = new RelationSuggestInput(u"Cari & pilih divisi..."_s, f.body);
    QVector<SuggestOption> divOpts;
    for (const auto& v : modules::organization::OrganizationRepository().listDivisions(corpId_, branchId_)) {
        divOpts.append({v.id, u"%1 — %2"_s.arg(v.code, v.name), v.code});
    }
    divSuggest->setOptions(divOpts);
    if (isEdit && !existing->divisionId.isEmpty()) divSuggest->setSelectedId(existing->divisionId);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* lvlE = new QLineEdit(isEdit ? existing->level : QString(), f.body);
    f.grid->addWidget(makeFieldBlock(u"Divisi"_s, divSuggest, f.body), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Kode Jabatan"_s, codeE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Nama Jabatan"_s, nameE, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Level"_s, lvlE, f.body), 1, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<JobTitleListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host, [self, host, id, key, corpId = corpId_, branchId = branchId_, divSuggest, codeE, nameE, lvlE, mode = mode_]() {
        if (codeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
            FramelessModalDialog::notice(u"Validasi"_s, u"Kode dan Nama Jabatan wajib diisi."_s, mode, host);
            return;
        }
        modules::organization::JobTitleRecord r;
        r.id = id;
        r.corporationId = corpId;
        r.branchId = branchId;
        r.divisionId = divSuggest->selectedId();
        r.code = codeE->text();
        r.name = nameE->text();
        r.level = lvlE->text();
        modules::organization::OrganizationRepository().upsertJobTitle(r);
        if (self) {
            self->refresh();
            emit self->closeFormTabRequested(key);
        }
    });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::organization
