#include "views/dialogs/salary/SendEmailConfirmDialog.h"

#include "modules/salary/PdfSlipGenerator.h"
#include "views/components/common/WorkspaceUiUtils.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views {

SendEmailConfirmDialog::SendEmailConfirmDialog(const modules::salary::InvoiceSalaryRecord& batch,
                                               const modules::salary::InvoiceSalaryItemRecord& item,
                                               const QVector<modules::smtp::SmtpConfigRecord>& smtpProfiles,
                                               ThemeMode mode, QWidget* parent)
    : FramelessModalDialog(u"Konfirmasi Kirim Slip Gaji (SMTP)"_s, mode, parent), smtpProfiles_(smtpProfiles) {
    setMinimumWidth(520);

    auto* info = new QLabel(
        u"Slip gaji PDF terproteksi password tanggal lahir (DDMMYYYY) akan dibuat dan dikirim ke email karyawan."_s,
        bodyWidget());
    info->setWordWrap(true);
    info->setObjectName(u"MutedLbl"_s);
    bodyLayout()->addWidget(info);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);

    auto* empRO = new QLineEdit(u"%1 (%2)"_s.arg(item.employeeName, item.employeeCode), bodyWidget());
    empRO->setReadOnly(true);
    auto* periodRO = new QLineEdit(batch.periodLabel, bodyWidget());
    periodRO->setReadOnly(true);
    auto* thpRO = new QLineEdit(modules::salary::PdfSlipGenerator::formatCurrencyId(item.takeHomePay), bodyWidget());
    thpRO->setReadOnly(true);

    const QString pwPreview = modules::salary::PdfSlipGenerator::formatBirthDatePassword(item.birthDate);
    auto* pwRO = new QLineEdit(pwPreview.isEmpty() ? u"Belum ada tanggal lahir!"_s : u"Terproteksi (DDMMYYYY)"_s,
                               bodyWidget());
    pwRO->setReadOnly(true);

    emailEdit_ = new QLineEdit(item.employeeEmail, bodyWidget());
    emailEdit_->setPlaceholderText(u"email@karyawan.co.id"_s);

    smtpCombo_ = new QComboBox(bodyWidget());
    for (const auto& s : smtpProfiles_) {
        smtpCombo_->addItem(u"%1 (%2:%3)"_s.arg(s.name, s.host).arg(s.port), s.id);
    }

    grid->addWidget(makeFieldBlock(u"Karyawan"_s, empRO, bodyWidget()), 0, 0);
    grid->addWidget(makeFieldBlock(u"Periode Bulan"_s, periodRO, bodyWidget()), 0, 1);
    grid->addWidget(makeFieldBlock(u"Take Home Pay"_s, thpRO, bodyWidget()), 1, 0);
    grid->addWidget(makeFieldBlock(u"Password PDF"_s, pwRO, bodyWidget()), 1, 1);
    grid->addWidget(makeFieldBlock(u"Email Tujuan"_s, emailEdit_, bodyWidget(), true), 2, 0);
    grid->addWidget(makeFieldBlock(u"Profil SMTP Pengirim"_s, smtpCombo_, bodyWidget(), true), 2, 1);

    bodyLayout()->addLayout(grid);

    auto* cancelBtn = addFooterButton(u"Batal"_s);
    auto* sendBtn = addFooterButton(u"Kirim Slip Gaji"_s, true);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(sendBtn, &QPushButton::clicked, this, &QDialog::accept);
}

QString SendEmailConfirmDialog::targetEmail() const {
    return emailEdit_->text().trimmed();
}

modules::smtp::SmtpConfigRecord SendEmailConfirmDialog::selectedSmtpConfig() const {
    const int idx = smtpCombo_->currentIndex();
    if (idx >= 0 && idx < smtpProfiles_.size()) {
        return smtpProfiles_[idx];
    }
    return {};
}

} // namespace salaryreport::views
