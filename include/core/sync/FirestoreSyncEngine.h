#pragma once

#include "core/sync/FirestoreAuthClient.h"
#include "core/sync/FirestoreConfig.h"

#include <QJsonObject>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QVector>
#include <QWaitCondition>
#include <atomic>
#include <memory>
#include <thread>

namespace salaryreport::core::sync {

struct OutboxEntry {
    qint64 id{0};
    QString tableName;
    QString recordId;
    QString op; // "UPSERT" | "DELETE"
    QString payloadJson;
    int retryCount{0};
};

class FirestoreSyncEngine : public QObject {
    Q_OBJECT
public:
    static FirestoreSyncEngine& instance();

signals:
    void remoteChangesApplied();

public:

    void start();
    void stopAndFlush(int timeoutMs = 1500);
    void notifyNewChanges();

    // Callable synchronously in unit/E2E tests (and internally by the worker thread)
    bool flushOnce();
    bool pullOnce();
    int pendingCount() const;
    QString ensureDbSyncId();
    int backfillAllTablesToOutbox();

    void setServiceAccountForTesting(const FirestoreServiceAccount& sa);
    void setTransportForTesting(std::unique_ptr<IFirestoreTransport> transport);
    void resetDefaultsForTesting();

    static QJsonObject toFirestoreFields(const QJsonObject& rowObj);
    static QVariantMap fromFirestoreFields(const QJsonObject& fieldsObj);
    static QJsonObject buildCommitPayload(const QString& projectId, const QString& dbSyncId,
                                          const QVector<OutboxEntry>& entries);
    static QByteArray buildListenPayload(const QString& projectId, const QString& dbSyncId,
                                         const QString& resumeToken = {});
    bool applyListenResponse(const QJsonObject& respObj);

private:
    FirestoreSyncEngine() = default;
    ~FirestoreSyncEngine();

    void workerLoop();
    void listenLoop();
    int computeBackoffMs(int consecutiveFailures) const;

    mutable QMutex mutex_;
    QWaitCondition wakeCond_;
    std::atomic<bool> running_{false};
    std::atomic<bool> wakeRequested_{false};
    std::thread worker_;
    std::thread listenThread_;

    FirestoreServiceAccount serviceAccount_{FirestoreConfig::loadEmbedded()};
    std::unique_ptr<IFirestoreTransport> transport_{std::make_unique<CurlFirestoreTransport>()};
    FirestoreAuthClient authClient_;
};

} // namespace salaryreport::core::sync
