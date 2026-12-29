#include "views/components/master/tabs/JobTitleListTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/common/LookupRepository.h"
#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/PaginationBar.h"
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

JobTitleListTab::JobTitleListTab(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"Kode"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Jabatan"_s, u"Level"_s, u"Divisi"_s}, 3,
        [this]() { refreshData(); },
        [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Jabatan"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::organization::OrganizationRepository().deleteJobTitle(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString JobTitleListTab::addTooltip() const {
    return u"Tambah Jabatan Baru"_s;
}

void JobTitleListTab::onAddRequested() {
    openForm(nullptr);
}

void JobTitleListTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void JobTitleListTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct JobPageBundle {
        modules::PagedResult<modules::organization::JobTitleRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
        QHash<QString, QString> divNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> JobPageBundle {
            JobPageBundle b;
            b.paged = modules::organization::OrganizationRepository().listJobTitlesPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds, divIds;
            for (const auto& j : b.paged.items) {
                corpIds.append(j.corporationId);
                branchIds.append(j.branchId);
                divIds.append(j.divisionId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            b.divNames = lookup.resolveDivisionNames(divIds);
            return b;
        },
        [this](const JobPageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& j : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(j.code));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(j.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(j.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(j.name));
                table_->setItem(r, 4, new QTableWidgetItem(j.level));
                table_->setItem(r, 5, new QTableWidgetItem(b.divNames.value(j.divisionId)));
            }
            fitTableColumnsToContent(table_);
        });
}

void JobTitleListTab::openForm(const modules::organization::JobTitleRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"job:edit:%1"_s.arg(existing->id) : u"job:new"_s;
    const QString title = isEdit ? u"Edit Jabatan: %1"_s.arg(existing->code) : u"Tambah Jabatan"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Data master jabatan"_s, u"SIMPAN JABATAN"_s);

    auto* divSuggest = new RelationSuggestInput(u"Cari & pilih divisi..."_s, f.body);
    QVector<SuggestOption> divOpts;
    for (const auto& v : modules::organization::OrganizationRepository().listDivisions(targetCorpId, targetBranchId)) {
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
    QPointer<JobTitleListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = targetCorpId, branchId = targetBranchId, divSuggest, codeE, nameE, lvlE,
             mode = mode_]() {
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
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
