#include "views/components/master/tabs/CorporationListTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/PaginationBar.h"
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

CorporationListTab::CorporationListTab(ThemeMode mode, QWidget* parent) : ISubTabPage(parent), mode_(mode) {
    table_ = createSubTabTable(
        this, {u"Kode"_s, u"Nama Perusahaan"_s, u"NPWP"_s, u"Email"_s, u"Telepon"_s}, 1,
        [this]() { refreshData(); }, [this]() { openForm(nullptr); },
        [this](int r) {
            if (r >= 0 && r < items_.size()) openForm(&items_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < items_.size() &&
                FramelessModalDialog::confirm(u"Hapus Perusahaan"_s, u"Hapus %1?"_s.arg(items_[r].name), mode_, this,
                                              true)) {
                modules::organization::OrganizationRepository().deleteCorporation(items_[r].id);
                refreshData();
            }
        },
        &pagination_);
}

QString CorporationListTab::addTooltip() const {
    return u"Tambah Perusahaan Baru"_s;
}

void CorporationListTab::onAddRequested() {
    openForm(nullptr);
}

void CorporationListTab::refreshData() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [limit, offset]() { return modules::organization::OrganizationRepository().listCorporationsPaged(limit, offset); },
        [this](const modules::PagedResult<modules::organization::CorporationRecord>& paged) {
            items_ = paged.items;
            if (pagination_) pagination_->setTotalItems(paged.totalCount);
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
        });
}

void CorporationListTab::openForm(const modules::organization::CorporationRecord* existing) {
    const bool isEdit = (existing != nullptr);
    const QString key = isEdit ? u"corp:edit:%1"_s.arg(existing->id) : u"corp:new"_s;
    const QString title = isEdit ? u"Edit Perusahaan: %1"_s.arg(existing->code) : u"Tambah Perusahaan"_s;
    auto* host = new QWidget();
    auto f = createFormTabScaffold(host, title, u"Data entitas perusahaan"_s, u"SIMPAN PERUSAHAAN"_s);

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
    QPointer<CorporationListTab> self(this);
    connect(f.submitButton, &QPushButton::clicked, host,
            [self, host, id, key, codeE, nameE, npwpE, emailE, phoneE, addrE, mode = mode_]() {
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
                    self->refreshData();
                    emit self->closeFormTabRequested(key);
                }
            });
    emit openFormTabRequested(key, title, host);
}

} // namespace salaryreport::views::master
