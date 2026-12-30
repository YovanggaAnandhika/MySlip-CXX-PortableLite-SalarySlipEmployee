#include "views/components/salary/detail/SalaryBatchDetailTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "database/DatabaseManager.h"
#include "modules/auth/AuthRepository.h"
#include "modules/auth/AuthService.h"
#include "modules/common/LookupRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/smtp/SmtpConfigRepository.h"
#include "modules/smtp/SmtpService.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/dialogs/salary/SendEmailConfirmDialog.h"

#include <QComboBox>
#include <QDate>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cmath>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views {

SalaryBatchDetailTab::SalaryBatchDetailTab(const QString& batchId, const QString& corpName, const QString& branchName,
                                           ThemeMode mode, QWidget* parent)
    : QWidget(parent), batchId_(batchId), corpName_(corpName), branchName_(branchName), mode_(mode) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* headerBar = new QWidget(this);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* bar = new QHBoxLayout(headerBar);
    bar->setContentsMargins(20, 12, 20, 12);
    bar->setSpacing(8);

    auto* titleBox = new QWidget(headerBar);
    auto* tCol = new QVBoxLayout(titleBox);
    tCol->setContentsMargins(0, 0, 0, 0);
    tCol->setSpacing(2);
    headerLbl_ = new QLabel(u"Detail Gaji Karyawan"_s, titleBox);
    headerLbl_->setStyleSheet(u"font-size: 16px; font-weight: 700;"_s);
    auto* subLbl =
        new QLabel(u"Rincian slip gaji karyawan, unduh PDF & kirim email"_s,
                   titleBox);
    subLbl->setObjectName(u"MutedLbl"_s);
    tCol->addWidget(headerLbl_);
    tCol->addWidget(subLbl);

    auto* previewBlankBtn = createIconActionBtn(MenuIconKind::Preview, u"Preview Contoh PDF Kosong"_s, headerBar);
    auto* blankBtn = createIconActionBtn(MenuIconKind::DownloadPdf, u"Unduh Contoh PDF Kosong"_s, headerBar);
    auto* addManualBtn = createIconActionBtn(MenuIconKind::Add, u"Tambah Slip Karyawan Manual"_s, headerBar, true);
    auto* delBtn = createIconActionBtn(MenuIconKind::Delete, u"Hapus Slip Terpilih"_s, headerBar, false, true);
    auto* refreshBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang"_s, headerBar);

    connect(previewBlankBtn, &QPushButton::clicked, this, &SalaryBatchDetailTab::openBlankSlipPreviewRequested);
    connect(blankBtn, &QPushButton::clicked, this, [this]() {
        QString p = QFileDialog::getSaveFileName(this, u"Simpan Contoh PDF Kosong"_s,
                                                 defaultSaveFilePath(u"Contoh_Slip_Gaji_Kosong.pdf"_s),
                                                 u"PDF (*.pdf)"_s);
        if (p.isEmpty()) return;
        if (!p.endsWith(u".pdf"_s, Qt::CaseInsensitive)) p += u".pdf"_s;
        QString err;
        if (!modules::salary::PdfSlipGenerator::generateBlankTemplatePdf(p, corpName_, branchName_, &err)) {
            FramelessModalDialog::notice(u"Gagal Membuat PDF"_s, err, mode_, this);
            return;
        }
        FramelessModalDialog::notice(u"Berhasil"_s, u"Contoh PDF kosong disimpan:\n%1"_s.arg(p), mode_, this);
    });
    connect(refreshBtn, &QPushButton::clicked, this, &SalaryBatchDetailTab::refresh);
    connect(addManualBtn, &QPushButton::clicked, this, [this]() { openManualSlipFormTab(); });

    auto deleteSingleItem = [this](const QString& itemId, const QString& slipLabel) {
        if (!FramelessModalDialog::confirm(u"Hapus Slip Gaji"_s,
                                          u"Hapus slip gaji %1 dari batch ini?"_s.arg(slipLabel), mode_, this, true)) {
            return;
        }
        auto& db = database::DatabaseManager::instance();
        db.transaction([&]() -> database::DbResult {
            auto r = db.execPrepared(u"DELETE FROM invoices_salaries_items WHERE id=?;"_s, {itemId});
            if (!r.ok) return r;
            return db.execPrepared(
                u"UPDATE invoices_salaries SET "
                "total_employees=(SELECT count(*) FROM invoices_salaries_items WHERE invoice_salary_id=?), "
                "total_gross=COALESCE((SELECT sum(gross_total) FROM invoices_salaries_items WHERE invoice_salary_id=?),0), "
                "total_deductions=COALESCE((SELECT sum(deduction_total) FROM invoices_salaries_items WHERE invoice_salary_id=?),0), "
                "total_tax=COALESCE((SELECT sum(tax_total) FROM invoices_salaries_items WHERE invoice_salary_id=?),0), "
                "total_ppn=COALESCE((SELECT sum(ppn_total) FROM invoices_salaries_items WHERE invoice_salary_id=?),0), "
                "total_take_home=COALESCE((SELECT sum(take_home_pay) FROM invoices_salaries_items WHERE invoice_salary_id=?),0), "
                "updated_at=datetime('now') WHERE id=?;"_s,
                {batchId_, batchId_, batchId_, batchId_, batchId_, batchId_, batchId_});
        });
        refresh();
    };
    connect(delBtn, &QPushButton::clicked, this, [this, deleteSingleItem]() {
        const int r = table_->currentRow();
        if (r < 0 || r >= items_.size()) return;
        const auto& it = items_[r];
        deleteSingleItem(it.id, u"%1 - %2"_s.arg(it.employeeCode, it.employeeName));
    });

    previewBlankBtn->setVisible(modules::auth::AuthService::hasAnyPermission(
        {u"salary.pdf.preview"_s, u"salary.pdf.download"_s, u"salary.view"_s}));
    blankBtn->setVisible(modules::auth::AuthService::hasPermission(u"salary.pdf.download"_s));
    addManualBtn->setVisible(modules::auth::AuthService::hasPermission(u"salary.import"_s));
    delBtn->setVisible(modules::auth::AuthService::hasPermission(u"salary.delete"_s));

    bar->addWidget(titleBox, 1);
    bar->addWidget(previewBlankBtn);
    bar->addWidget(blankBtn);
    bar->addWidget(addManualBtn);
    bar->addWidget(delBtn);
    bar->addWidget(refreshBtn);
    root->addWidget(headerBar);

    pagination_ = new PaginationBar(this);
    connect(pagination_, &PaginationBar::pageChanged, this, [this](int, int) { refresh(); });

    table_ = createCleanTable({u"ID"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Karyawan"_s, u"Divisi"_s, u"Email"_s,
                               u"Tgl Lahir"_s, u"Bruto"_s, u"Potongan/Pajak"_s, u"Take Home"_s, u"Status Email"_s,
                               u"Aksi"_s},
                              3, this);
    root->addWidget(createTableSearchBar(table_, this, pagination_, [this]() { refresh(); }));
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row < 0 || row >= items_.size()) return;
        const auto& it = items_[row];
        emit openSlipDetailRequested(it.id, u"%1 - %2"_s.arg(it.employeeCode, it.employeeName));
    });
    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table_, &QWidget::customContextMenuRequested, this, [this, deleteSingleItem](const QPoint& pos) {
        const QModelIndex idx = table_->indexAt(pos);
        if (!idx.isValid()) return;
        table_->selectRow(idx.row());
        const int dataRow = idx.row();
        if (dataRow < 0 || dataRow >= items_.size()) return;
        const auto& it = items_[dataRow];
        const QString itemId = it.id;
        const QString slipLabel = u"%1 - %2"_s.arg(it.employeeCode, it.employeeName);
        const QColor fg = QGuiApplication::palette().color(QPalette::Text);
        const QColor dangerCol(u"#EF4444"_s);

        QMenu menu(table_);
        if (modules::auth::AuthService::hasPermission(u"salary.import"_s)) {
            auto* addAct = menu.addAction(makeMenuIcon(MenuIconKind::Add, fg), u"Tambah Slip Karyawan Manual"_s);
            connect(addAct, &QAction::triggered, this, [this]() { openManualSlipFormTab(); });
            auto* editAct = menu.addAction(makeMenuIcon(MenuIconKind::Edit, fg), u"Ubah / Edit Slip Karyawan"_s);
            connect(editAct, &QAction::triggered, this, [this, itemId]() { openManualSlipFormTab(itemId); });
            menu.addSeparator();
        }
        if (modules::auth::AuthService::hasAnyPermission({u"salary.pdf.preview"_s, u"salary.view"_s})) {
            auto* detailAct =
                menu.addAction(makeMenuIcon(MenuIconKind::Preview, fg), u"Lihat Detail & Preview Slip Gaji"_s);
            connect(detailAct, &QAction::triggered, this,
                    [this, itemId, slipLabel]() { emit openSlipDetailRequested(itemId, slipLabel); });
        }
        const bool canPdf = modules::auth::AuthService::hasPermission(u"salary.pdf.download"_s);
        const bool canEmail = modules::auth::AuthService::hasPermission(u"salary.email.send"_s);
        if (canPdf || canEmail) {
            menu.addSeparator();
            if (canPdf) {
                auto* pdfAct = menu.addAction(makeMenuIcon(MenuIconKind::DownloadPdf, fg), u"Unduh Slip PDF"_s);
                connect(pdfAct, &QAction::triggered, this, [this, itemId]() { onDownloadPdfForItem(itemId); });
            }
            if (canEmail) {
                auto* sendAct = menu.addAction(makeMenuIcon(MenuIconKind::SendEmail, fg), u"Kirim ke Email Karyawan"_s);
                connect(sendAct, &QAction::triggered, this, [this, itemId]() { onSendEmailForItem(itemId); });
            }
        }
        const bool canDel = modules::auth::AuthService::hasPermission(u"salary.delete"_s);
        const bool canDelAll = modules::auth::AuthService::hasPermission(u"salary.delete_all"_s);
        if (canDel || canDelAll) {
            menu.addSeparator();
            if (canDel) {
                auto* delAct = menu.addAction(makeMenuIcon(MenuIconKind::Delete, dangerCol), u"Hapus Slip"_s);
                connect(delAct, &QAction::triggered, this,
                        [deleteSingleItem, itemId, slipLabel]() { deleteSingleItem(itemId, slipLabel); });
            }
            if (canDelAll && !items_.isEmpty()) {
                auto* delAllAct =
                    menu.addAction(makeMenuIcon(MenuIconKind::Delete, dangerCol), u"Hapus Semua Slip"_s);
                connect(delAllAct, &QAction::triggered, this, [this]() {
                    if (!FramelessModalDialog::confirm(
                            u"Hapus Semua Slip"_s,
                            u"Seluruh slip gaji pada batch ini akan dihapus permanen. Lanjutkan?"_s, mode_, this,
                            true)) {
                        return;
                    }
                    auto& db = database::DatabaseManager::instance();
                    db.transaction([&]() -> database::DbResult {
                        auto r = db.execPrepared(u"DELETE FROM invoices_salaries_items WHERE invoice_salary_id=?;"_s,
                                                 {batchId_});
                        if (!r.ok) return r;
                        return db.execPrepared(
                            u"UPDATE invoices_salaries SET total_employees=0, total_gross=0, total_ppn=0, "
                            "total_take_home=0, updated_at=datetime('now') WHERE id=?;"_s,
                            {batchId_});
                    });
                    refresh();
                });
            }
        }
        menu.addSeparator();
        auto* refAct = menu.addAction(makeMenuIcon(MenuIconKind::Refresh, fg), u"Muat Ulang"_s);
        connect(refAct, &QAction::triggered, this, &SalaryBatchDetailTab::refresh);
        menu.exec(table_->viewport()->mapToGlobal(pos));
    });
    root->addWidget(table_, 1);
    root->addWidget(pagination_);

    refresh();
}

