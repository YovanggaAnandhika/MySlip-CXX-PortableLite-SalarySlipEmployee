#include "core/sync/FirestoreSyncEngine.h"

#include "database/DatabaseManager.h"

#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QMutexLocker>
#include <QSet>
#include <QUrl>
#include <QVariantMap>
#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::core::sync {

namespace {
bool isLocalRowDifferent(DatabaseManager& db, const QString& tbl, const QString& recId, const QVariantMap& fields);
}

QVariantMap FirestoreSyncEngine::fromFirestoreFields(const QJsonObject& fieldsObj) {
    QVariantMap out;
    for (auto it = fieldsObj.constBegin(); it != fieldsObj.constEnd(); ++it) {
        const QJsonObject valObj = it.value().toObject();
        if (valObj.contains(u"nullValue"_s)) {
            out.insert(it.key(), QVariant());
        } else if (valObj.contains(u"booleanValue"_s)) {
            out.insert(it.key(), valObj.value(u"booleanValue"_s).toBool() ? 1 : 0);
        } else if (valObj.contains(u"integerValue"_s)) {
            out.insert(it.key(), valObj.value(u"integerValue"_s).toString().toLongLong());
        } else if (valObj.contains(u"doubleValue"_s)) {
            out.insert(it.key(), valObj.value(u"doubleValue"_s).toDouble());
        } else if (valObj.contains(u"stringValue"_s)) {
            out.insert(it.key(), valObj.value(u"stringValue"_s).toString());
        } else if (valObj.contains(u"timestampValue"_s)) {
            out.insert(it.key(), valObj.value(u"timestampValue"_s).toString());
        }
    }
    return out;
}

