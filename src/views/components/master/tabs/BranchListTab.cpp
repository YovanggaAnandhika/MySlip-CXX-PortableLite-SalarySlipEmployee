#include "views/components/master/tabs/BranchListTab.h"

#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QGridLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::master {

BranchListTab::BranchListTab(const QString& corpId, ThemeMode mode, QWidget* parent)
    : ISubTabPage(parent), corpId_(corpId), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"Kode"_s, u"Perusahaan"_s, u"Nama Cabang"_s, u"Pusat?"_s, u"Email"_s, u"Telepon"_s}, 2,
        [this]() { refreshData(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Cabang"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::organization::OrganizationRepository().deleteBranch(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString BranchListTab::addTooltip() const {
    return u"Tambah Cabang Baru"_s;
}

void BranchListTab::onAddRequested() {
    openForm(nullptr);
}

void BranchListTab::setTenantContext(const QString& corpId, const QString&) {
    corpId_ = corpId;
}

void BranchListTab::refreshData() {
    items_ = modules::organization::OrganizationRepository().listBranches(corpId_);
    table_->setRowCount(0);
    const auto range = computePageRange(pagination_, items_.size());
    for (int i = range.offset; i < range.end; ++i) {
        const auto& b = items_[i];
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(b.code));
        table_->setItem(r, 1, new QTableWidgetItem(b.corporationName));
        table_->setItem(r, 2, new QTableWidgetItem(b.name));
        table_->setItem(r, 3, new QTableWidgetItem(b.isHeadOffice ? u"Ya"_s : u"Tidak"_s));
        table_->setItem(r, 4, new QTableWidgetItem(b.email));
        table_->setItem(r, 5, new QTableWidgetItem(b.phone));
    }
    fitTableColumnsToContent(table_);
}

void BranchListTab::openForm(const modules::organization::BranchRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString dummyBranch;
    if (!isEdit && !ensureTenantForAction(corpId_, QString(), targetCorpId, dummyBranch, mode_, this, false)) return;

    const QString key = isEdit ? u"branch:edit:%1"_s.arg(existing->id) : u"branch:new"_s;
    const QString title = isEdit ? u"Edit Cabang: %1"_s.arg(existing->code) : u"Tambah Cabang"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Data kantor cabang"_s, u"SIMPAN CABANG"_s);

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
    f.grid->addWidget(makeToggleBlock(u"Kantor Pusat"_s, hoSwitch, f.body), 2, 1);

    const QString id = isEdit ? existing->id : QString();
    QPointer<BranchListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, corpId = targetCorpId, codeE, nameE, emailE, phoneE, addrE, hoSwitch, mode = mode_]() {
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
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