void SalaryBatchDetailTab::refresh() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct DetailPageBundle {
        bool found{false};
        modules::salary::InvoiceSalaryRecord batch;
        modules::PagedResult<modules::salary::InvoiceSalaryItemRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [batchId = batchId_, limit, offset]() -> DetailPageBundle {
            DetailPageBundle b;
            modules::salary::SalaryRepository repo;
            b.found = repo.getBatchById(batchId, b.batch);
            if (!b.found) return b;
            b.paged = repo.listBatchItemsPaged(batchId, limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& it : b.paged.items) {
                corpIds.append(it.corporationId);
                branchIds.append(it.branchId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            return b;
        },
        [this](const DetailPageBundle& b) {
            if (!b.found) return;
            batch_ = b.batch;
            items_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            headerLbl_->setText(
                u"%1 — %2 (%3 karyawan)"_s.arg(batch_.batchNumber, batch_.periodLabel).arg(batch_.totalEmployees));

            table_->setRowCount(0);
            for (const auto& it : items_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(it.employeeCode));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(it.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(it.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(it.employeeName));
                table_->setItem(r, 4, new QTableWidgetItem(it.divisionName));
                table_->setItem(r, 5, new QTableWidgetItem(it.employeeEmail));
                table_->setItem(r, 6, new QTableWidgetItem(it.birthDate));
                table_->setItem(r, 7, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(it.grossTotal)));
                table_->setItem(r, 8, new QTableWidgetItem(
                                          modules::salary::PdfSlipGenerator::formatCurrencyId(it.deductionTotal + it.taxTotal)));
                table_->setItem(r, 9, new QTableWidgetItem(modules::salary::PdfSlipGenerator::formatCurrencyId(it.takeHomePay)));
                table_->setItem(r, 10, new QTableWidgetItem(it.emailStatus));

                auto* actWidget = new QWidget(table_);
                auto* actLayout = new QHBoxLayout(actWidget);
                actLayout->setContentsMargins(6, 4, 6, 4);
                actLayout->setSpacing(6);

                auto* prevBtn = createIconActionBtn(MenuIconKind::Preview, u"Detail & Preview Slip"_s, actWidget);
                auto* pdfBtn = createIconActionBtn(MenuIconKind::DownloadPdf, u"Unduh Slip PDF"_s, actWidget);
                auto* sendBtn = createIconActionBtn(MenuIconKind::SendEmail, u"Kirim Slip via Email"_s, actWidget, true);

                const QString itemId = it.id;
                const QString slipLabel = u"%1 - %2"_s.arg(it.employeeCode, it.employeeName);
                connect(prevBtn, &QPushButton::clicked, this,
                        [this, itemId, slipLabel]() { emit openSlipDetailRequested(itemId, slipLabel); });
                connect(pdfBtn, &QPushButton::clicked, this, [this, itemId]() { onDownloadPdfForItem(itemId); });
                connect(sendBtn, &QPushButton::clicked, this, [this, itemId]() { onSendEmailForItem(itemId); });

                prevBtn->setVisible(modules::auth::AuthService::hasAnyPermission(
                    {u"salary.pdf.preview"_s, u"salary.view"_s}));
                pdfBtn->setVisible(modules::auth::AuthService::hasPermission(u"salary.pdf.download"_s));
                sendBtn->setVisible(modules::auth::AuthService::hasPermission(u"salary.email.send"_s));

                actLayout->addWidget(prevBtn);
                actLayout->addWidget(pdfBtn);
                actLayout->addWidget(sendBtn);
                table_->setCellWidget(r, 11, actWidget);
            }
            fitTableColumnsToContent(table_);
        });
}