bool FirestoreSyncEngine::pullOnce() {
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
    if (!sa.isConfigured() || !transport) return false;

    const QString dbSyncId = ensureDbSyncId();
    if (dbSyncId.isEmpty()) return false;

    QString err;
    const QString token = authClient_.getAccessToken(sa, *transport, &err);
    if (token.isEmpty()) return false;

    // Verify remote DB metadata matches same app and DB filename
    const QString baseDocUrl =
        u"https://firestore.googleapis.com/v1/projects/%1/databases/(default)/documents/databases/%2"_s.arg(
            sa.projectId, dbSyncId);
    const HttpResponse metaResp = transport->getJson(baseDocUrl, token);
    db.recordRxBytes(metaResp.rxBytes);
    if (metaResp.statusCode == 404) return true; // Not yet initialized remotely
    if (!metaResp.error.isEmpty() || metaResp.statusCode < 200 || metaResp.statusCode >= 300) return false;

    const QJsonObject metaFields =
        QJsonDocument::fromJson(metaResp.body).object().value(u"fields"_s).toObject();
    const QVariantMap meta = fromFirestoreFields(metaFields);
    const QString remoteTarget = meta.value(u"app_target"_s).toString();
    const QString remoteFilename = meta.value(u"db_filename"_s).toString();
    const QString localFilename = QFileInfo(db.dbPath()).fileName();
    if ((!remoteTarget.isEmpty() && remoteTarget != QStringLiteral(SALARYREPORT_APP_TARGET)) ||
        (!remoteFilename.isEmpty() && !localFilename.isEmpty() && remoteFilename != localFilename)) {
        qWarning() << "[FirestoreSync] Skip pull: app_target/db_filename tidak cocok:" << remoteTarget << remoteFilename
                   << "vs" << localFilename;
        return false;
    }

    static const char* kPullTables[] = {
        "corporations",
        "branches",
        "accounts_departments",
        "accounts_divisions",
        "accounts_job_titles",
        "accounts_permissions_role",
        "accounts",
        "accounts_role",
        "accounts_permissions_lists",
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

    struct RemoteDoc {
        QString recordId;
        QVariantMap fields;
    };

    bool anyLocalChange = false;
    for (const char* tblRaw : kPullTables) {
        const QString tbl = QString::fromLatin1(tblRaw);
        QVector<RemoteDoc> docs;
        QSet<QString> remoteIds;
        QString pageToken;

        bool skipDeleteCheck = false;
        do {
            QString listUrl = u"%1/%2?pageSize=300"_s.arg(baseDocUrl, tbl);
            if (!pageToken.isEmpty()) {
                listUrl += u"&pageToken=%1"_s.arg(QString::fromUtf8(QUrl::toPercentEncoding(pageToken)));
            }
            const HttpResponse lr = transport->getJson(listUrl, token);
            db.recordRxBytes(lr.rxBytes);
            if (lr.statusCode == 404) {
                skipDeleteCheck = true;
                break;
            }
            if (!lr.error.isEmpty() || lr.statusCode < 200 || lr.statusCode >= 300) return false;

            const QJsonObject rootObj = QJsonDocument::fromJson(lr.body).object();
            const QJsonArray docArr = rootObj.value(u"documents"_s).toArray();
            for (const auto& dv : docArr) {
                const QJsonObject dObj = dv.toObject();
                const QString fullName = dObj.value(u"name"_s).toString();
                const QString recId = fullName.section(QLatin1Char('/'), -1);
                if (recId.isEmpty()) continue;
                remoteIds.insert(recId);
                docs.append({recId, fromFirestoreFields(dObj.value(u"fields"_s).toObject())});
            }
            pageToken = rootObj.value(u"nextPageToken"_s).toString();
        } while (!pageToken.isEmpty());

        db.runWithoutOutbox([&]() -> database::DbResult {
            QStringList tableCols;
            db.query(u"PRAGMA table_info(\"%1\");"_s.arg(tbl), {},
                     [&](sqlite3_stmt* s) { tableCols.append(DatabaseManager::colText(s, 1)); });
            if (tableCols.isEmpty()) return {true, {}};

            QSet<QString> pendingIds;
            db.query(u"SELECT record_id FROM sync_outbox WHERE table_name=? AND status='PENDING';"_s, {tbl},
                     [&](sqlite3_stmt* s) { pendingIds.insert(DatabaseManager::colText(s, 0)); });

            for (const auto& doc : docs) {
                if (pendingIds.contains(doc.recordId)) continue;
                QStringList cols;
                QStringList placeholders;
                QStringList updateSets;
                QVector<QVariant> params;
                for (const QString& col : tableCols) {
                    if (doc.fields.contains(col)) {
                        const QString qCol = u"\"%1\""_s.arg(col);
                        cols.append(qCol);
                        placeholders.append(u"?"_s);
                        updateSets.append(u"%1=excluded.%1"_s.arg(qCol));
                        params.append(doc.fields.value(col));
                    }
                }
                if (cols.isEmpty()) continue;

                // Use ON CONFLICT DO UPDATE (never INSERT OR REPLACE, which triggers ON DELETE CASCADE!)
                QString conflictTarget = u"(\"id\")"_s;
                if (tbl == u"accounts_role"_s) {
                    conflictTarget = u"(\"account_id\", \"role_id\")"_s;
                } else if (tbl == u"accounts_role_permissions"_s) {
                    conflictTarget = u"(\"role_id\", \"permission_id\")"_s;
                } else if (tbl == u"app_settings"_s) {
                    conflictTarget = u"(\"key\")"_s;
                }

                const QString sql = u"INSERT INTO \"%1\"(%2) VALUES(%3) ON CONFLICT%4 DO UPDATE SET %5;"_s.arg(
                    tbl, cols.join(u", "_s), placeholders.join(u", "_s), conflictTarget, updateSets.join(u", "_s));
                if (!isLocalRowDifferent(db, tbl, doc.recordId, doc.fields)) continue;

                auto r = db.execPrepared(sql, params);
                if (!r.ok) return r;
                anyLocalChange = true;
            }

            // Delete local rows that were previously synced but removed in Firestore
            if (skipDeleteCheck) return {true, {}};
            QStringList syncedLocalIds;
            db.query(u"SELECT DISTINCT record_id FROM sync_outbox WHERE table_name=? AND status='SYNCED';"_s, {tbl},
                     [&](sqlite3_stmt* s) { syncedLocalIds.append(DatabaseManager::colText(s, 0)); });
            for (const QString& sid : syncedLocalIds) {
                if (remoteIds.contains(sid) || pendingIds.contains(sid)) continue;
                if (tbl == u"app_settings"_s && (sid == u"db_sync_id"_s || sid == u"initial_setup_done"_s)) continue;
                if (tbl == u"accounts_role"_s) {
                    const int sep = sid.indexOf(QLatin1Char('_'));
                    if (sep > 0) {
                        db.execPrepared(u"DELETE FROM accounts_role WHERE account_id=? AND role_id=?;"_s,
                                        {sid.left(sep), sid.mid(sep + 1)});
                        anyLocalChange = true;
                    }
                } else if (tbl == u"accounts_role_permissions"_s) {
                    const int sep = sid.indexOf(QLatin1Char('_'));
                    if (sep > 0) {
                        db.execPrepared(u"DELETE FROM accounts_role_permissions WHERE role_id=? AND permission_id=?;"_s,
                                        {sid.left(sep), sid.mid(sep + 1)});
                        anyLocalChange = true;
                    }
                } else if (tbl == u"app_settings"_s) {
                    db.execPrepared(u"DELETE FROM app_settings WHERE key=?;"_s, {sid});
                    anyLocalChange = true;
                } else {
                    db.execPrepared(u"DELETE FROM \"%1\" WHERE id=?;"_s.arg(tbl), {sid});
                    anyLocalChange = true;
                }
            }
            return {true, {}};
        });
    }
    if (anyLocalChange) {
        emit remoteChangesApplied();
    }
    return true;
}

namespace {

const char* kListenTables[] = {
    "corporations",
    "branches",
    "accounts_departments",
    "accounts_divisions",
    "accounts_job_titles",
    "accounts_permissions_role",
    "accounts",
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

QVector<QByteArray> extractCompleteJsonObjects(QByteArray& buffer) {
    QVector<QByteArray> objects;
    int depth = 0;
    int objStart = -1;
    bool inString = false;
    bool escaped = false;
    int consumedUpTo = 0;

    for (int i = 0; i < buffer.size(); ++i) {
        const char ch = buffer.at(i);
        if (inString) {
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                inString = false;
            }
            continue;
        }
        if (ch == '"') {
            inString = true;
        } else if (ch == '{') {
            if (depth == 0) objStart = i;
            ++depth;
        } else if (ch == '}') {
            --depth;
            if (depth == 0 && objStart >= 0) {
                objects.append(buffer.mid(objStart, i - objStart + 1));
                objStart = -1;
                consumedUpTo = i + 1;
            } else if (depth < 0) {
                depth = 0;
            }
        }
    }
    if (consumedUpTo > 0) {
        buffer.remove(0, consumedUpTo);
    }
    return objects;
}

bool isAllowedListenTable(const QString& tbl) {
    for (const char* allowed : kListenTables) {
        if (tbl == QLatin1String(allowed)) return true;
    }
    return false;
}

bool isLocalRowDifferent(DatabaseManager& db, const QString& tbl, const QString& recId, const QVariantMap& fields) {
    if (tbl == u"accounts_role"_s || tbl == u"accounts_role_permissions"_s || tbl == u"app_settings"_s) {
        return true;
    }
    bool differs = true;
    db.query(u"SELECT * FROM \"%1\" WHERE id=? LIMIT 1;"_s.arg(tbl), {recId}, [&](sqlite3_stmt* s) {
        differs = false;
        const int sc = sqlite3_column_count(s);
        for (int c = 0; c < sc; ++c) {
            const QString cn = QString::fromUtf8(sqlite3_column_name(s, c));
            if (!fields.contains(cn)) continue;
            const QVariant rv = fields.value(cn);
            const int ct = sqlite3_column_type(s, c);
            if (ct == SQLITE_NULL) {
                if (!rv.isNull() && rv.isValid()) {
                    differs = true;
                    break;
                }
            } else if (ct == SQLITE_INTEGER) {
                if (rv.toLongLong() != sqlite3_column_int64(s, c)) {
                    differs = true;
                    break;
                }
            } else if (ct == SQLITE_FLOAT) {
                if (rv.toDouble() != sqlite3_column_double(s, c)) {
                    differs = true;
                    break;
                }
            } else {
                if (rv.toString() != DatabaseManager::colText(s, c)) {
                    differs = true;
                    break;
                }
            }
        }
    });
    return differs;
}

} // namespace

QByteArray FirestoreSyncEngine::buildListenPayload(const QString& projectId, const QString& dbSyncId,
                                                   const QString& resumeToken) {
    const QString parent =
        u"projects/%1/databases/(default)/documents/databases/%2"_s.arg(projectId, dbSyncId);
    QJsonArray requests;
    int targetId = 1;
    for (const char* tblRaw : kListenTables) {
        QJsonObject target{
            {u"targetId"_s, targetId++},
            {u"query"_s,
             QJsonObject{
                 {u"parent"_s, parent},
                 {u"structuredQuery"_s,
                  QJsonObject{{u"from"_s, QJsonArray{QJsonObject{{u"collectionId"_s, QString::fromLatin1(tblRaw)}}}}}},
             }},
        };
        if (!resumeToken.isEmpty()) {
            target.insert(u"resumeToken"_s, resumeToken);
        }
        requests.append(QJsonObject{{u"addTarget"_s, target}});
    }
    return QJsonDocument(requests).toJson(QJsonDocument::Compact);
}

bool FirestoreSyncEngine::applyListenResponse(const QJsonObject& respObj) {
    auto& db = DatabaseManager::instance();
    if (!db.isOpen()) return false;

    const QString dbSyncId = ensureDbSyncId();
    if (dbSyncId.isEmpty()) return false;

    if (respObj.contains(u"targetChange"_s)) {
        const auto tc = respObj.value(u"targetChange"_s).toObject();
        const QString rt = tc.value(u"resumeToken"_s).toString();
        if (!rt.isEmpty()) {
            db.runWithoutOutbox([&]() -> database::DbResult {
                return db.execPrepared(
                    u"INSERT INTO app_settings(key, value, updated_at) VALUES('sync_resume_token', ?, datetime('now')) "
                    "ON CONFLICT(key) DO UPDATE SET value=excluded.value, updated_at=excluded.updated_at;"_s,
                    {rt});
            });
        }
        return false;
    }

    auto parseDocPath = [&](const QString& fullName, QString& outTable, QString& outRecId) -> bool {
        const QString marker = u"/documents/databases/%1/"_s.arg(dbSyncId);
        const int idx = fullName.indexOf(marker);
        if (idx < 0) return false;
        const QString rel = fullName.mid(idx + marker.size());
        const int slash = rel.indexOf(QLatin1Char('/'));
        if (slash <= 0) return false;
        outTable = rel.left(slash);
        outRecId = rel.mid(slash + 1);
        return isAllowedListenTable(outTable) && !outRecId.isEmpty();
    };

    bool changed = false;
    if (respObj.contains(u"documentChange"_s)) {
        const auto dc = respObj.value(u"documentChange"_s).toObject();
        const auto doc = dc.value(u"document"_s).toObject();
        QString tbl, recId;
        if (!parseDocPath(doc.value(u"name"_s).toString(), tbl, recId)) return false;

        const QVariantMap fields = fromFirestoreFields(doc.value(u"fields"_s).toObject());
        db.runWithoutOutbox([&]() -> database::DbResult {
            int isPending = 0;
            db.query(u"SELECT 1 FROM sync_outbox WHERE table_name=? AND record_id=? AND status='PENDING' LIMIT 1;"_s,
                     {tbl, recId}, [&](sqlite3_stmt*) { isPending = 1; });
            if (isPending) return {true, {}};

            QStringList tableCols;
            db.query(u"PRAGMA table_info(\"%1\");"_s.arg(tbl), {},
                     [&](sqlite3_stmt* s) { tableCols.append(DatabaseManager::colText(s, 1)); });
            QStringList cols, placeholders, updateSets;
            QVector<QVariant> params;
            for (const QString& col : tableCols) {
                if (fields.contains(col)) {
                    const QString qCol = u"\"%1\""_s.arg(col);
                    cols.append(qCol);
                    placeholders.append(u"?"_s);
                    updateSets.append(u"%1=excluded.%1"_s.arg(qCol));
                    params.append(fields.value(col));
                }
            }
            if (cols.isEmpty()) return {true, {}};

            QString conflictTarget = u"(\"id\")"_s;
            if (tbl == u"accounts_role"_s) conflictTarget = u"(\"account_id\", \"role_id\")"_s;
            else if (tbl == u"accounts_role_permissions"_s) conflictTarget = u"(\"role_id\", \"permission_id\")"_s;
            else if (tbl == u"app_settings"_s) conflictTarget = u"(\"key\")"_s;

            if (!isLocalRowDifferent(db, tbl, recId, fields)) return {true, {}};
            const QString sql = u"INSERT INTO \"%1\"(%2) VALUES(%3) ON CONFLICT%4 DO UPDATE SET %5;"_s.arg(
                tbl, cols.join(u", "_s), placeholders.join(u", "_s), conflictTarget, updateSets.join(u", "_s));
            auto r = db.execPrepared(sql, params);
            if (r.ok) changed = true;
            return r;
        });
    } else if (respObj.contains(u"documentDelete"_s) || respObj.contains(u"documentRemove"_s)) {
        const auto dd = respObj.contains(u"documentDelete"_s) ? respObj.value(u"documentDelete"_s).toObject()
                                                             : respObj.value(u"documentRemove"_s).toObject();
        QString tbl, recId;
        if (!parseDocPath(dd.value(u"document"_s).toString(), tbl, recId)) return false;
        if (tbl == u"app_settings"_s && (recId == u"db_sync_id"_s || recId == u"initial_setup_done"_s)) return false;

        db.runWithoutOutbox([&]() -> database::DbResult {
            int isPending = 0;
            db.query(u"SELECT 1 FROM sync_outbox WHERE table_name=? AND record_id=? AND status='PENDING' LIMIT 1;"_s,
                     {tbl, recId}, [&](sqlite3_stmt*) { isPending = 1; });
            if (isPending) return {true, {}};

            database::DbResult r{true, {}};
            if (tbl == u"accounts_role"_s) {
                const int sep = recId.indexOf(QLatin1Char('_'));
                if (sep > 0) {
                    r = db.execPrepared(u"DELETE FROM accounts_role WHERE account_id=? AND role_id=?;"_s,
                                        {recId.left(sep), recId.mid(sep + 1)});
                }
            } else if (tbl == u"accounts_role_permissions"_s) {
                const int sep = recId.indexOf(QLatin1Char('_'));
                if (sep > 0) {
                    r = db.execPrepared(u"DELETE FROM accounts_role_permissions WHERE role_id=? AND permission_id=?;"_s,
                                        {recId.left(sep), recId.mid(sep + 1)});
                }
            } else if (tbl == u"app_settings"_s) {
                r = db.execPrepared(u"DELETE FROM app_settings WHERE key=?;"_s, {recId});
            } else {
                r = db.execPrepared(u"DELETE FROM \"%1\" WHERE id=?;"_s.arg(tbl), {recId});
            }
            if (r.ok) changed = true;
            return r;
        });
    }

    if (changed) emit remoteChangesApplied();
    return changed;
}

void FirestoreSyncEngine::listenLoop() {
    int consecutiveFailures = 0;
    while (running_.load(std::memory_order_acquire)) {
        auto& db = DatabaseManager::instance();
        if (!db.isOpen()) {
            QMutexLocker lock(&mutex_);
            if (!running_.load(std::memory_order_acquire)) break;
            wakeCond_.wait(&mutex_, 1000UL);
            continue;
        }

        FirestoreServiceAccount sa;
        IFirestoreTransport* transport = nullptr;
        {
            QMutexLocker lock(&mutex_);
            if (!serviceAccount_.isConfigured()) serviceAccount_ = FirestoreConfig::loadEmbedded();
            sa = serviceAccount_;
            transport = transport_.get();
        }
        if (!sa.isConfigured() || !transport) {
            QMutexLocker lock(&mutex_);
            if (!running_.load(std::memory_order_acquire)) break;
            wakeCond_.wait(&mutex_, 5000UL);
            continue;
        }

        const QString dbSyncId = ensureDbSyncId();
        QString err;
        const QString token = authClient_.getAccessToken(sa, *transport, &err);
        if (token.isEmpty()) {
            ++consecutiveFailures;
            const unsigned long waitMs = static_cast<unsigned long>(computeBackoffMs(consecutiveFailures));
            QMutexLocker lock(&mutex_);
            if (!running_.load(std::memory_order_acquire)) break;
            wakeCond_.wait(&mutex_, waitMs);
            continue;
        }

        QString resumeToken;
        db.query(u"SELECT value FROM app_settings WHERE key='sync_resume_token' LIMIT 1;"_s, {},
                 [&](sqlite3_stmt* s) { resumeToken = DatabaseManager::colText(s, 0); });

        const QString listenUrl =
            u"https://firestore.googleapis.com/v1/projects/%1/databases/(default)/documents:listen"
            "?database=projects/%1/databases/(default)"_s.arg(sa.projectId);
        const QByteArray body = buildListenPayload(sa.projectId, dbSyncId, resumeToken);

        QByteArray streamBuf;
        const HttpResponse resp = transport->streamPostJson(
            listenUrl, body, token,
            [this, &streamBuf](const QByteArray& chunk) -> bool {
                streamBuf.append(chunk);
                const auto objs = extractCompleteJsonObjects(streamBuf);
                for (const QByteArray& rawObj : objs) {
                    const auto doc = QJsonDocument::fromJson(rawObj);
                    if (doc.isObject()) {
                        applyListenResponse(doc.object());
                    }
                }
                return running_.load(std::memory_order_acquire);
            },
            running_);

        db.recordTxBytes(resp.txBytes);
        db.recordRxBytes(resp.rxBytes);
        if (resp.statusCode == 401) authClient_.invalidateToken();

        if (!running_.load(std::memory_order_acquire)) break;
        if (resp.statusCode >= 200 && resp.statusCode < 300) {
            consecutiveFailures = 0;
        } else {
            ++consecutiveFailures;
            qWarning() << "[FirestoreListen] Stream closed:" << resp.statusCode << resp.error << resp.body;
        }

        const unsigned long waitMs =
            (consecutiveFailures > 0) ? static_cast<unsigned long>(computeBackoffMs(consecutiveFailures)) : 1000UL;
        QMutexLocker lock(&mutex_);
        if (!running_.load(std::memory_order_acquire)) break;
        wakeCond_.wait(&mutex_, waitMs);
    }
}

} // namespace salaryreport::core::sync
