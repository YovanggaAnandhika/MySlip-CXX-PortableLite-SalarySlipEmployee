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
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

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

    auto* subjE = new QLineEdit(isEdit ? existing->emailSubjectTemplate : QString(), f.body);
    subjE->setPlaceholderText(u"Default: Slip Gaji Periode {{periode}} - {{nama_karyawan}}"_s);
    auto* bodyE = new QPlainTextEdit(isEdit ? existing->emailBodyTemplate : QString(), f.body);
    bodyE->setPlaceholderText(
        u"Default:\nYth. {{nama_karyawan}},\n\nTerlampir adalah slip gaji Anda untuk periode {{periode}}.\n"
        "File PDF terproteksi password tanggal lahir Anda dengan format DDMMYYYY.\n\n"
        "Hormat kami,\nHRD {{perusahaan}}"_s);
    bodyE->setMinimumHeight(130);

    auto* varWrap = new QWidget(f.body);
    auto* varCol = new QVBoxLayout(varWrap);
    varCol->setContentsMargins(0, 0, 0, 0);
    varCol->setSpacing(6);
    static const QStringList kVars{
        u"{{nama_karyawan}}"_s, u"{{kode_karyawan}}"_s, u"{{email_karyawan}}"_s, u"{{divisi}}"_s,
        u"{{periode}}"_s,       u"{{no_batch}}"_s,      u"{{perusahaan}}"_s,     u"{{cabang}}"_s,
        u"{{take_home_pay}}"_s, u"{{bruto}}"_s,         u"{{potongan}}"_s,       u"{{pajak}}"_s,
        u"{{tanggal_kirim}}"_s};
    auto* focusTarget = new QPointer<QWidget>(bodyE);
    connect(formHost, &QObject::destroyed, formHost, [focusTarget]() { delete focusTarget; });
    auto* subjFilter = new QObject(formHost);
    Q_UNUSED(subjFilter);
    connect(subjE, &QLineEdit::selectionChanged, formHost, [focusTarget, subjE]() { *focusTarget = subjE; });
    connect(subjE, &QLineEdit::cursorPositionChanged, formHost, [focusTarget, subjE](int, int) { *focusTarget = subjE; });
    connect(bodyE, &QPlainTextEdit::cursorPositionChanged, formHost, [focusTarget, bodyE]() { *focusTarget = bodyE; });

    for (int row = 0; row < 2; ++row) {
        auto* chipRow = new QHBoxLayout();
        chipRow->setContentsMargins(0, 0, 0, 0);
        chipRow->setSpacing(6);
        const int start = row * 7;
        const int end = qMin(kVars.size(), start + 7);
        for (int i = start; i < end; ++i) {
            const QString varToken = kVars[i];
            auto* chip = new QPushButton(varToken, varWrap);
            chip->setCursor(Qt::PointingHandCursor);
            chip->setFixedHeight(24);
            chip->setStyleSheet(
                u"QPushButton { padding: 2px 8px; font-size: 11px; border-radius: 5px; "
                "border: 1px solid rgba(148,163,184,0.35); }"_s);
            connect(chip, &QPushButton::clicked, formHost, [varToken, focusTarget, subjE, bodyE]() {
                if (*focusTarget == subjE) {
                    subjE->insert(varToken);
                    subjE->setFocus();
                } else {
                    bodyE->insertPlainText(varToken);
                    bodyE->setFocus();
                }
            });
            chipRow->addWidget(chip);
        }
        chipRow->addStretch(1);
        varCol->addLayout(chipRow);
    }

    f.grid->addWidget(makeFieldBlock(u"Template Subjek Email (Opsional)"_s, subjE, f.body), 5, 0, 1, 2);
    f.grid->addWidget(makeFieldBlock(u"Sisipkan Variabel"_s, varWrap, f.body), 6, 0, 1, 2);
    f.grid->addWidget(makeFieldBlock(u"Template Isi Email (Opsional)"_s, bodyE, f.body), 7, 0, 1, 2);

    const QString existId = isEdit ? existing->id : QString();
    QPointer<SmtpConfigPanel> self(this);
    connect(f.submitButton, &QPushButton::clicked, formHost,
            [self, formHost, existId, tabKey, corpId = targetCorpId, branchId = targetBranchId, nameE, hostE, portS, encC,
             userE, passE, fromNameE, fromEmailE, replyToE, subjE, bodyE, defSwitch, mode = mode_]() {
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
                cfg.emailSubjectTemplate = subjE->text();
                cfg.emailBodyTemplate = bodyE->toPlainText();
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
