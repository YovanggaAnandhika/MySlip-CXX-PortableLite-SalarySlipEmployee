#pragma once

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

namespace salaryreport::core::sync {

struct FirestoreServiceAccount {
    QString projectId;
    QString clientEmail;
    QString privateKeyPem;
    QString tokenUri{QStringLiteral("https://oauth2.googleapis.com/token")};

    bool isConfigured() const {
        return !projectId.trimmed().isEmpty() && !clientEmail.trimmed().isEmpty() &&
               privateKeyPem.contains(QStringLiteral("PRIVATE KEY"));
    }
};

class FirestoreConfig {
public:
    static FirestoreServiceAccount fromJson(const QByteArray& rawJson) {
        FirestoreServiceAccount sa;
        const auto doc = QJsonDocument::fromJson(rawJson);
        if (!doc.isObject()) return sa;
        const auto obj = doc.object();
        sa.projectId = obj.value(QStringLiteral("project_id")).toString().trimmed();
        sa.clientEmail = obj.value(QStringLiteral("client_email")).toString().trimmed();
        sa.privateKeyPem = obj.value(QStringLiteral("private_key")).toString();
        const QString uri = obj.value(QStringLiteral("token_uri")).toString().trimmed();
        if (!uri.isEmpty()) sa.tokenUri = uri;
        return sa;
    }

    static FirestoreServiceAccount loadEmbedded() {
        QFile resFile(QStringLiteral(":/config/firestore_sa.json"));
        if (resFile.exists() && resFile.open(QIODevice::ReadOnly)) {
            return fromJson(resFile.readAll());
        }
        return {};
    }
};

} // namespace salaryreport::core::sync
