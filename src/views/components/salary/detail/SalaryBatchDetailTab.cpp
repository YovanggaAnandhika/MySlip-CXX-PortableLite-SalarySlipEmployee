#include "views/components/salary/detail/SalaryBatchDetailTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "database/DatabaseManager.h"
#include "modules/auth/AuthRepository.h"
#include "modules/auth/AuthService.h"
#include "modules/common/LookupRepository.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "modules/salary/SalaryRepository.h"
#include "modules/smtp/SmtpConfigRepository.h"
#include "modules/smtp/SmtpService.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/RelationSuggestInput.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/dialogs/salary/SendEmailConfirmDialog.h"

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

    table_ = createCleanTable({u"ID"_s, u"Perusahaan"_s, u"Cabang"_s, u"Nama Karyawan"_s, u"Divisi"_s, u"Email"_s,
                               u"Tgl Lahir"_s, u"Bruto"_s, u"Potongan/Pajak"_s, u"Take Home"_s, u"Status Email"_s,
                               u"Aksi"_s},
                              3, this);
    root->addWidget(createTableSearchBar(table_, this));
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
    pagination_ = new PaginationBar(this);
    connect(pagination_, &PaginationBar::pageChanged, this, [this](int, int) { refresh(); });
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

    const QString defaultName = u"SlipGaji_%1_%2.pdf"_s.arg(fullItem.employeeCode, batch_.periodLabel).replace(' ', '_');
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

    const QString attachName = u"SlipGaji_%1_%2.pdf"_s.arg(fullItem.employeeCode, batch_.periodLabel).replace(' ', '_');
    const QString subject = u"Slip Gaji Periode %1 - %2"_s.arg(batch_.periodLabel, fullItem.employeeName);
    const QString body = u"Yth. %1,\n\nTerlampir adalah slip gaji Anda untuk periode %2.\n"
                         "File PDF terproteksi password tanggal lahir Anda dengan format DDMMYYYY.\n\n"
                         "Hormat kami,\nHRD %3"_s.arg(fullItem.employeeName, batch_.periodLabel, corpName_);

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
            const QString subtitle =
                u"Batch %1 — %2"_s.arg(batch_.batchNumber, batch_.periodLabel);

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

            auto* grossEdit = new QLineEdit(host);
            attachCurrencyGrouping(grossEdit);
            grossEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(ex.grossTotal))));

            auto* dedEdit = new QLineEdit(host);
            attachCurrencyGrouping(dedEdit);
            dedEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(ex.deductionTotal))));

            auto* taxEdit = new QLineEdit(host);
            attachCurrencyGrouping(taxEdit);
            taxEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(ex.taxTotal))));

            auto* ppnEdit = new QLineEdit(host);
            attachCurrencyGrouping(ppnEdit);
            ppnEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(ex.ppnTotal))));

            auto* takeHomeEdit = new QLineEdit(host);
            takeHomeEdit->setReadOnly(true);
            auto updateTakeHome = [grossEdit, dedEdit, taxEdit, ppnEdit, takeHomeEdit]() {
                const double thp = parseGroupedCurrency(grossEdit->text()) - parseGroupedCurrency(dedEdit->text()) -
                                   parseGroupedCurrency(taxEdit->text()) - parseGroupedCurrency(ppnEdit->text());
                takeHomeEdit->setText(formatGroupedNumber(static_cast<qint64>(std::llround(thp))));
            };
            updateTakeHome();
            connect(grossEdit, &QLineEdit::textChanged, host, updateTakeHome);
            connect(dedEdit, &QLineEdit::textChanged, host, updateTakeHome);
            connect(taxEdit, &QLineEdit::textChanged, host, updateTakeHome);
            connect(ppnEdit, &QLineEdit::textChanged, host, updateTakeHome);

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
            ui.grid->addWidget(makeFieldBlock(u"Total Bruto (Rp)"_s, grossEdit, host, true), 4, 0);
            ui.grid->addWidget(makeFieldBlock(u"Total Potongan (Rp)"_s, dedEdit, host), 4, 1);
            ui.grid->addWidget(makeFieldBlock(u"Total Pajak / PPh 21 (Rp)"_s, taxEdit, host), 5, 0);
            ui.grid->addWidget(makeFieldBlock(u"PPN (Rp)"_s, ppnEdit, host), 5, 1);
            ui.grid->addWidget(makeFieldBlock(u"Take Home Pay (Otomatis)"_s, takeHomeEdit, host), 6, 0, 1, 2);

            const modules::salary::InvoiceSalaryItemRecord baseItem = ex;
            connect(ui.submitButton, &QPushButton::clicked, host,
                    [this, host, tabKey, batchId, isEdit, baseItem, selectedAccountId, codeEdit, nameEdit, emailEdit,
                     birthEdit, divEdit, attSpin, grossEdit, dedEdit, taxEdit, ppnEdit]() {
                        const QString code = codeEdit->text().trimmed();
                        const QString name = nameEdit->text().trimmed();
                        if (code.isEmpty() || name.isEmpty()) {
                            FramelessModalDialog::notice(u"Validasi"_s,
                                                         u"Kode karyawan dan nama karyawan wajib diisi."_s, mode_, host);
                            return;
                        }

                        const double gross = parseGroupedCurrency(grossEdit->text());
                        const double ded = parseGroupedCurrency(dedEdit->text());
                        const double tax = parseGroupedCurrency(taxEdit->text());
                        const double ppn = parseGroupedCurrency(ppnEdit->text());

                        modules::salary::InvoiceSalaryItemRecord rec = baseItem;
                        rec.accountId = *selectedAccountId;
                        rec.accountMatched = !rec.accountId.isEmpty();
                        rec.employeeCode = code;
                        rec.employeeName = name;
                        rec.employeeEmail = emailEdit->text().trimmed();
                        rec.birthDate = birthEdit->text().trimmed();
                        rec.divisionName = divEdit->text().trimmed();
                        rec.attendanceDays = attSpin->value();
                        rec.grossTotal = gross;
                        rec.deductionTotal = ded;
                        rec.taxTotal = tax;
                        rec.ppnTotal = ppn;

                        const bool amountsChanged =
                            !isEdit || std::abs(gross - baseItem.grossTotal) > 0.5 ||
                            std::abs(ded - baseItem.deductionTotal) > 0.5 ||
                            std::abs(tax - baseItem.taxTotal) > 0.5 || std::abs(ppn - baseItem.ppnTotal) > 0.5;
                        if (amountsChanged) {
                            rec.components.clear();
                            rec.taxes.clear();
                            if (gross > 0.0) {
                                rec.components.append({{}, {}, {}, {}, {}, u"GP"_s, u"Gaji Pokok & Tunjangan"_s,
                                                       u"EARNING"_s, gross, u"INPUT_MANUAL"_s});
                            }
                            if (ded > 0.0) {
                                rec.components.append({{}, {}, {}, {}, {}, u"POTONGAN"_s, u"Potongan Manual"_s,
                                                       u"DEDUCTION"_s, ded, u"INPUT_MANUAL"_s});
                            }
                            if (tax > 0.0) {
                                rec.taxes.append({{}, {}, {}, {}, {}, u"PPH21"_s, u"Pajak Penghasilan (PPh 21)"_s, 0.0,
                                                  gross, tax, u"INPUT_MANUAL"_s});
                            }
                            if (ppn > 0.0) {
                                rec.taxes.append({{}, {}, {}, {}, {}, u"PPN"_s, u"PPN"_s, 0.0, gross, ppn,
                                                  u"INPUT_MANUAL"_s});
                            }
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
