#pragma once

#include <QString>

namespace salaryreport::modules::smtp {

struct SmtpConfigRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString name;
    QString host;
    int port{587};
    QString encryption{QStringLiteral("STARTTLS")}; // STARTTLS, SSL_TLS, NONE
    QString username;
    QString passwordPlain;
    QString fromName;
    QString fromEmail;
    QString replyTo;
    bool isDefault{false};
    bool isActive{true};
};

struct EmailSendResult {
    bool ok{false};
    QString error;
};

} // namespace salaryreport::modules::smtp
