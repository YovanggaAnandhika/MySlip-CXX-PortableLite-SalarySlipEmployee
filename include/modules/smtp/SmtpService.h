#pragma once

#include "modules/smtp/SmtpConfigRepository.h"

#include <QHash>

namespace salaryreport::modules::smtp {

class SmtpService {
public:
    SmtpConfigRepository& repo() { return repo_; }
    const SmtpConfigRepository& repo() const { return repo_; }

    static QString renderTemplate(const QString& tpl, const QHash<QString, QString>& vars);

    static EmailSendResult sendSlipEmail(const SmtpConfigRecord& cfg, const QString& toEmail, const QString& toName,
                                         const QString& subject, const QString& bodyText,
                                         const QString& attachmentPdfPath, const QString& attachmentFilename);

private:
    SmtpConfigRepository repo_;
};

} // namespace salaryreport::modules::smtp
