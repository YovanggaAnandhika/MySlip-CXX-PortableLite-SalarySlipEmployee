#include "views/components/master/PayrollConfigPages.h"

#include "modules/master/MasterConfigRepository.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::master {

// 1. Salary Components
SalaryComponentListPage::SalaryComponentListPage(const QString& corpId, const QString& branchId, ThemeMode mode,
                                                 QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Komponen Gaji"_s,
        u"Master komponen pendapatan & potongan gaji (2× klik atau klik kanan untuk ubah/hapus)"_s,
        {u"Kode"_s, u"Nama Komponen"_s, u"Kategori"_s, u"Kena Pajak?"_s, u"Urutan"_s}, 1, u"Tambah Komponen Gaji"_s,
        [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Komponen"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::master::MasterConfigRepository().deleteSalaryComponent(items_[r].id);
                refresh();
            }
        });
    refresh();
}

void SalaryComponentListPage::refresh() {
    items_ = modules::master::MasterConfigRepository().listSalaryComponents(corpId_, branchId_);
    table_->setRowCount(0);
    for (const auto& c : items_) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(c.code));
        table_->setItem(r, 1, new QTableWidgetItem(c.name));
        table_->setItem(r, 2, new QTableWidgetItem(c.category));
        table_->setItem(r, 3, new QTableWidgetItem(c.isTaxable ? u"Ya"_s : u"Tidak"_s));
        table_->setItem(r, 4, new QTableWidgetItem(QString::number(c.sortOrder)));
    }
    fitTableColumnsToContent(table_);
}

void SalaryComponentListPage::openForm(const modules::master::SalaryComponentRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"comp:edit:%1"_s.arg(existing->id) : u"comp:new"_s;
    const QString title = isEdit ? u"Edit Komponen: %1"_s.arg(existing->code) : u"Tambah Komponen Gaji"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Kelola komponen pendapatan & potongan (salary_components)"_s,
                                   u"SIMPAN KOMPONEN"_s);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* catC = new QComboBox(f.body);
    catC->addItems({u"EARNING"_s, u"DEDUCTION"_s, u"ATTENDANCE"_s});
    if (isEdit) catC->setCurrentText(existing->category);
    auto* sortS = new QSpinBox(f.body);
    sortS->setValue(isEdit ? existing->sortOrder : 10);
    auto* taxSwitch = new ToggleSwitch(f.body);
    taxSwitch->setChecked(isEdit ? existing->isTaxable : true, false);

    f.grid->addWidget(makeFieldBlock(u"Kode Komponen"_s, codeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Komponen"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Kategori"_s, catC, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Urutan Tampil"_s, sortS, f.body), 1, 1);
    f.grid->addWidget(makeToggleBlock(u"Komponen Kena Pajak (PPh 21)"_s, taxSwitch, f.body), 2, 0);

    const QString id = isEdit ? existing->id : QString();
    QPointer<SalaryComponentListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = corpId_, branchId = branchId_, codeE, nameE, catC, sortS, taxSwitch,
             mode = mode_]() {
                if (codeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Kode dan Nama Komponen wajib diisi."_s, mode, host);
                    return;
                }
                modules::master::SalaryComponentRecord r;
                r.id = id;
                r.corporationId = corpId;
                r.branchId = branchId;
                r.code = codeE->text();
                r.name = nameE->text();
                r.category = catC->currentText();
                r.sortOrder = sortS->value();
                r.isTaxable = taxSwitch->isChecked();
                modules::master::MasterConfigRepository().upsertSalaryComponent(r);
                if (self) {
                    self->refresh();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

// 2. Tax Configs
TaxConfigListPage::TaxConfigListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Pengaturan Pajak (PPh 21, PPN & BPJS)"_s,
        u"Konfigurasi tarif dan potongan pajak (2× klik atau klik kanan untuk ubah/hapus)"_s,
        {u"Kode"_s, u"Nama Pajak / Iuran"_s, u"Tipe"_s, u"Tarif (%)"_s, u"Potong THP?"_s, u"Aktif Default?"_s}, 1,
        u"Tambah Konfigurasi Pajak"_s, [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Pajak"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this, true)) {
                modules::master::MasterConfigRepository().deleteTaxConfig(items_[r].id);
                refresh();
            }
        });
    refresh();
}

void TaxConfigListPage::refresh() {
    items_ = modules::master::MasterConfigRepository().listTaxConfigs(corpId_, branchId_);
    table_->setRowCount(0);
    for (const auto& t : items_) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(t.code));
        table_->setItem(r, 1, new QTableWidgetItem(t.name));
        table_->setItem(r, 2, new QTableWidgetItem(t.taxType));
        table_->setItem(r, 3, new QTableWidgetItem(QString::number(t.rate, 'f', 2)));
        table_->setItem(r, 4, new QTableWidgetItem(t.isDeductionFromThp ? u"Ya"_s : u"Tidak"_s));
        table_->setItem(r, 5, new QTableWidgetItem(t.isDefaultActive ? u"Aktif"_s : u"Opsional"_s));
    }
    fitTableColumnsToContent(table_);
}

