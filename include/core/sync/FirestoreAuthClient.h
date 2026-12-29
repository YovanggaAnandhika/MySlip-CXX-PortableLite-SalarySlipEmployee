#pragma once

#include "core/sync/FirestoreConfig.h"

#include <QMutex>
#include <QString>
#include <atomic>
#include <functional>
#include <qtypes.h>

namespace salaryreport::core::sync {

struct HttpResponse {
    long statusCode{0};
    QByteArray body;
    QString error;
    quint64 txBytes{0};
    quint64 rxBytes{0};
};

class IFirestoreTransport {
public:
    virtual ~IFirestoreTransport() = default;
    virtual HttpResponse postJson(const QString& url, const QByteArray& jsonBody, const QString& bearerToken) = 0;
    virtual HttpResponse postForm(const QString& url, const QByteArray& formBody) = 0;
    virtual HttpResponse getJson(const QString& url, const QString& bearerToken) = 0;
    virtual HttpResponse streamPostJson(const QString& url, const QByteArray& jsonBody, const QString& bearerToken,
                                        const std::function<bool(const QByteArray& chunk)>& onChunk,
                                        const std::atomic<bool>& keepAlive) = 0;
};

class CurlFirestoreTransport final : public IFirestoreTransport {
public:
    HttpResponse postJson(const QString& url, const QByteArray& jsonBody, const QString& bearerToken) override;
    HttpResponse postForm(const QString& url, const QByteArray& formBody) override;
    HttpResponse getJson(const QString& url, const QString& bearerToken) override;
    HttpResponse streamPostJson(const QString& url, const QByteArray& jsonBody, const QString& bearerToken,
                                const std::function<bool(const QByteArray& chunk)>& onChunk,
                                const std::atomic<bool>& keepAlive) override;
};

class FirestoreAuthClient {
public:
    static QString signJwtRs256(const FirestoreServiceAccount& sa, qint64 nowEpochSecs = 0, QString* errOut = nullptr);
    QString getAccessToken(const FirestoreServiceAccount& sa, IFirestoreTransport& transport,
                           QString* errOut = nullptr);
    void invalidateToken();

private:
    QMutex mutex_;
    QString cachedToken_;
    qint64 expiresAtEpoch_{0};
};

} // namespace salaryreport::core::sync
