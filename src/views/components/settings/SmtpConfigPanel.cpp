#include "views/components/settings/SmtpConfigPanel.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/common/LookupRepository.h"
#include "modules/smtp/SmtpConfigRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/layout/controls/ToggleSwitch.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views {

SmtpConfigPanel::SmtpConfigPanel(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    table_ = createStandardListScaffold(
        this, u"Konfigurasi Server SMTP"_s,
        u"Profil email pengirim slip gaji"_s,
        {u"Nama Profil"_s, u"Perusahaan"_s, u"Cabang"_s, u"Host"_s, u"Port"_s, u"Enkripsi"_s, u"From Email"_s,
         u"Default?"_s},
        6,
        u"Tambah Profil SMTP Baru"_s, [this]() { refresh(); }, [this]() { openSmtpFormTab(nullptr); },
        [this](int r) {
            if (r >= 0 && r < configs_.size()) openSmtpFormTab(&configs_[r]);
        },
        [this](int r) {
            if (r >= 0 && r < configs_.size() &&
                FramelessModalDialog::confirm(u"Hapus Profil SMTP"_s,
                                              u"Hapus profil SMTP \"%1\"?"_s.arg(configs_[r].name), mode_, this, true)) {
                modules::smtp::SmtpConfigRepository().deleteConfig(configs_[r].id);
                refresh();
            }
        },
        {}, &pagination_, {},
        {{u"config.smtp.manage"_s}, {u"config.smtp.manage"_s}, {u"config.smtp.manage"_s}});
    refresh();
}

void SmtpConfigPanel::setTenantContext(const QString& corpId, const QString& branchId) {
    corpId_ = corpId;
    branchId_ = branchId;
    refresh();
}

void SmtpConfigPanel::refresh() {
    const int limit = pagination_ ? pagination_->pageSize() : 20;
    const int offset = pagination_ ? pagination_->offset() : 0;
    struct SmtpPageBundle {
        modules::PagedResult<modules::smtp::SmtpConfigRecord> paged;
        QHash<QString, QString> corpNames;
        QHash<QString, QString> branchNames;
    };
    core::AsyncTaskRunner::runLatest(
        this, loadGen_,
        [corpId = corpId_, branchId = branchId_, limit, offset]() -> SmtpPageBundle {
            SmtpPageBundle b;
            b.paged = modules::smtp::SmtpConfigRepository().listConfigsPaged(corpId, branchId, limit, offset);
            QStringList corpIds, branchIds;
            for (const auto& s : b.paged.items) {
                corpIds.append(s.corporationId);
                branchIds.append(s.branchId);
            }
            modules::common::LookupRepository lookup;
            b.corpNames = lookup.resolveCorporationNames(corpIds);
            b.branchNames = lookup.resolveBranchNames(branchIds);
            return b;
        },
        [this](const SmtpPageBundle& b) {
            configs_ = b.paged.items;
            if (pagination_) pagination_->setTotalItems(b.paged.totalCount);
            table_->setRowCount(0);
            for (const auto& s : configs_) {
                const int r = table_->rowCount();
                table_->insertRow(r);
                table_->setItem(r, 0, new QTableWidgetItem(s.name));
                table_->setItem(r, 1, new QTableWidgetItem(b.corpNames.value(s.corporationId)));
                table_->setItem(r, 2, new QTableWidgetItem(b.branchNames.value(s.branchId)));
                table_->setItem(r, 3, new QTableWidgetItem(s.host));
                table_->setItem(r, 4, new QTableWidgetItem(QString::number(s.port)));
                table_->setItem(r, 5, new QTableWidgetItem(s.encryption));
                table_->setItem(r, 6, new QTableWidgetItem(s.fromEmail));
                table_->setItem(r, 7, new QTableWidgetItem(s.isDefault ? u"Ya"_s : u"Tidak"_s));
            }
            fitTableColumnsToContent(table_);
        });
}