void SalaryBatchDetailTab::renderCurrentPage() {
    refresh();
}

void SalaryBatchDetailTab::onDownloadPdfForItem(const QString& itemId) {
    modules::salary::SalaryRepository repo;
    modules::salary::InvoiceSalaryItemRecord fullItem;
    if (!repo.getItemWithChildren(itemId, fullItem)) return;

    const QString defaultName = modules::salary::PdfSlipGenerator::defaultSlipFilename(batch_, fullItem);
    QString outPath = QFileDialog::getSaveFileName(this, u"Simpan Slip Gaji PDF"_s, defaultSaveFilePath(defaultName),
                                                   u"PDF (*.pdf)"_s);
    if (outPath.isEmpty()) return;
    if (!outPath.endsWith(u".pdf"_s, Qt::CaseInsensitive)) outPath += u".pdf"_s;

    QString err;
    if (!modules::salary::PdfSlipGenerator::generateEncryptedSlipPdf(batch_, fullItem, corpName_, branchName_, outPath,
                                                                     &err)) {
        FramelessModalDialog::notice(u"Gagal Membuat PDF"_s, err, mode_, this);
        return;
    }
    repo.markPdfDownloaded(itemId);
    FramelessModalDialog::notice(
        u"PDF Berhasil Dibuat"_s,
        u"Slip gaji tersimpan di:\n%1\n\nPassword PDF menggunakan tanggal lahir (DDMMYYYY)."_s.arg(outPath), mode_,
        this);
}

