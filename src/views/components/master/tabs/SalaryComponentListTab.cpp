#include "views/components/master/tabs/SalaryComponentListTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/common/LookupRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::master {

SalaryComponentListTab::SalaryComponentListTab(const QString& corpId, const QString& branchId, ThemeMode mode,
                                               QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"Kode"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Komponen"_s, u"Kategori"_s, u"Kena Pajak?"_s, u"Urutan"_s},
        3,
        [this]() { refreshData(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Komponen"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::master::MasterConfigRepository().deleteSalaryComponent(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString SalaryComponentListTab::addTooltip() const {
    return u"Tambah Komponen Gaji"_s;
}

void SalaryComponentListTab::onAddRequested() {
    openForm(nullptr);
}

void SalaryComponentListTab::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
}

void SalaryComponentListTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct CompPageBundle {
        modules::PagedResult<modules::master::SalaryComponentRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> CompPageBundle {
            CompPageBundle b;
            b.paged = modules::master::MasterConfigRepository().listSalaryComponentsPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& c : b.paged.items) {
                corpIds.append(c.corporationId);
                branchIds.append(c.branchId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            return b;
        },
        [this](const CompPageBundle& b) {
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& c : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(c.code));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(c.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(c.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(c.name));
                table_->setItem(r, 4, new QTableWidgetItem(c.category));
                table_->setItem(r, 5, new QTableWidgetItem(c.isTaxable ? u"Ya"_s : u"Tidak"_s));
                table_->setItem(r, 6, new QTableWidgetItem(QString::number(c.sortOrder)));
            }
            fitTableColumnsToContent(table_);
        });
}

void SalaryComponentListTab::openForm(const modules::master::SalaryComponentRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString key = isEdit ? u"comp:edit:%1"_s.arg(existing->id) : u"comp:new"_s;
    const QString title = isEdit ? u"Edit Komponen: %1"_s.arg(existing->code) : u"Tambah Komponen Gaji"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Komponen pendapatan & potongan gaji"_s, u"SIMPAN KOMPONEN"_s);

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
    f.grid->addWidget(makeToggleBlock(u"Kena Pajak PPh 21"_s, taxSwitch, f.body), 2, 0);

    const QString id = isEdit ? existing->id : QString();
    QPointer<SalaryComponentListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = targetCorpId, branchId = targetBranchId, codeE, nameE, catC, sortS, taxSwitch,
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
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
