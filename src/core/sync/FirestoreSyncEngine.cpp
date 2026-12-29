#include "core/sync/FirestoreSyncEngine.h"

#include "database/DatabaseManager.h"

#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QMutexLocker>
#include <QSet>
#include <QUrl>
#include <QUuid>
#include <QVariantMap>
#include <algorithm>
#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::core::sync {

namespace {

QJsonValue toFirestoreValue(const QJsonValue& val) {
    if (val.isNull() || val.isUndefined()) {
        return QJsonObject{{u"nullValue"_s, QJsonValue::Null}};
    }
    if (val.isBool()) {
        return QJsonObject{{u"booleanValue"_s, val.toBool()}};
    }
    if (val.isDouble()) {
        const double d = val.toDouble();
        const qint64 asInt = static_cast<qint64>(d);
        if (static_cast<double>(asInt) == d) {
            return QJsonObject{{u"integerValue"_s, QString::number(asInt)}};
        }
        return QJsonObject{{u"doubleValue"_s, d}};
    }
    if (val.isArray()) {
        QJsonArray arr;
        for (const auto& item : val.toArray()) arr.append(toFirestoreValue(item));
        return QJsonObject{{u"arrayValue"_s, QJsonObject{{u"values"_s, arr}}}};
    }
    if (val.isObject()) {
        return QJsonObject{{u"mapValue"_s, QJsonObject{{u"fields"_s, FirestoreSyncEngine::toFirestoreFields(val.toObject())}}}};
    }
    return QJsonObject{{u"stringValue"_s, val.toString()}};
}


} // namespace

FirestoreSyncEngine& FirestoreSyncEngine::instance() {
    static FirestoreSyncEngine inst;
    return inst;
}

FirestoreSyncEngine::~FirestoreSyncEngine() {
    stopAndFlush(500);
}

void FirestoreSyncEngine::setServiceAccountForTesting(const FirestoreServiceAccount& sa) {
    QMutexLocker lock(&mutex_);
    serviceAccount_ = sa;
    authClient_.invalidateToken();
}

void FirestoreSyncEngine::setTransportForTesting(std::unique_ptr<IFirestoreTransport> transport) {
    QMutexLocker lock(&mutex_);
    transport_ = transport ? std::move(transport) : std::make_unique<CurlFirestoreTransport>();
    authClient_.invalidateToken();
}

void FirestoreSyncEngine::resetDefaultsForTesting() {
    QMutexLocker lock(&mutex_);
    serviceAccount_ = FirestoreConfig::loadEmbedded();
    transport_ = std::make_unique<CurlFirestoreTransport>();
    authClient_.invalidateToken();
}

QJsonObject FirestoreSyncEngine::toFirestoreFields(const QJsonObject& rowObj) {
    QJsonObject fields;
    for (auto it = rowObj.constBegin(); it != rowObj.constEnd(); ++it) {
        fields.insert(it.key(), toFirestoreValue(it.value()));
    }
    return fields;
}

QJsonObject FirestoreSyncEngine::buildCommitPayload(const QString& projectId, const QString& dbSyncId,
                                                  const QVector<OutboxEntry>& entries) {
    const QString rootDoc =
        u"projects/%1/databases/(default)/documents/databases/%2"_s.arg(projectId, dbSyncId);
    QJsonArray writes;

    // Update parent DB metadata document on every sync batch
    const QString dbFile = QFileInfo(DatabaseManager::instance().dbPath()).fileName();
    writes.append(QJsonObject{
        {u"update"_s,
         QJsonObject{
             {u"name"_s, rootDoc},
             {u"fields"_s, toFirestoreFields(QJsonObject{
                               {u"app_target"_s, QStringLiteral(SALARYREPORT_APP_TARGET)},
                               {u"db_sync_id"_s, dbSyncId},
                               {u"db_filename"_s, dbFile},
                               {u"last_synced_at"_s, QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                           })},
         }},
    });

    QHash<QString, int> lastIndexByDoc;
    for (int i = 0; i < entries.size(); ++i) {
        const QString docName = u"%1/%2/%3"_s.arg(rootDoc, entries[i].tableName, entries[i].recordId);
        lastIndexByDoc.insert(docName, i);
    }

    for (int i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        const QString docName = u"%1/%2/%3"_s.arg(rootDoc, entry.tableName, entry.recordId);
        if (lastIndexByDoc.value(docName, -1) != i) continue; // Firestore commit allows only 1 write per doc
        if (entry.op == u"DELETE"_s) {
            writes.append(QJsonObject{{u"delete"_s, docName}});
        } else {
            const auto parsed = QJsonDocument::fromJson(entry.payloadJson.toUtf8());
            const QJsonObject fields = toFirestoreFields(parsed.object());
            writes.append(QJsonObject{
                {u"update"_s,
                 QJsonObject{
                     {u"name"_s, docName},
                     {u"fields"_s, fields},
                 }},
            });
        }
    }

    return QJsonObject{{u"writes"_s, writes}};
}

QString FirestoreSyncEngine::ensureDbSyncId() {
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) return {};

    QString syncId;
    db.query(u"SELECT value FROM app_settings WHERE key='db_sync_id' LIMIT 1;"_s, {},
             [&](sqlite3_stmt* s) { syncId = DatabaseManager::colText(s, 0).trimmed(); });
    if (!syncId.isEmpty()) return syncId;

    syncId = u"myslip-%1"_s.arg(QUuid::createUuid().toString(QUuid::Id128).left(12));
    db.execPrepared(
        u"INSERT OR REPLACE INTO app_settings(key, value, updated_at) VALUES('db_sync_id', ?, datetime('now'));"_s,
        {syncId});
    // Existing DB selected for the first time: backfill all pre-existing rows into sync_outbox
    backfillAllTablesToOutbox();
    return syncId;
}

