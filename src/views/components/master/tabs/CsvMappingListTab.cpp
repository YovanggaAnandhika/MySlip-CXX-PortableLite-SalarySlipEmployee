#include "views/components/master/tabs/CsvMappingListTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/common/LookupRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::master {

CsvMappingListTab::CsvMappingListTab(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this,
        {u"Profil"_s, u"Perusahaan"_s, u"Cabang"_s, u"Header Kolom Excel/CSV"_s, u"Target Tipe"_s, u"Target Key"_s,
         u"Wajib?"_s, u"Aktif?"_s},
        3,
        [this]() { refreshData(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Mapping"_s, u"Hapus kolom \"%1\"?"_s.arg(items_[r].excelColumnHeader),
                                              mode_, this, true)) {
                modules::master::MasterConfigRepository().deleteCsvMapping(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString CsvMappingListTab::addTooltip() const {
    return u"Tambah Mapping Kolom Excel"_s;
}

void CsvMappingListTab::onAddRequested() {
    openForm(nullptr);
}

void CsvMappingListTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void CsvMappingListTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct MapPageBundle {
        modules::PagedResult<modules::master::CsvColumnMappingRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> MapPageBundle {
            MapPageBundle b;
            b.paged =
                modules::master::MasterConfigRepository().listCsvMappingsPaged(corpId, branchId, QString(), limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& m : b.paged.items) {
                corpIds.append(m.corporationId);
                branchIds.append(m.branchId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            return b;
        },
        [this](const MapPageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& m : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(m.profileName));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(m.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(m.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(m.excelColumnHeader));
                table_->setItem(r, 4, new QTableWidgetItem(m.targetType));
                table_->setItem(r, 5, new QTableWidgetItem(m.targetKey));
                table_->setItem(r, 6, new QTableWidgetItem(m.isRequired ? u"Ya"_s : u"Tidak"_s));
                table_->setItem(r, 7, new QTableWidgetItem(m.isActive ? u"Aktif"_s : u"Nonaktif"_s));
            }
            fitTableColumnsToContent(table_);
        });
}

void CsvMappingListTab::openForm(const modules::master::CsvColumnMappingRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"map:edit:%1"_s.arg(existing->id) : u"map:new"_s;
    const QString title =
        isEdit ? u"Edit Kolom: %1"_s.arg(existing->excelColumnHeader) : u"Tambah Mapping Kolom Excel"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Mapping header kolom Excel & CSV"_s, u"SIMPAN MAPPING KOLOM"_s);

    auto* profE = new QLineEdit(isEdit ? existing->profileName : u"Default"_s, f.body);
    auto* hdrE = new QLineEdit(isEdit ? existing->excelColumnHeader : QString(), f.body);
    auto* typeC = new QComboBox(f.body);
    typeC->addItems({u"IDENTITY"_s, u"COMPONENT"_s, u"TAX"_s, u"SUMMARY"_s});
    if (isEdit) typeC->setCurrentText(existing->targetType);

    auto* keySuggest = new RelationSuggestInput(u"Cari kode komponen / pajak / field..."_s, f.body);
    auto populateTargetSuggestions = [keySuggest, corpId = targetCorpId, branchId = targetBranchId](const QString& type) {
        QVector<SuggestOption> opts;
        modules::master::MasterConfigRepository repo;
        if (type == u"COMPONENT"_s) {
            for (const auto& c : repo.listSalaryComponents(corpId, branchId)) {
                opts.append({c.code, u"%1 — %2"_s.arg(c.code, c.name), c.code});
            }
        } else if (type == u"TAX"_s) {
            for (const auto& t : repo.listTaxConfigs(corpId, branchId)) {
                opts.append({t.code, u"%1 — %2"_s.arg(t.code, t.name), t.code});
            }
        } else if (type == u"IDENTITY"_s) {
            opts = {{u"row_no"_s, u"row_no — Nomor Baris"_s, {}},
                    {u"employee_code"_s, u"employee_code — ID / NIP Karyawan"_s, {}},
                    {u"employee_name"_s, u"employee_name — Nama Karyawan"_s, {}},
                    {u"employee_email"_s, u"employee_email — Email"_s, {}},
                    {u"birth_date"_s, u"birth_date — Tanggal Lahir"_s, {}},
                    {u"division_name"_s, u"division_name — Divisi"_s, {}},
                    {u"attendance_days"_s, u"attendance_days — Jumlah Hadir"_s, {}}};
        } else {
            opts = {{u"gross_total"_s, u"gross_total — Total Pendapatan"_s, {}},
                    {u"take_home_pay"_s, u"take_home_pay — Take Home Pay"_s, {}}};
        }
        keySuggest->setOptions(opts);
    };
    populateTargetSuggestions(typeC->currentText());
    if (isEdit && !existing->targetKey.isEmpty()) keySuggest->setSelectedId(existing->targetKey);
    connect(typeC, &QComboBox::currentTextChanged, host, populateTargetSuggestions);

    auto* reqSwitch = new ToggleSwitch(f.body);
    reqSwitch->setChecked(isEdit && existing->isRequired, false);
    auto* actSwitch = new ToggleSwitch(f.body);
    actSwitch->setChecked(isEdit ? existing->isActive : true, false);

    f.grid->addWidget(makeFieldBlock(u"Profil Mapping"_s, profE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Header Kolom Excel / CSV"_s, hdrE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Tipe Target"_s, typeC, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Target Key / Kode Komponen / Pajak"_s, keySuggest, f.body, true), 1, 1);
    f.grid->addWidget(makeToggleBlock(u"Kolom Wajib Ada di CSV"_s, reqSwitch, f.body), 2, 0);
    f.grid->addWidget(makeToggleBlock(u"Aktif"_s, actSwitch, f.body), 2, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<CsvMappingListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = targetCorpId, branchId = targetBranchId, profE, hdrE, typeC, keySuggest, reqSwitch,
             actSwitch, mode = mode_]() {
                const QString targetKeyVal =
                    keySuggest->selectedId().isEmpty() ? keySuggest->selectedLabel() : keySuggest->selectedId();
                if (hdrE->text().trimmed().isEmpty() || targetKeyVal.isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Header Kolom dan Target Key wajib diisi."_s, mode,
                                                 host);
                    return;
                }
                modules::master::CsvColumnMappingRecord r;
                r.id = id;
                r.corporationId = corpId;
                r.branchId = branchId;
                r.profileName = profE->text();
                r.excelColumnHeader = hdrE->text();
                r.targetType = typeC->currentText();
                r.targetKey = targetKeyVal;
                r.isRequired = reqSwitch->isChecked();
                r.isActive = actSwitch->isChecked();
                modules::master::MasterConfigRepository().upsertCsvMapping(r);
                if (self) {
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
