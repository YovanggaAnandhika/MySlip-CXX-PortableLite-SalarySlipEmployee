#include "views/components/auth/AccountPages.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/common/LookupRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::auth {

namespace {
struct SessionPageBundle {
    modules::PagedResult<modules::auth::SessionRecord> paged;
    QHash<QString, QString> corpNames;
    QHash<QString, QString> branchNames;
    QHash<QString, modules::common::AccountSummary> accSummaries;
};
} // namespace

SessionListPage::SessionListPage(const QString& corpId, const QString& branchId, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* headerBar = new QWidget(this);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* bar = new QHBoxLayout(headerBar);
    bar->setContentsMargins(20, 12, 20, 12);
    bar->addWidget(createPanelTitleBlock(u"Sesi Login Aktif"_s,
                                         u"Monitoring perangkat dan sesi aktif pengguna"_s, headerBar),
                   1);
    auto* refBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang"_s, headerBar);
    connect(refBtn, &QPushButton::clicked, this, &SessionListPage::refresh);
    bar->addWidget(refBtn);
    root->addWidget(headerBar);

    table_ = createCleanTable(
        {u"Username"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama"_s, u"Terminal"_s, u"Device"_s, u"Kedaluwarsa"_s}, 5,
        this);
    pagination_ = new PaginationBar(this);
    connect(pagination_, &PaginationBar::pageChanged, this, [this](int, int) { refresh(); });
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int r, int) { openSessionDetail(r); });
    attachTableContextMenu(table_,
                           {.onRefresh = [this]() { refresh(); },
                            .detailLabel = u"Lihat Detail Sesi"_s,
                            .onDetail = [this](int r) { openSessionDetail(r); }});
    root->addWidget(table_, 1);
    root->addWidget(pagination_);
    refresh();
}

void SessionListPage::openSessionDetail(int row) {
    if (row < 0 || row >= sessions_.size()) return;
    const auto& s = sessions_[row];
    const QString corpName = table_->item(row, 1) ? table_->item(row, 1)->text() : QString();
    const QString branchName = table_->item(row, 2) ? table_->item(row, 2)->text() : QString();
    const QString username = table_->item(row, 0) ? table_->item(row, 0)->text() : s.username;
    const QString fullName = table_->item(row, 3) ? table_->item(row, 3)->text() : s.fullName;

    const QString key = u"session:detail:%1"_s.arg(s.id);
    const QList<QPair<QString, QString>> fields = {
        {u"ID Sesi"_s, s.id},
        {u"Username"_s, username},
        {u"Nama Lengkap"_s, fullName},
        {u"Perusahaan"_s, corpName},
        {u"Cabang"_s, branchName},
        {u"Terminal ID"_s, s.terminalId},
        {u"Perangkat"_s, s.deviceLabel},
        {u"Status"_s, u"AKTIF"_s},
        {u"Kedaluwarsa"_s, s.expiresAt},
    };
    auto* tab = createRecordDetailTab(u"Detail Sesi Login — %1"_s.arg(username),
                                      u"%1 · %2"_s.arg(fullName, s.deviceLabel), fields, this);
    emit openFormTabRequested(key, u"Sesi: %1"_s.arg(username), tab);
}

void SessionListPage::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
    refresh();
}

void SessionListPage::refresh() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> SessionPageBundle {
            SessionPageBundle b;
            b.paged = modules::auth::AuthRepository().listActiveSessionsPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds, accIds;
            for (const auto& s : b.paged.items) {
                corpIds.append(s.corporationId);
                branchIds.append(s.branchId);
                accIds.append(s.accountId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            b.accSummaries = lookup.resolveAccountSummaries(accIds);
            return b;
        },
        [this](const SessionPageBundle& b) {
            sessions_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& s : sessions_) {
                const auto acc = b.accSummaries.value(s.accountId);
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(acc.username));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(s.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(s.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(acc.fullName));
                table_->setItem(r, 4, new QTableWidgetItem(s.terminalId));
                table_->setItem(r, 5, new QTableWidgetItem(s.deviceLabel));
                table_->setItem(r, 6, new QTableWidgetItem(s.expiresAt));
            }
            fitTableColumnsToContent(table_);
        });
}

} // namespace salaryreport::views::auth
