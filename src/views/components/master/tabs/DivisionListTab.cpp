#include "views/components/master/tabs/DivisionListTab.h"

#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/RelationSuggestInput.h"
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

DivisionListTab::DivisionListTab(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"Kode"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Divisi"_s, u"Departemen"_s, u"Deskripsi"_s}, 5,
        [this]() { refreshData(); },
        [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Divisi"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::organization::OrganizationRepository().deleteDivision(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString DivisionListTab::addTooltip() const {
    return u"Tambah Divisi Baru"_s;
}

void DivisionListTab::onAddRequested() {
    openForm(nullptr);
}

void DivisionListTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void DivisionListTab::refreshData() {
    items_ = modules::organization::OrganizationRepository().listDivisions(corpId_, branchId_);
    table_->setRowCount(0);
    const auto range = computePageRange(pagination_, items_.size());
    for (int i = range.offset; i < range.end; ++i) {
        const auto& v = items_[i];
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(v.code));
        table_->setItem(r, 1, new QTableWidgetItem(v.corporationName));
        table_->setItem(r, 2, new QTableWidgetItem(v.branchName));
        table_->setItem(r, 3, new QTableWidgetItem(v.name));
        table_->setItem(r, 4, new QTableWidgetItem(v.departmentName));
        table_->setItem(r, 5, new QTableWidgetItem(v.description));
    }
    fitTableColumnsToContent(table_);
}

void DivisionListTab::openForm(const modules::organization::DivisionRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"div:edit:%1"_s.arg(existing->id) : u"div:new"_s;
    const QString title = isEdit ? u"Edit Divisi: %1"_s.arg(existing->code) : u"Tambah Divisi"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Data master divisi"_s, u"SIMPAN DIVISI"_s);

    auto* deptSuggest = new RelationSuggestInput(u"Cari & pilih departemen..."_s, f.body);
    QVector<SuggestOption> deptOpts;
    for (const auto& d : modules::organization::OrganizationRepository().listDepartments(targetCorpId, targetBranchId)) {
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
    QPointer<DivisionListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = targetCorpId, branchId = targetBranchId, deptSuggest, codeE, nameE, descE,
             mode = mode_]() {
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
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