int FirestoreSyncEngine::backfillAllTablesToOutbox() {
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) return 0;

    static const char* kSyncTables[] = {
        "corporations",
        "branches",
        "accounts_departments",
        "accounts_divisions",
        "accounts_job_titles",
        "accounts",
        "accounts_permissions_role",
        "accounts_role",
        "accounts_permissions_lists",
        "accounts_role_permissions",
        "accounts_sessions",
        "salary_components",
        "tax_configs",
        "csv_column_mappings",
        "invoices_salaries",
        "invoices_salaries_items",
        "invoices_salaries_item_components",
        "invoices_salaries_item_taxes",
        "smtp_configs",
        "app_settings",
    };

    int totalQueued = 0;
    db.transaction([&]() -> database::DbResult {
        for (const char* tblRaw : kSyncTables) {
            const QString tbl = QString::fromLatin1(tblRaw);
            QVector<QPair<QString, QString>> rows;
            const QString sql = u"SELECT * FROM \"%1\";"_s.arg(tbl);
            db.query(sql, {}, [&](sqlite3_stmt* s) {
                QJsonObject obj;
                const int cols = sqlite3_column_count(s);
                for (int c = 0; c < cols; ++c) {
                    const QString colName = QString::fromUtf8(sqlite3_column_name(s, c));
                    const int colType = sqlite3_column_type(s, c);
                    if (colType == SQLITE_NULL) {
                        obj.insert(colName, QJsonValue::Null);
                    } else if (colType == SQLITE_INTEGER) {
                        obj.insert(colName, static_cast<qint64>(sqlite3_column_int64(s, c)));
                    } else if (colType == SQLITE_FLOAT) {
                        obj.insert(colName, sqlite3_column_double(s, c));
                    } else {
                        obj.insert(colName, DatabaseManager::colText(s, c));
                    }
                }
                QString recId;
                if (tbl == u"accounts_role"_s) {
                    recId = u"%1_%2"_s.arg(obj.value(u"account_id"_s).toString(), obj.value(u"role_id"_s).toString());
                } else if (tbl == u"accounts_role_permissions"_s) {
                    recId = u"%1_%2"_s.arg(obj.value(u"role_id"_s).toString(),
                                           obj.value(u"permission_id"_s).toString());
                } else if (tbl == u"app_settings"_s) {
                    recId = obj.value(u"key"_s).toString();
                } else {
                    recId = obj.value(u"id"_s).toString();
                }
                if (!recId.isEmpty()) {
                    rows.append({recId, QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact))});
                }
            });

            for (const auto& row : rows) {
                int alreadyPending = 0;
                db.query(
                    u"SELECT 1 FROM sync_outbox WHERE table_name=? AND record_id=? AND status='PENDING' LIMIT 1;"_s,
                    {tbl, row.first}, [&](sqlite3_stmt*) { alreadyPending = 1; });
                if (alreadyPending) continue;

                auto r = db.execPrepared(
                    u"INSERT INTO sync_outbox(table_name, record_id, op, payload_json) VALUES(?, ?, 'UPSERT', ?);"_s,
                    {tbl, row.first, row.second});
                if (!r.ok) return r;
                ++totalQueued;
            }
        }
        return {true, {}};
    });
    return totalQueued;
}

int FirestoreSyncEngine::pendingCount() const {
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) return 0;
    int cnt = 0;
    db.query(u"SELECT count(*) FROM sync_outbox WHERE status='PENDING';"_s, {},
             [&](sqlite3_stmt* s) { cnt = DatabaseManager::colInt(s, 0); });
    return cnt;
}

void FirestoreSyncEngine::start() {
    if (running_.exchange(true)) {
        notifyNewChanges();
        return;
    }
    worker_ = std::thread([this]() { workerLoop(); });
    listenThread_ = std::thread([this]() { listenLoop(); });
}

void FirestoreSyncEngine::notifyNewChanges() {
    wakeRequested_.store(true, std::memory_order_release);
    wakeCond_.wakeAll();
}

void FirestoreSyncEngine::stopAndFlush(int timeoutMs) {
    if (!running_.exchange(false)) return;
    if (timeoutMs > 0) flushOnce();
    wakeRequested_.store(true, std::memory_order_release);
    wakeCond_.wakeAll();
    if (worker_.joinable()) worker_.join();
    if (listenThread_.joinable()) listenThread_.join();
}