void SalaryBatchDetailTab::onSendEmailForItem(const QString& itemId) {
    modules::salary::SalaryRepository repo;
    modules::salary::InvoiceSalaryItemRecord fullItem;
    if (!repo.getItemWithChildren(itemId, fullItem)) return;

    const auto smtpProfiles = modules::smtp::SmtpConfigRepository().listConfigs(batch_.corporationId, batch_.branchId);
    if (smtpProfiles.isEmpty()) {
        FramelessModalDialog::notice(
            u"SMTP Belum Dikonfigurasi"_s,
            u"Silakan tambahkan profil SMTP di menu Konfigurasi SMTP terlebih dahulu."_s, mode_, this);
        return;
    }

    SendEmailConfirmDialog dlg(batch_, fullItem, smtpProfiles, mode_, this);
    if (dlg.exec() != QDialog::Accepted) return;

    const QString targetEmail = dlg.targetEmail();
    const auto smtpCfg = dlg.selectedSmtpConfig();
    if (targetEmail.isEmpty()) {
        FramelessModalDialog::notice(u"Email Kosong"_s, u"Alamat email tujuan tidak boleh kosong."_s, mode_, this);
        return;
    }
    if (targetEmail != fullItem.employeeEmail) {
        repo.updateItemEmailAddress(itemId, targetEmail);
    }

    const QString tempPdfPath = QDir::tempPath() + u"/slip_%1.pdf"_s.arg(fullItem.id);
    QString pdfErr;
    if (!modules::salary::PdfSlipGenerator::generateEncryptedSlipPdf(batch_, fullItem, corpName_, branchName_,
                                                                     tempPdfPath, &pdfErr)) {
        FramelessModalDialog::notice(u"Gagal Membuat PDF"_s, pdfErr, mode_, this);
        return;
    }

    QString effCorpName = corpName_;
    QString effBranchName = branchName_;
    {
        modules::common::LookupRepository lookup;
        if (effCorpName.trimmed().isEmpty() || effCorpName.compare(u"Semua Perusahaan"_s, Qt::CaseInsensitive) == 0) {
            const QString r = lookup.resolveCorporationNames({batch_.corporationId}).value(batch_.corporationId);
            if (!r.isEmpty()) effCorpName = r;
        }
        if (effBranchName.trimmed().isEmpty() || effBranchName.compare(u"Semua Cabang"_s, Qt::CaseInsensitive) == 0) {
            const QString r = lookup.resolveBranchNames({batch_.branchId}).value(batch_.branchId);
            if (!r.isEmpty()) effBranchName = r;
        }
    }

    const QString attachName = modules::salary::PdfSlipGenerator::defaultSlipFilename(batch_, fullItem);
    const QHash<QString, QString> tplVars{
        {u"nama_karyawan"_s, fullItem.employeeName},
        {u"kode_karyawan"_s, fullItem.employeeCode},
        {u"email_karyawan"_s, targetEmail},
        {u"divisi"_s, fullItem.divisionName.isEmpty() ? u"-"_s : fullItem.divisionName},
        {u"periode"_s, batch_.periodLabel},
        {u"no_batch"_s, batch_.batchNumber},
        {u"perusahaan"_s, effCorpName},
        {u"cabang"_s, effBranchName},
        {u"take_home_pay"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(fullItem.takeHomePay)},
        {u"bruto"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(fullItem.grossTotal)},
        {u"potongan"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(fullItem.deductionTotal)},
        {u"pajak"_s, modules::salary::PdfSlipGenerator::formatCurrencyId(fullItem.taxTotal + fullItem.ppnTotal)},
        {u"tanggal_kirim"_s, QDate::currentDate().toString(u"dd-MM-yyyy"_s)}};
    const QString subject =
        !smtpCfg.emailSubjectTemplate.trimmed().isEmpty()
            ? modules::smtp::SmtpService::renderTemplate(smtpCfg.emailSubjectTemplate, tplVars)
            : u"Slip Gaji Periode %1 - %2"_s.arg(batch_.periodLabel, fullItem.employeeName);
    const QString body =
        !smtpCfg.emailBodyTemplate.trimmed().isEmpty()
            ? modules::smtp::SmtpService::renderTemplate(smtpCfg.emailBodyTemplate, tplVars)
            : u"Yth. %1,\n\nTerlampir adalah slip gaji Anda untuk periode %2.\n"
              "File PDF terproteksi password tanggal lahir Anda dengan format DDMMYYYY.\n\n"
              "Hormat kami,\nHRD %3"_s.arg(fullItem.employeeName, batch_.periodLabel, effCorpName);

    const QString toName = fullItem.employeeName;
    const QString batchId = batchId_;

    core::AsyncTaskRunner::run(
        this,
        [smtpCfg, targetEmail, toName, subject, body, tempPdfPath, attachName]() {
            const auto res = modules::smtp::SmtpService::sendSlipEmail(smtpCfg, targetEmail, toName, subject, body,
                                                                       tempPdfPath, attachName);
            QFile::remove(tempPdfPath);
            return res;
        },
        [this, itemId, batchId, targetEmail](const modules::smtp::EmailSendResult& res) {
            modules::salary::SalaryRepository r;
            if (res.ok) {
                r.updateItemEmailStatus(itemId, u"SENT"_s, {});
                r.refreshBatchStatus(batchId);
                refresh();
                FramelessModalDialog::notice(u"Email Terkirim"_s, u"Slip gaji berhasil dikirim ke %1."_s.arg(targetEmail),
                                             mode_, this);
            } else {
                r.updateItemEmailStatus(itemId, u"FAILED"_s, res.error);
                refresh();
                FramelessModalDialog::notice(u"Gagal Mengirim Email"_s, res.error, mode_, this);
            }
        });
}

