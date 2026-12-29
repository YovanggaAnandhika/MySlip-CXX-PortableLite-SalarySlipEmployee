#pragma once

#include "modules/salary/SalaryModels.h"
#include "modules/smtp/SmtpModels.h"
#include "views/dialogs/common/FramelessModalDialog.h"

class QComboBox;
class QLineEdit;

namespace salaryreport::views {

class SendEmailConfirmDialog : public FramelessModalDialog {
    Q_OBJECT
public:
    explicit SendEmailConfirmDialog(const modules::salary::InvoiceSalaryRecord& batch,
                                    const modules::salary::InvoiceSalaryItemRecord& item,
                                    const QVector<modules::smtp::SmtpConfigRecord>& smtpProfiles, ThemeMode mode,
                                    QWidget* parent = nullptr);

    QString targetEmail() const;
    modules::smtp::SmtpConfigRecord selectedSmtpConfig() const;

private:
    QVector<modules::smtp::SmtpConfigRecord> smtpProfiles_;
    QLineEdit* emailEdit_{nullptr};
    QComboBox* smtpCombo_{nullptr};
};

} // namespace salaryreport::views