int FirestoreSyncEngine::computeBackoffMs(int consecutiveFailures) const {
    static constexpr int kScheduleMs[] = {2000, 5000, 15000, 30000, 60000};
    const int idx = std::clamp(consecutiveFailures - 1, 0, 4);
    return kScheduleMs[idx];
}

void FirestoreSyncEngine::workerLoop() {
    int consecutiveFailures = 0;
    while (running_.load(std::memory_order_acquire)) {
        if (DatabaseManager::instance().isOpen()) {
            ensureDbSyncId();
            if (pendingCount() > 0) {
                const bool ok = flushOnce();
                consecutiveFailures = ok ? 0 : (consecutiveFailures + 1);
                if (ok && pendingCount() > 0) {
                    continue; // Drain remaining batches immediately without waiting
                }
            } else {
                consecutiveFailures = 0;
            }
        } else {
            consecutiveFailures = 0;
        }

        const unsigned long waitMs = (consecutiveFailures > 0)
                                         ? static_cast<unsigned long>(computeBackoffMs(consecutiveFailures))
                                         : 60000UL;
        QMutexLocker lock(&mutex_);
        if (!running_.load(std::memory_order_acquire)) break;
        if (!wakeRequested_.exchange(false, std::memory_order_acq_rel)) {
            wakeCond_.wait(&mutex_, waitMs);
            wakeRequested_.store(false, std::memory_order_release);
        }
    }
}

bool FirestoreSyncEngine::flushOnce() {
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) return false;

    FirestoreServiceAccount sa;
    IFirestoreTransport* transport = nullptr;
    {
        QMutexLocker lock(&mutex_);
        if (!serviceAccount_.isConfigured()) {
            serviceAccount_ = FirestoreConfig::loadEmbedded();
        }
        sa = serviceAccount_;
        transport = transport_.get();
    }
    if (!sa.isConfigured() || !transport) {
        qWarning() << "[FirestoreSync] Service account belum terkonfigurasi.";
        return false;
    }

    const QString dbSyncId = ensureDbSyncId();
    if (dbSyncId.isEmpty()) return false;

    QVector<OutboxEntry> batch;
    db.query(
        u"SELECT id, table_name, record_id, op, payload_json, retry_count "
        "FROM sync_outbox WHERE status='PENDING' ORDER BY id ASC LIMIT 200;"_s,
        {}, [&](sqlite3_stmt* s) {
            OutboxEntry e;
            e.id = sqlite3_column_int64(s, 0);
            e.tableName = DatabaseManager::colText(s, 1);
            e.recordId = DatabaseManager::colText(s, 2);
            e.op = DatabaseManager::colText(s, 3);
            e.payloadJson = DatabaseManager::colText(s, 4);
            e.retryCount = DatabaseManager::colInt(s, 5);
            batch.append(e);
        });
    if (batch.isEmpty()) return true;

    QString err;
    const QString token = authClient_.getAccessToken(sa, *transport, &err);
    if (token.isEmpty()) {
        qWarning() << "[FirestoreSync] OAuth2 token error:" << err;
        for (const auto& e : batch) {
            db.execPrepared(u"UPDATE sync_outbox SET retry_count=retry_count+1, last_error=? WHERE id=?;"_s,
                            {err, static_cast<qint64>(e.id)});
        }
        return false;
    }

    const QByteArray payload =
        QJsonDocument(buildCommitPayload(sa.projectId, dbSyncId, batch)).toJson(QJsonDocument::Compact);
    const QString commitUrl =
        u"https://firestore.googleapis.com/v1/projects/%1/databases/(default)/documents:commit"_s.arg(sa.projectId);

    const HttpResponse resp = transport->postJson(commitUrl, payload, token);
    db.recordTxBytes(resp.txBytes);
    db.recordRxBytes(resp.rxBytes);

    if (resp.statusCode == 401) {
        authClient_.invalidateToken();
    }

    if (!resp.error.isEmpty() || resp.statusCode < 200 || resp.statusCode >= 300) {
        const QString httpErr = !resp.error.isEmpty()
                                    ? resp.error
                                    : u"Firestore HTTP %1: %2"_s.arg(resp.statusCode).arg(QString::fromUtf8(resp.body));
        qWarning() << "[FirestoreSync] Commit error:" << httpErr;
        for (const auto& e : batch) {
            db.execPrepared(u"UPDATE sync_outbox SET retry_count=retry_count+1, last_error=? WHERE id=?;"_s,
                            {httpErr, static_cast<qint64>(e.id)});
        }
        return false;
    }

    db.transaction([&]() -> database::DbResult {
        for (const auto& e : batch) {
            auto r = db.execPrepared(
                u"UPDATE sync_outbox SET status='SYNCED', last_error='', synced_at=datetime('now') WHERE id=?;"_s,
                {static_cast<qint64>(e.id)});
            if (!r.ok) return r;
        }
        return {true, {}};
    });
    return true;
}


} // namespace salaryreport::core::sync
