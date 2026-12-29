#pragma once

#include "FirestoreEmbeddedSecret.h"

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
    // Paste Firebase Admin SDK JSON di sini untuk hardcode produksi (atau taruh di :/config/firestore_sa.json).
    static inline const char* kEmbeddedServiceAccountJson = R"JSON(
{
  "project_id": "",
  "private_key": "",
  "client_email": "",
  "token_uri": "https://oauth2.googleapis.com/token"
}
)JSON";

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
        if (kFirestoreEmbeddedJson && kFirestoreEmbeddedJson[0] != '\0') {
            auto sa = fromJson(QByteArray(kFirestoreEmbeddedJson));
            if (sa.isConfigured()) return sa;
        }
        QFile resFile(QStringLiteral(":/config/firestore_sa.json"));
        if (resFile.exists() && resFile.open(QIODevice::ReadOnly)) {
            auto sa = fromJson(resFile.readAll());
            if (sa.isConfigured()) return sa;
        }
        return fromJson(QByteArray(kEmbeddedServiceAccountJson));
    }
};

} // namespace salaryreport::core::sync