void TaxConfigListPage::openForm(const modules::master::TaxConfigRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"tax:edit:%1"_s.arg(existing->id) : u"tax:new"_s;
    const QString title = isEdit ? u"Edit Pajak: %1"_s.arg(existing->code) : u"Tambah Pajak"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Aturan PPh 21, PPN, BPJS TK & BPJS Kesehatan (tax_configs)"_s,
                                   u"SIMPAN KONFIGURASI PAJAK"_s);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* typeC = new QComboBox(f.body);
    typeC->addItems({u"PERCENTAGE"_s, u"FIXED"_s, u"PROGRESSIVE"_s});
    if (isEdit) typeC->setCurrentText(existing->taxType);
    auto* rateS = new QDoubleSpinBox(f.body);
    rateS->setRange(0.0, 100.0);
    rateS->setDecimals(2);
    rateS->setValue(isEdit ? existing->rate : 0.0);
    auto* dedSwitch = new ToggleSwitch(f.body);
    dedSwitch->setChecked(isEdit ? existing->isDeductionFromThp : true, false);
    auto* actSwitch = new ToggleSwitch(f.body);
    actSwitch->setChecked(isEdit ? existing->isDefaultActive : true, false);

    f.grid->addWidget(makeFieldBlock(u"Kode Pajak"_s, codeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Pajak / Iuran"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Tipe Perhitungan"_s, typeC, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Tarif (%)"_s, rateS, f.body), 1, 1);
    f.grid->addWidget(makeToggleBlock(u"Mengurangi Take Home Pay"_s, dedSwitch, f.body), 2, 0);
    f.grid->addWidget(makeToggleBlock(u"Aktif Default saat Import CSV"_s, actSwitch, f.body), 2, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<TaxConfigListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = corpId_, branchId = branchId_, codeE, nameE, typeC, rateS, dedSwitch, actSwitch,
             mode = mode_]() {
                if (codeE->text().trimmed().isEmpty() || nameE->text().trimmed().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Kode dan Nama Pajak wajib diisi."_s, mode, host);
                    return;
                }
                modules::master::TaxConfigRecord r;
                r.id = id;
                r.corporationId = corpId;
                r.branchId = branchId;
                r.code = codeE->text();
                r.name = nameE->text();
                r.taxType = typeC->currentText();
                r.rate = rateS->value();
                r.isDeductionFromThp = dedSwitch->isChecked();
                r.isDefaultActive = actSwitch->isChecked();
                modules::master::MasterConfigRepository().upsertTaxConfig(r);
                if (self) {
                    self->refresh();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

// 3. CSV Column Mappings
CsvMappingListPage::CsvMappingListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Setting Nama Kolom Excel / CSV"_s,
        u"Petakan header kolom Excel/CSV ke field sistem (2× klik atau klik kanan untuk ubah/hapus)"_s,
        {u"Profil"_s, u"Header Kolom Excel/CSV"_s, u"Target Tipe"_s, u"Target Key"_s, u"Wajib?"_s, u"Aktif?"_s}, 1,
        u"Tambah Mapping Kolom Excel"_s, [this]() { refresh(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Mapping"_s, u"Hapus kolom \"%1\"?"_s.arg(items_[r].excelColumnHeader),
                                              mode_, this, true)) {
                modules::master::MasterConfigRepository().deleteCsvMapping(items_[r].id);
                refresh();
            }
        });
    refresh();
}

void CsvMappingListPage::refresh() {
    items_ = modules::master::MasterConfigRepository().listCsvMappings(corpId_, branchId_);
    table_->setRowCount(0);
    for (const auto& m : items_) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(m.profileName));
        table_->setItem(r, 1, new QTableWidgetItem(m.excelColumnHeader));
        table_->setItem(r, 2, new QTableWidgetItem(m.targetType));
        table_->setItem(r, 3, new QTableWidgetItem(m.targetKey));
        table_->setItem(r, 4, new QTableWidgetItem(m.isRequired ? u"Ya"_s : u"Tidak"_s));
        table_->setItem(r, 5, new QTableWidgetItem(m.isActive ? u"Aktif"_s : u"Nonaktif"_s));
    }
    fitTableColumnsToContent(table_);
}

void CsvMappingListPage::openForm(const modules::master::CsvColumnMappingRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"map:edit:%1"_s.arg(existing->id) : u"map:new"_s;
    const QString title = isEdit ? u"Edit Kolom: %1"_s.arg(existing->excelColumnHeader) : u"Tambah Mapping Kolom Excel"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Setting nama kolom Excel/CSV (csv_column_mappings)"_s,
                                   u"SIMPAN MAPPING KOLOM"_s);

    auto* profE = new QLineEdit(isEdit ? existing->profileName : u"Default"_s, f.body);
    auto* hdrE = new QLineEdit(isEdit ? existing->excelColumnHeader : QString(), f.body);
    auto* typeC = new QComboBox(f.body);
    typeC->addItems({u"IDENTITY"_s, u"COMPONENT"_s, u"TAX"_s, u"SUMMARY"_s});
    if (isEdit) typeC->setCurrentText(existing->targetType);

    auto* keySuggest = new RelationSuggestInput(u"Cari kode komponen / pajak / field..."_s, f.body);
    auto populateTargetSuggestions = [keySuggest, corpId = corpId_, branchId = branchId_](const QString& type) {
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
    QPointer<CsvMappingListPage> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = corpId_, branchId = branchId_, profE, hdrE, typeC, keySuggest, reqSwitch,
             actSwitch, mode = mode_]() {
                const QString targetKeyVal =
                    keySuggest->selectedId().isEmpty() ? keySuggest->selectedLabel() : keySuggest->selectedId();
                if (hdrE->text().trimmed().isEmpty() || targetKeyVal.isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Header Kolom dan Target Key wajib diisi."_s, mode, host);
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
                    self->refresh();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
