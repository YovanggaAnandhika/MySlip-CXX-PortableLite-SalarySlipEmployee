#pragma once

#include <QString>

namespace salaryreport::modules::smtp {

struct SmtpConfigRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString name;
    QString host;
    int port{587};
    QString encryption{QStringLiteral("STARTTLS")}; // STARTTLS, SSL_TLS, NONE
    QString username;
    QString passwordPlain;
    QString fromName;
    QString fromEmail;
    QString replyTo;
    QString emailSubjectTemplate;
    QString emailBodyTemplate;
    bool isDefault{false};
    bool isActive{true};
};

struct EmailSendResult {
    bool ok{false};
    QString error;
};

} // namespace salaryreport::modules::smtp