void SalaryBatchDetailTab::openManualSlipFormTab(const QString& existingItemId) {
    struct SlipFormSeed {
        bool hasExisting{false};
        modules::salary::InvoiceSalaryItemRecord existing;
        QVector<modules::auth::AccountRecord> accounts;
        QHash<QString, QString> divisionNames;
        QVector<modules::master::SalaryComponentRecord> masterComponents;
        QVector<modules::master::TaxConfigRecord> masterTaxes;
    };

    const QString corpId = batch_.corporationId;
    const QString branchId = batch_.branchId;
    const QString batchId = batchId_;

    core::AsyncTaskRunner::run(
        this,
        [existingItemId, corpId, branchId]() -> SlipFormSeed {
            SlipFormSeed out;
            if (!existingItemId.isEmpty()) {
                out.hasExisting =
                    modules::salary::SalaryRepository().getItemWithChildren(existingItemId, out.existing);
            }
            out.accounts = modules::auth::AuthRepository().listAccounts(corpId, branchId);
            QStringList divIds;
            for (const auto& acc : out.accounts) {
                if (!acc.divisionId.isEmpty()) divIds.append(acc.divisionId);
            }
            out.divisionNames = modules::common::LookupRepository().resolveDivisionNames(divIds);
            modules::master::MasterConfigRepository masterRepo;
            out.masterComponents = masterRepo.listSalaryComponents(corpId, branchId);
            out.masterTaxes = masterRepo.listTaxConfigs(corpId, branchId);
            return out;
        },
        [this, existingItemId, batchId](const SlipFormSeed& seed) {
            if (!existingItemId.isEmpty() && !seed.hasExisting) {
                FramelessModalDialog::notice(u"Tidak Ditemukan"_s, u"Data slip karyawan tidak ditemukan."_s, mode_,
                                             this);
                return;
            }

            const bool isEdit = seed.hasExisting;
            const auto& ex = seed.existing;
            const QString tabKey =
                isEdit ? u"form:salary_item:%1"_s.arg(ex.id) : u"form:salary_item:new:%1"_s.arg(batchId);
            const QString title = isEdit ? u"Edit Slip: %1"_s.arg(ex.employeeName) : u"Tambah Slip Karyawan Manual"_s;
            const QString subtitle = u"Batch %1 — %2"_s.arg(batch_.batchNumber, batch_.periodLabel);

            auto* host = new QWidget(this);
            auto ui = createFormTabScaffold(host, title, subtitle, isEdit ? u"Simpan Perubahan"_s : u"Simpan Slip"_s);

            auto* empSuggest = new RelationSuggestInput(u"Cari karyawan dari akun (opsional)"_s, host);
            QVector<SuggestOption> empOpts;
            empOpts.reserve(seed.accounts.size());
            QHash<QString, modules::auth::AccountRecord> accMap;
            for (const auto& acc : seed.accounts) {
                accMap.insert(acc.id, acc);
                const QString lbl =
                    acc.employeeCode.isEmpty() ? acc.fullName : u"%1 — %2"_s.arg(acc.employeeCode, acc.fullName);
                empOpts.append({acc.id, lbl, acc.id});
            }
            empSuggest->setOptions(empOpts);
            if (isEdit && !ex.accountId.isEmpty()) {
                empSuggest->setSelectedId(ex.accountId);
            }

            auto* codeEdit = new QLineEdit(host);
            codeEdit->setPlaceholderText(u"Kode / NIK karyawan"_s);
            codeEdit->setText(ex.employeeCode);

            auto* nameEdit = new QLineEdit(host);
            nameEdit->setPlaceholderText(u"Nama lengkap karyawan"_s);
            nameEdit->setText(ex.employeeName);

            auto* emailEdit = new QLineEdit(host);
            emailEdit->setPlaceholderText(u"Alamat email (opsional)"_s);
            emailEdit->setText(ex.employeeEmail);

            auto* birthEdit = new QLineEdit(host);
            birthEdit->setPlaceholderText(u"YYYY-MM-DD (opsional)"_s);
            birthEdit->setText(ex.birthDate);

            auto* divEdit = new QLineEdit(host);
            divEdit->setPlaceholderText(u"Divisi (opsional)"_s);
            divEdit->setText(ex.divisionName);

            auto* attSpin = new QDoubleSpinBox(host);
            attSpin->setRange(0.0, 31.0);
            attSpin->setDecimals(1);
            attSpin->setValue(isEdit ? ex.attendanceDays : 22.0);

            auto* selectedAccountId = new QString(ex.accountId);
            connect(host, &QObject::destroyed, host, [selectedAccountId]() { delete selectedAccountId; });
            connect(empSuggest, &RelationSuggestInput::selectionChanged, host,
                    [selectedAccountId, accMap, divNames = seed.divisionNames, codeEdit, nameEdit, emailEdit,
                     birthEdit, divEdit](const QString& id, const QString&) {
                        *selectedAccountId = id;
                        if (!accMap.contains(id)) return;
                        const auto& acc = accMap.value(id);
                        if (!acc.employeeCode.isEmpty()) codeEdit->setText(acc.employeeCode);
                        if (!acc.fullName.isEmpty()) nameEdit->setText(acc.fullName);
                        if (!acc.email.isEmpty()) emailEdit->setText(acc.email);
                        if (!acc.birthDate.isEmpty()) birthEdit->setText(acc.birthDate);
                        const QString divName = divNames.value(acc.divisionId);
                        if (!divName.isEmpty()) divEdit->setText(divName);
                    });

            ui.grid->addWidget(makeFieldBlock(u"Pilih Akun Karyawan"_s, empSuggest, host), 0, 0, 1, 2);
            ui.grid->addWidget(makeFieldBlock(u"Kode / NIK Karyawan"_s, codeEdit, host, true), 1, 0);
            ui.grid->addWidget(makeFieldBlock(u"Nama Karyawan"_s, nameEdit, host, true), 1, 1);
            ui.grid->addWidget(makeFieldBlock(u"Email Karyawan"_s, emailEdit, host), 2, 0);
            ui.grid->addWidget(makeFieldBlock(u"Tanggal Lahir"_s, birthEdit, host), 2, 1);
            ui.grid->addWidget(makeFieldBlock(u"Divisi"_s, divEdit, host), 3, 0);
            ui.grid->addWidget(makeFieldBlock(u"Hari Hadir"_s, attSpin, host), 3, 1);

            struct CompRowUi {
                QWidget* rowWidget{nullptr};
                QLineEdit* codeEdit{nullptr};
                QLineEdit* nameEdit{nullptr};
                QComboBox* catCombo{nullptr};
                QLineEdit* amountEdit{nullptr};
                QString masterComponentId;
                QString sourceCol;
            };
            struct TaxRowUi {
                QWidget* rowWidget{nullptr};
                QLineEdit* codeEdit{nullptr};
                QLineEdit* nameEdit{nullptr};
                QLineEdit* amountEdit{nullptr};
                QString taxConfigId;
                double rate{0.0};
                QString sourceCol;
            };
            auto* compRows = new QVector<CompRowUi>();
            auto* taxRows = new QVector<TaxRowUi>();
            connect(host, &QObject::destroyed, host, [compRows, taxRows]() {
                delete compRows;
                delete taxRows;
            });

            // Dynamic Components Section
            auto* compHeaderRow = new QHBoxLayout();
            compHeaderRow->setContentsMargins(0, 10, 0, 4);
            auto* compTitle = new QLabel(u"Komponen Gaji (Pendapatan & Potongan)"_s, host);
            compTitle->setStyleSheet(u"font-size: 13px; font-weight: 700;"_s);
            auto* addCompBtn = createIconActionBtn(MenuIconKind::Add, u"Tambah Baris Komponen"_s, host);
            compHeaderRow->addWidget(compTitle, 1);
            compHeaderRow->addWidget(addCompBtn);
            ui.bodyLayout->addLayout(compHeaderRow);

            auto* compContainer = new QWidget(host);
            auto* compLayout = new QVBoxLayout(compContainer);
            compLayout->setContentsMargins(0, 0, 0, 0);
            compLayout->setSpacing(6);
            ui.bodyLayout->addWidget(compContainer);

            // Dynamic Taxes Section
            auto* taxHeaderRow = new QHBoxLayout();
            taxHeaderRow->setContentsMargins(0, 10, 0, 4);
            auto* taxTitle = new QLabel(u"Pajak & PPN"_s, host);
            taxTitle->setStyleSheet(u"font-size: 13px; font-weight: 700;"_s);
            auto* addTaxBtn = createIconActionBtn(MenuIconKind::Add, u"Tambah Baris Pajak"_s, host);
            taxHeaderRow->addWidget(taxTitle, 1);
            taxHeaderRow->addWidget(addTaxBtn);
            ui.bodyLayout->addLayout(taxHeaderRow);

            auto* taxContainer = new QWidget(host);
            auto* taxLayout = new QVBoxLayout(taxContainer);
            taxLayout->setContentsMargins(0, 0, 0, 0);
            taxLayout->setSpacing(6);
            ui.bodyLayout->addWidget(taxContainer);

            // Summary Section (Auto-calculated)
            auto* sumTitle = new QLabel(u"Ringkasan Slip (Otomatis)"_s, host);
            sumTitle->setStyleSheet(u"font-size: 13px; font-weight: 700; margin-top: 10px;"_s);
            ui.bodyLayout->addWidget(sumTitle);

            auto* sumGrid = new QGridLayout();
            sumGrid->setSpacing(10);
            auto* sumGrossEdit = new QLineEdit(host);
            auto* sumDedEdit = new QLineEdit(host);
            auto* sumTaxEdit = new QLineEdit(host);
            auto* sumThpEdit = new QLineEdit(host);
            for (auto* e : {sumGrossEdit, sumDedEdit, sumTaxEdit, sumThpEdit}) {
                e->setReadOnly(true);
            }
            sumGrid->addWidget(makeFieldBlock(u"Total Bruto (Rp)"_s, sumGrossEdit, host), 0, 0);
            sumGrid->addWidget(makeFieldBlock(u"Total Potongan (Rp)"_s, sumDedEdit, host), 0, 1);
            sumGrid->addWidget(makeFieldBlock(u"Total Pajak & PPN (Rp)"_s, sumTaxEdit, host), 1, 0);
            sumGrid->addWidget(makeFieldBlock(u"Take Home Pay (Rp)"_s, sumThpEdit, host), 1, 1);
            ui.bodyLayout->addLayout(sumGrid);

            auto recalcSummary = [compRows, taxRows, sumGrossEdit, sumDedEdit, sumTaxEdit, sumThpEdit]() {
                double gross = 0.0;
                double ded = 0.0;
                for (const auto& r : *compRows) {
                    const double amt = parseGroupedCurrency(r.amountEdit->text());
                    const QString cat = r.catCombo->currentData().toString();
                    if (cat == u"DEDUCTION"_s) {
                        ded += amt;
                    } else {
                        gross += amt;
                    }
                }
                double tax = 0.0;
                for (const auto& t : *taxRows) {
                    tax += parseGroupedCurrency(t.amountEdit->text());
                }
                const double thp = gross - ded - tax;
                sumGrossEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(gross))));
                sumDedEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(ded))));
                sumTaxEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(tax))));
                sumThpEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(thp))));
            };

            auto appendCompRow = [host, compContainer, compLayout, compRows, recalcSummary](
                                     const QString& masterId, const QString& code, const QString& name,
                                     const QString& category, double amount, const QString& sourceCol) {
                auto* rowW = new QWidget(compContainer);
                auto* h = new QHBoxLayout(rowW);
                h->setContentsMargins(0, 0, 0, 0);
                h->setSpacing(8);

                auto* cEdit = new QLineEdit(rowW);
                cEdit->setPlaceholderText(u"Kode"_s);
                cEdit->setText(code);
                cEdit->setFixedWidth(120);

                auto* nEdit = new QLineEdit(rowW);
                nEdit->setPlaceholderText(u"Nama komponen"_s);
                nEdit->setText(name);

                auto* catBox = new QComboBox(rowW);
                catBox->addItem(u"Pendapatan"_s, u"EARNING"_s);
                catBox->addItem(u"Potongan"_s, u"DEDUCTION"_s);
                catBox->setCurrentIndex(category.compare(u"DEDUCTION"_s, Qt::CaseInsensitive) == 0 ? 1 : 0);
                catBox->setFixedWidth(130);

                auto* amtEdit = new QLineEdit(rowW);
                attachCurrencyGrouping(amtEdit);
                amtEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(amount))));
                amtEdit->setFixedWidth(160);

                auto* rmBtn = createIconActionBtn(MenuIconKind::Delete, u"Hapus Baris"_s, rowW, false, true);

                h->addWidget(cEdit);
                h->addWidget(nEdit, 1);
                h->addWidget(catBox);
                h->addWidget(amtEdit);
                h->addWidget(rmBtn);
                compLayout->addWidget(rowW);

                compRows->append({rowW, cEdit, nEdit, catBox, amtEdit, masterId, sourceCol});

                connect(amtEdit, &QLineEdit::textChanged, host, recalcSummary);
                connect(catBox, &QComboBox::currentIndexChanged, host, recalcSummary);
                connect(rmBtn, &QPushButton::clicked, host, [rowW, compRows, compLayout, recalcSummary]() {
                    for (int i = 0; i < compRows->size(); ++i) {
                        if ((*compRows)[i].rowWidget == rowW) {
                            compRows->removeAt(i);
                            break;
                        }
                    }
                    compLayout->removeWidget(rowW);
                    rowW->deleteLater();
                    recalcSummary();
                });
            };

            auto appendTaxRow = [host, taxContainer, taxLayout, taxRows, recalcSummary](
                                    const QString& taxCfgId, const QString& code, const QString& name, double rate,
                                    double amount, const QString& sourceCol) {
                auto* rowW = new QWidget(taxContainer);
                auto* h = new QHBoxLayout(rowW);
                h->setContentsMargins(0, 0, 0, 0);
                h->setSpacing(8);

                auto* cEdit = new QLineEdit(rowW);
                cEdit->setPlaceholderText(u"Kode pajak"_s);
                cEdit->setText(code);
                cEdit->setFixedWidth(120);

                auto* nEdit = new QLineEdit(rowW);
                nEdit->setPlaceholderText(u"Nama pajak"_s);
                nEdit->setText(name);

                auto* amtEdit = new QLineEdit(rowW);
                attachCurrencyGrouping(amtEdit);
                amtEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(amount))));
                amtEdit->setFixedWidth(160);

                auto* rmBtn = createIconActionBtn(MenuIconKind::Delete, u"Hapus Baris"_s, rowW, false, true);

                h->addWidget(cEdit);
                h->addWidget(nEdit, 1);
                h->addWidget(amtEdit);
                h->addWidget(rmBtn);
                taxLayout->addWidget(rowW);

                taxRows->append({rowW, cEdit, nEdit, amtEdit, taxCfgId, rate, sourceCol});

                connect(amtEdit, &QLineEdit::textChanged, host, recalcSummary);
                connect(rmBtn, &QPushButton::clicked, host, [rowW, taxRows, taxLayout, recalcSummary]() {
                    for (int i = 0; i < taxRows->size(); ++i) {
                        if ((*taxRows)[i].rowWidget == rowW) {
                            taxRows->removeAt(i);
                            break;
                        }
                    }
                    taxLayout->removeWidget(rowW);
                    rowW->deleteLater();
                    recalcSummary();
                });
            };

            connect(addCompBtn, &QPushButton::clicked, host, [appendCompRow, compRows, recalcSummary]() {
                const QString code = u"COMP_%1"_s.arg(compRows->size() + 1);
                appendCompRow({}, code, {}, u"EARNING"_s, 0.0, u"INPUT_MANUAL"_s);
                recalcSummary();
            });
            connect(addTaxBtn, &QPushButton::clicked, host, [appendTaxRow, taxRows, recalcSummary]() {
                const QString code = u"TAX_%1"_s.arg(taxRows->size() + 1);
                appendTaxRow({}, code, {}, 0.0, 0.0, u"INPUT_MANUAL"_s);
                recalcSummary();
            });

            // Populate initial component rows: existing child items first, then active master components not yet present
            QSet<QString> seenCompCodes;
            for (const auto& c : ex.components) {
                if (c.category.compare(u"ATTENDANCE"_s, Qt::CaseInsensitive) == 0) continue;
                seenCompCodes.insert(c.componentCode.toUpper());
                appendCompRow(c.componentId, c.componentCode, c.componentName, c.category, c.amount,
                              c.sourceColumnName);
            }
            for (const auto& mc : seed.masterComponents) {
                if (!mc.isActive) continue;
                if (mc.category.compare(u"ATTENDANCE"_s, Qt::CaseInsensitive) == 0) continue;
                if (seenCompCodes.contains(mc.code.toUpper())) continue;
                seenCompCodes.insert(mc.code.toUpper());
                appendCompRow(mc.id, mc.code, mc.name, mc.category, 0.0, u"INPUT_MANUAL"_s);
            }
            if (compRows->isEmpty()) {
                appendCompRow({}, u"GP"_s, u"Gaji Pokok"_s, u"EARNING"_s, 0.0, u"INPUT_MANUAL"_s);
            }

            // Populate initial tax rows: existing child taxes first, then active master taxes not yet present
            QSet<QString> seenTaxCodes;
            for (const auto& t : ex.taxes) {
                seenTaxCodes.insert(t.taxCode.toUpper());
                appendTaxRow(t.taxConfigId, t.taxCode, t.taxName, t.taxRate, t.taxAmount, t.sourceColumnName);
            }
            for (const auto& mt : seed.masterTaxes) {
                if (!mt.isDefaultActive) continue;
                if (seenTaxCodes.contains(mt.code.toUpper())) continue;
                seenTaxCodes.insert(mt.code.toUpper());
                appendTaxRow(mt.id, mt.code, mt.name, mt.rate, 0.0, u"INPUT_MANUAL"_s);
            }

            recalcSummary();

            const modules::salary::InvoiceSalaryItemRecord baseItem = ex;
            connect(ui.submitButton, &QPushButton::clicked, host,
                    [this, host, tabKey, batchId, baseItem, selectedAccountId, codeEdit, nameEdit, emailEdit,
                     birthEdit, divEdit, attSpin, compRows, taxRows]() {
                        const QString code = codeEdit->text().trimmed();
                        const QString name = nameEdit->text().trimmed();
                        if (code.isEmpty() || name.isEmpty()) {
                            FramelessModalDialog::notice(u"Validasi"_s,
                                                         u"Kode karyawan dan nama karyawan wajib diisi."_s, mode_, host);
                            return;
                        }

                        modules::salary::InvoiceSalaryItemRecord rec = baseItem;
                        rec.accountId = *selectedAccountId;
                        rec.accountMatched = !rec.accountId.isEmpty();
                        rec.employeeCode = code;
                        rec.employeeName = name;
                        rec.employeeEmail = emailEdit->text().trimmed();
                        rec.birthDate = birthEdit->text().trimmed();
                        rec.divisionName = divEdit->text().trimmed();
                        rec.attendanceDays = attSpin->value();
                        rec.components.clear();
                        rec.taxes.clear();
                        rec.grossTotal = 0.0;
                        rec.deductionTotal = 0.0;
                        rec.taxTotal = 0.0;
                        rec.ppnTotal = 0.0;

                        for (const auto& cr : *compRows) {
                            const double amt = parseGroupedCurrency(cr.amountEdit->text());
                            const QString cCode = cr.codeEdit->text().trimmed();
                            const QString cName = cr.nameEdit->text().trimmed();
                            if (amt <= 0.0 || cCode.isEmpty() || cName.isEmpty()) continue;
                            const QString cat = cr.catCombo->currentData().toString();
                            rec.components.append({{}, {}, {}, {}, cr.masterComponentId, cCode, cName, cat, amt,
                                                   cr.sourceCol.isEmpty() ? u"INPUT_MANUAL"_s : cr.sourceCol});
                        }

                        double grossBase = 0.0;
                        for (const auto& c : rec.components) {
                            if (c.category == u"EARNING"_s) grossBase += c.amount;
                        }
                        for (const auto& tr : *taxRows) {
                            const double amt = parseGroupedCurrency(tr.amountEdit->text());
                            const QString tCode = tr.codeEdit->text().trimmed();
                            const QString tName = tr.nameEdit->text().trimmed();
                            if (amt <= 0.0 || tCode.isEmpty() || tName.isEmpty()) continue;
                            rec.taxes.append({{}, {}, {}, {}, tr.taxConfigId, tCode, tName, tr.rate, grossBase, amt,
                                              tr.sourceCol.isEmpty() ? u"INPUT_MANUAL"_s : tr.sourceCol});
                        }

                        core::AsyncTaskRunner::run(
                            host,
                            [batchId, rec]() mutable -> database::DbResult {
                                return modules::salary::SalaryRepository().upsertManualBatchItem(batchId, rec);
                            },
                            [this, host, tabKey](const database::DbResult& res) {
                                if (!res.ok) {
                                    FramelessModalDialog::notice(u"Gagal Menyimpan"_s, res.error, mode_, host);
                                    return;
                                }
                                emit closeFormTabRequested(tabKey);
                                refresh();
                            });
                    });

            emit openFormTabRequested(tabKey, title, host);
        });
}

} // namespace salaryreport::views