void SmtpConfigPanel::openSmtpFormTab(const modules::smtp::SmtpConfigRecord* existing) {
    const bool isEdit = (existing != nullptr);
    QString targetCorpId = isEdit ? existing->corporationId : QString();
    QString targetBranchId = isEdit ? existing->branchId : QString();
    if (!isEdit && !ensureTenantForAction(corpId_, branchId_, targetCorpId, targetBranchId, mode_, this, true)) return;

    const QString tabKey = isEdit ? u"smtp:edit:%1"_s.arg(existing->id) : u"smtp:new"_s;
    const QString tabTitle = isEdit ? u"Edit SMTP: %1"_s.arg(existing->name) : u"Tambah Profil SMTP"_s;

    auto* formHost = new QWidget();
    auto f = createFormTabScaffold(formHost, tabTitle,
                                   u"Konfigurasi koneksi dan identitas pengirim SMTP"_s,
                                   isEdit ? u"SIMPAN PERUBAHAN SMTP"_s : u"SIMPAN PROFIL SMTP"_s);

    auto* nameE = new QLineEdit(isEdit ? existing->name : u"SMTP HRD"_s, f.body);
    auto* hostE = new QLineEdit(isEdit ? existing->host : QString(), f.body);
    hostE->setPlaceholderText(u"Host SMTP"_s);
    auto* portS = new QSpinBox(f.body);
    portS->setRange(1, 65535);
    portS->setValue(isEdit ? existing->port : 587);
    auto* encC = new QComboBox(f.body);
    encC->addItems({u"STARTTLS"_s, u"SSL_TLS"_s, u"NONE"_s});
    if (isEdit) encC->setCurrentText(existing->encryption);
    auto* userE = new QLineEdit(isEdit ? existing->username : QString(), f.body);
    auto* passE = new QLineEdit(isEdit ? existing->passwordPlain : QString(), f.body);
    attachPasswordToggle(passE);
    auto* fromNameE = new QLineEdit(isEdit ? existing->fromName : u"HRD Payroll"_s, f.body);
    auto* fromEmailE = new QLineEdit(isEdit ? existing->fromEmail : QString(), f.body);
    auto* replyToE = new QLineEdit(isEdit ? existing->replyTo : QString(), f.body);
    auto* defSwitch = new ToggleSwitch(f.body);
    defSwitch->setChecked(isEdit ? existing->isDefault : true, false);

    f.grid->addWidget(makeFieldBlock(u"Nama Profil"_s, nameE, f.body, true), 0, 0);
    f.grid->addWidget(makeFieldBlock(u"Host SMTP"_s, hostE, f.body, true), 0, 1);
    f.grid->addWidget(makeFieldBlock(u"Port"_s, portS, f.body, true), 1, 0);
    f.grid->addWidget(makeFieldBlock(u"Enkripsi"_s, encC, f.body, true), 1, 1);
    f.grid->addWidget(makeFieldBlock(u"Username SMTP"_s, userE, f.body), 2, 0);
    f.grid->addWidget(makeFieldBlock(u"Password / App Password"_s, passE, f.body), 2, 1);
    f.grid->addWidget(makeFieldBlock(u"Nama Pengirim"_s, fromNameE, f.body), 3, 0);
    f.grid->addWidget(makeFieldBlock(u"Email Pengirim"_s, fromEmailE, f.body, true), 3, 1);
    f.grid->addWidget(makeFieldBlock(u"Reply-To"_s, replyToE, f.body), 4, 0);
    f.grid->addWidget(makeToggleBlock(u"Profil Utama"_s, defSwitch, f.body), 4, 1);

    const QString existId = isEdit ? existing->id : QString();
    QPointer<SmtpConfigPanel> self(this);
    connect(f.submitButton, &QPushButton::clicked, formHost,
            [self, formHost, existId, tabKey, corpId = targetCorpId, branchId = targetBranchId, nameE, hostE, portS, encC,
             userE, passE, fromNameE, fromEmailE, replyToE, defSwitch, mode = mode_]() {
                if (hostE->text().trimmed().isEmpty() || fromEmailE->text().trimmed().isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Host SMTP dan Email Pengirim wajib diisi."_s, mode,
                                                 formHost);
                    return;
                }
                modules::smtp::SmtpConfigRecord cfg;
                cfg.id = existId;
                cfg.corporationId = corpId;
                cfg.branchId = branchId;
                cfg.name = nameE->text();
                cfg.host = hostE->text();
                cfg.port = portS->value();
                cfg.encryption = encC->currentText();
                cfg.username = userE->text();
                cfg.passwordPlain = passE->text();
                cfg.fromName = fromNameE->text();
                cfg.fromEmail = fromEmailE->text();
                cfg.replyTo = replyToE->text();
                cfg.isDefault = defSwitch->isChecked();
                const auto res = modules::smtp::SmtpConfigRepository().upsertConfig(cfg);
                if (!res.ok) {
                    FramelessModalDialog::notice(u"Gagal Menyimpan"_s, res.error, mode, formHost);
                    return;
                }
                if (self) {
                    self->refresh();
                    emit self->closeFormTabRequested(tabKey);
                }
            });

    emit openFormTabRequested(tabKey, tabTitle, formHost);
}

} // namespace salaryreport::views
