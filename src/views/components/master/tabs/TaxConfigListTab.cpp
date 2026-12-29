#include "views/components/master/tabs/TaxConfigListTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/common/LookupRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QLocale>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::master {

TaxConfigListTab::TaxConfigListTab(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this,
        {u"Kode"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Pajak / Iuran"_s, u"Tipe"_s, u"Tarif %"_s, u"Potong THP?"_s,
         u"Aktif Default?"_s},
        3, [this]() { refreshData(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Pajak"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::master::MasterConfigRepository().deleteTaxConfig(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString TaxConfigListTab::addTooltip() const {
    return u"Tambah Konfigurasi Pajak"_s;
}

void TaxConfigListTab::onAddRequested() {
    openForm(nullptr);
}

void TaxConfigListTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void TaxConfigListTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct TaxPageBundle {
        modules::PagedResult<modules::master::TaxConfigRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> TaxPageBundle {
            TaxPageBundle b;
            b.paged = modules::master::MasterConfigRepository().listTaxConfigsPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& t : b.paged.items) {
                corpIds.append(t.corporationId);
                branchIds.append(t.branchId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            return b;
        },
        [this](const TaxPageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& t : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(t.code));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(t.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(t.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(t.name));
                table_->setItem(r, 4, new QTableWidgetItem(t.taxType));
                table_->setItem(r, 5, new QTableWidgetItem(QString::number(t.rate, 'f', 2)));
                table_->setItem(r, 6, new QTableWidgetItem(t.isDeductionFromThp ? u"Ya"_s : u"Tidak"_s));
                table_->setItem(r, 7, new QTableWidgetItem(t.isDefaultActive ? u"Aktif"_s : u"Opsional"_s));
            }
            fitTableColumnsToContent(table_);
        });
}

void TaxConfigListTab::openForm(const modules::master::TaxConfigRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"tax:edit:%1"_s.arg(existing->id) : u"tax:new"_s;
    const QString title = isEdit ? u"Edit Pajak: %1"_s.arg(existing->code) : u"Tambah Pajak"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Aturan PPh 21, PPN, BPJS TK & BPJS Kesehatan"_s,
                                   u"SIMPAN KONFIGURASI PAJAK"_s);

    auto* codeE = new QLineEdit(isEdit ? existing->code : QString(), f.body);
    auto* nameE = new QLineEdit(isEdit ? existing->name : QString(), f.body);
    auto* typeC = new QComboBox(f.body);
    typeC->addItems({u"PERCENTAGE"_s, u"FIXED"_s, u"PROGRESSIVE"_s});
    if (isEdit) typeC->setCurrentText(existing->taxType);
    auto* rateS = new QDoubleSpinBox(f.body);
    rateS->setLocale(QLocale(QLocale::Indonesian, QLocale::Indonesia));
    rateS->setGroupSeparatorShown(true);
    rateS->setRange(0.0, 999999999.0);
    rateS->setDecimals(2);
    rateS->setValue(isEdit ? existing->rate : 0.0);
    auto* dedSwitch = new ToggleSwitch(f.body);
    dedSwitch->setChecked(isEdit ? existing->isDeductionFromThp : true, false);
    auto* actSwitch = new ToggleSwitch(f.body);
    actSwitch->setChecked(isEdit ? existing->isDefaultActive : true, false);

    f.grid->addWidget(makeFieldBlock(u"Kode Pajak"_s, codeE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Nama Pajak / Iuran"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Tipe Perhitungan"_s, typeC, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Tarif %"_s, rateS, f.body), 1, 1);
    f.grid->addWidget(makeToggleBlock(u"Mengurangi Take Home Pay"_s, dedSwitch, f.body), 2, 0);
    f.grid->addWidget(makeToggleBlock(u"Aktif Default saat Import CSV"_s, actSwitch, f.body), 2, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<TaxConfigListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = targetCorpId, branchId = targetBranchId, codeE, nameE, typeC, rateS, dedSwitch,
             actSwitch, mode = mode_]() {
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
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
