#pragma once

#include "modules/smtp/SmtpConfigRepository.h"

namespace salaryreport::modules::smtp {

class SmtpService {
public:
    SmtpConfigRepository& repo() { return repo_; }
    const SmtpConfigRepository& repo() const { return repo_; }

    static EmailSendResult sendSlipEmail(const SmtpConfigRecord& cfg, const QString& toEmail, const QString& toName,
                                         const QString& subject, const QString& bodyText,
                                         const QString& attachmentPdfPath, const QString& attachmentFilename);

private:
    SmtpConfigRepository repo_;
};

} // namespace salaryreport::modules::smtp
