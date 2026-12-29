#include "database/DatabaseManager.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <sqlite3.h>

namespace salaryreport::database {

namespace {

bool isIgnoredSyncTable(const QString& tableName) {
    return tableName.isEmpty() || tableName == QLatin1String("sync_outbox") ||
           tableName == QLatin1String("schema_migrations") || tableName.startsWith(QLatin1String("sqlite_"));
}

} // namespace

DatabaseManager& DatabaseManager::instance() {
    static DatabaseManager inst;
    return inst;
}

DatabaseManager::~DatabaseManager() {
    close();
}

DbResult DatabaseManager::open(const QString& dbPath, const QString& passphrase) {
    QMutexLocker lock(&mutex_);
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }

    if (dbPath.trimmed().isEmpty()) {
        return {false, QStringLiteral("Path file SQLite tidak boleh kosong.")};
    }
    if (passphrase.isEmpty()) {
        return {false, QStringLiteral("Passphrase enkripsi SQLCipher tidak boleh kosong.")};
    }

    QDir().mkpath(QFileInfo(dbPath).absolutePath());

    sqlite3* handle = nullptr;
    const int rc = sqlite3_open_v2(dbPath.toUtf8().constData(), &handle,
                                   SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr);
    if (rc != SQLITE_OK || !handle) {
        const QString err = handle ? QString::fromUtf8(sqlite3_errmsg(handle)) : QStringLiteral("Gagal membuka SQLite.");
        if (handle) {
            sqlite3_close(handle);
        }
        return {false, err};
    }

    const QByteArray keyUtf8 = passphrase.toUtf8();
    if (sqlite3_key(handle, keyUtf8.constData(), keyUtf8.size()) != SQLITE_OK) {
        const QString err = QString::fromUtf8(sqlite3_errmsg(handle));
        sqlite3_close(handle);
        return {false, QStringLiteral("Gagal mengeset kunci SQLCipher: %1").arg(err)};
    }

    char* errMsg = nullptr;
    if (sqlite3_exec(handle, "SELECT count(*) FROM sqlite_master;", nullptr, nullptr, &errMsg) != SQLITE_OK) {
        const QString err = errMsg ? QString::fromUtf8(errMsg) : QStringLiteral("Passphrase salah atau file bukan SQLCipher.");
        if (errMsg) {
            sqlite3_free(errMsg);
        }
        sqlite3_close(handle);
        return {false, QStringLiteral("Gagal dekripsi database: %1").arg(err)};
    }

    sqlite3_exec(handle, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);
    sqlite3_exec(handle, "PRAGMA journal_mode = WAL;", nullptr, nullptr, nullptr);
    sqlite3_exec(handle, "PRAGMA busy_timeout = 5000;", nullptr, nullptr, nullptr);

    db_ = handle;
    dbPath_ = dbPath;
    passphrase_ = passphrase;
    pendingOutbox_.clear();
    hasOutboxMutation_ = false;
    sqlite3_update_hook(db_, reinterpret_cast<void (*)(void*, int, const char*, const char*, sqlite3_int64)>(
                                 &DatabaseManager::sqliteUpdateHook),
                        this);
    return {true, {}};
}

void DatabaseManager::setPostCommitHook(std::function<void()> hook) {
    QMutexLocker lock(&mutex_);
    postCommitHook_ = std::move(hook);
}

void DatabaseManager::sqliteUpdateHook(void* userData, int op, const char*, const char* tableName, qint64 rowid) {
    auto* self = static_cast<DatabaseManager*>(userData);
    if (!self || self->suppressOutboxHook_) return;
    const QString tbl = QString::fromUtf8(tableName ? tableName : "");
    if (tbl == QLatin1String("sync_outbox")) {
        self->hasOutboxMutation_ = true;
        return;
    }
    if (isIgnoredSyncTable(tbl)) return;
    if (op == SQLITE_INSERT || op == SQLITE_UPDATE) {
        self->pendingOutbox_.append({tbl, rowid});
    }
}

bool DatabaseManager::hasSyncOutboxTable() {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT 1 FROM sqlite_master WHERE type='table' AND name='sync_outbox' LIMIT 1;", -1,
                           &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    const bool exists = (sqlite3_step(stmt) == SQLITE_ROW);
    sqlite3_finalize(stmt);
    return exists;
}

void DatabaseManager::flushPendingOutbox() {
    if (!db_ || pendingOutbox_.isEmpty()) return;
    const auto events = std::move(pendingOutbox_);
    pendingOutbox_.clear();

    if (!hasSyncOutboxTable()) return;

    suppressOutboxHook_ = true;
    QSet<QString> seen;
    for (const auto& ev : events) {
        const QString dedupKey = QStringLiteral("%1:%2").arg(ev.tableName).arg(ev.rowid);
        if (seen.contains(dedupKey)) continue;
        seen.insert(dedupKey);

        const QString selectSql = QStringLiteral("SELECT * FROM \"%1\" WHERE rowid = ? LIMIT 1;").arg(ev.tableName);
        sqlite3_stmt* sel = nullptr;
        if (sqlite3_prepare_v2(db_, selectSql.toUtf8().constData(), -1, &sel, nullptr) != SQLITE_OK) {
            continue;
        }
        sqlite3_bind_int64(sel, 1, ev.rowid);
        if (sqlite3_step(sel) == SQLITE_ROW) {
            QJsonObject obj;
            const int cols = sqlite3_column_count(sel);
            for (int c = 0; c < cols; ++c) {
                const QString colName = QString::fromUtf8(sqlite3_column_name(sel, c));
                const int colType = sqlite3_column_type(sel, c);
                if (colType == SQLITE_NULL) {
                    obj.insert(colName, QJsonValue::Null);
                } else if (colType == SQLITE_INTEGER) {
                    obj.insert(colName, static_cast<qint64>(sqlite3_column_int64(sel, c)));
                } else if (colType == SQLITE_FLOAT) {
                    obj.insert(colName, sqlite3_column_double(sel, c));
                } else {
                    obj.insert(colName, colText(sel, c));
                }
            }

            QString recordId;
            if (ev.tableName == QLatin1String("accounts_role")) {
                recordId = QStringLiteral("%1_%2").arg(obj.value(QLatin1String("account_id")).toString(),
                                                       obj.value(QLatin1String("role_id")).toString());
            } else if (ev.tableName == QLatin1String("accounts_role_permissions")) {
                recordId = QStringLiteral("%1_%2").arg(obj.value(QLatin1String("role_id")).toString(),
                                                       obj.value(QLatin1String("permission_id")).toString());
            } else if (ev.tableName == QLatin1String("app_settings")) {
                recordId = obj.value(QLatin1String("key")).toString();
            } else {
                recordId = obj.value(QLatin1String("id")).toString();
            }
            if (recordId.isEmpty()) {
                recordId = QString::number(ev.rowid);
            }

            const QByteArray payloadUtf8 = QJsonDocument(obj).toJson(QJsonDocument::Compact);
            sqlite3_stmt* ins = nullptr;
            if (sqlite3_prepare_v2(db_,
                                   "INSERT INTO sync_outbox(table_name, record_id, op, payload_json) "
                                   "VALUES(?, ?, 'UPSERT', ?);",
                                   -1, &ins, nullptr) == SQLITE_OK) {
                const QByteArray tblUtf8 = ev.tableName.toUtf8();
                const QByteArray recUtf8 = recordId.toUtf8();
                sqlite3_bind_text(ins, 1, tblUtf8.constData(), tblUtf8.size(), SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 2, recUtf8.constData(), recUtf8.size(), SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 3, payloadUtf8.constData(), payloadUtf8.size(), SQLITE_TRANSIENT);
                sqlite3_step(ins);
                sqlite3_finalize(ins);
                hasOutboxMutation_ = true;
            }
        }
        sqlite3_finalize(sel);
    }
    suppressOutboxHook_ = false;
}

void DatabaseManager::close() {
    QMutexLocker lock(&mutex_);
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
    dbPath_.clear();
    passphrase_.clear();
}

bool DatabaseManager::isOpen() const {
    QMutexLocker lock(&mutex_);
    return db_ != nullptr;
}

DbResult DatabaseManager::exec(const QString& sql) {
    QMutexLocker lock(&mutex_);
    if (!db_) {
        return {false, QStringLiteral("Database belum dibuka.")};
    }
    const QByteArray sqlUtf8 = sql.toUtf8();
    txBytes_.fetch_add(static_cast<quint64>(sqlUtf8.size()), std::memory_order_relaxed);
    char* errMsg = nullptr;
    const int rc = sqlite3_exec(db_, sqlUtf8.constData(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        const QString err = errMsg ? QString::fromUtf8(errMsg) : QString::fromUtf8(sqlite3_errmsg(db_));
        if (errMsg) {
            sqlite3_free(errMsg);
        }
        return {false, err};
    }
    return {true, {}};
}

DbResult DatabaseManager::bindParams(sqlite3_stmt* stmt, const QVector<QVariant>& params) {
    for (int i = 0; i < params.size(); ++i) {
        const int idx = i + 1;
        const QVariant& v = params[i];
        int rc = SQLITE_OK;
        if (!v.isValid() || v.isNull()) {
            rc = sqlite3_bind_null(stmt, idx);
        } else if (v.typeId() == QMetaType::Bool) {
            rc = sqlite3_bind_int(stmt, idx, v.toBool() ? 1 : 0);
        } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::LongLong) {
            rc = sqlite3_bind_int64(stmt, idx, v.toLongLong());
            txBytes_.fetch_add(8, std::memory_order_relaxed);
        } else if (v.typeId() == QMetaType::Double) {
            rc = sqlite3_bind_double(stmt, idx, v.toDouble());
            txBytes_.fetch_add(8, std::memory_order_relaxed);
        } else {
            const QByteArray utf8 = v.toString().toUtf8();
            txBytes_.fetch_add(static_cast<quint64>(utf8.size()), std::memory_order_relaxed);
            rc = sqlite3_bind_text(stmt, idx, utf8.constData(), utf8.size(), SQLITE_TRANSIENT);
        }
        if (rc != SQLITE_OK) {
            return {false, QString::fromUtf8(sqlite3_errmsg(db_))};
        }
    }
    return {true, {}};
}

DbResult DatabaseManager::execPrepared(const QString& sql, const QVector<QVariant>& params) {
    QMutexLocker lock(&mutex_);
    if (!db_) {
        return {false, QStringLiteral("Database belum dibuka.")};
    }
    const QByteArray sqlUtf8 = sql.toUtf8();
    txBytes_.fetch_add(static_cast<quint64>(sqlUtf8.size()), std::memory_order_relaxed);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sqlUtf8.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        return {false, QString::fromUtf8(sqlite3_errmsg(db_))};
    }
    const auto bindRes = bindParams(stmt, params);
    if (!bindRes.ok) {
        sqlite3_finalize(stmt);
        return bindRes;
    }
    const int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        return {false, QString::fromUtf8(sqlite3_errmsg(db_))};
    }
    if (txDepth_ == 0) {
        flushPendingOutbox();
        if (hasOutboxMutation_) {
            hasOutboxMutation_ = false;
            if (postCommitHook_) postCommitHook_();
        }
    }
    return {true, {}};
}

bool DatabaseManager::query(const QString& sql, const QVector<QVariant>& params,
                            const std::function<void(sqlite3_stmt*)>& rowCallback, QString* errorOut) {
    QMutexLocker lock(&mutex_);
    if (!db_) {
        if (errorOut) *errorOut = QStringLiteral("Database belum dibuka.");
        return false;
    }
    const QByteArray sqlUtf8 = sql.toUtf8();
    txBytes_.fetch_add(static_cast<quint64>(sqlUtf8.size()), std::memory_order_relaxed);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sqlUtf8.constData(), -1, &stmt, nullptr) != SQLITE_OK) {
        if (errorOut) *errorOut = QString::fromUtf8(sqlite3_errmsg(db_));
        return false;
    }
    const auto bindRes = bindParams(stmt, params);
    if (!bindRes.ok) {
        if (errorOut) *errorOut = bindRes.error;
        sqlite3_finalize(stmt);
        return false;
    }
    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        const int cols = sqlite3_column_count(stmt);
        quint64 rowBytes = 16;
        for (int c = 0; c < cols; ++c) {
            rowBytes += static_cast<quint64>(qMax(4, sqlite3_column_bytes(stmt, c)));
        }
        rxBytes_.fetch_add(rowBytes, std::memory_order_relaxed);
        rowCallback(stmt);
    }
    const bool ok = (rc == SQLITE_DONE);
    if (!ok && errorOut) {
        *errorOut = QString::fromUtf8(sqlite3_errmsg(db_));
    }
    sqlite3_finalize(stmt);
    return ok;
}

DbResult DatabaseManager::transaction(const std::function<DbResult()>& fn) {
    QMutexLocker lock(&mutex_);
    if (!db_) {
        return {false, QStringLiteral("Database belum dibuka.")};
    }

    const bool isOuter = (txDepth_ == 0);
    const QString spName = QStringLiteral("sp_tx_%1").arg(txDepth_);
    const QString beginSql = isOuter ? QStringLiteral("BEGIN IMMEDIATE TRANSACTION;")
                                     : QStringLiteral("SAVEPOINT %1;").arg(spName);
    const auto beginRes = exec(beginSql);
    if (!beginRes.ok) {
        return beginRes;
    }
    ++txDepth_;

    auto doRollback = [&]() {
        --txDepth_;
        if (isOuter) {
            pendingOutbox_.clear();
            hasOutboxMutation_ = false;
            exec(QStringLiteral("ROLLBACK;"));
        } else {
            exec(QStringLiteral("ROLLBACK TO SAVEPOINT %1;").arg(spName));
            exec(QStringLiteral("RELEASE SAVEPOINT %1;").arg(spName));
        }
    };

    DbResult res{false, {}};
    try {
        res = fn();
    } catch (const std::exception& e) {
        doRollback();
        return {false, QString::fromUtf8(e.what())};
    } catch (...) {
        doRollback();
        return {false, QStringLiteral("Exception tidak dikenal di dalam transaksi.")};
    }

    if (!res.ok) {
        doRollback();
        return res;
    }

    --txDepth_;
    if (isOuter) {
        flushPendingOutbox();
    }
    const QString commitSql = isOuter ? QStringLiteral("COMMIT;")
                                      : QStringLiteral("RELEASE SAVEPOINT %1;").arg(spName);
    const auto commitRes = exec(commitSql);
    if (!commitRes.ok) {
        if (isOuter) {
            pendingOutbox_.clear();
            hasOutboxMutation_ = false;
            exec(QStringLiteral("ROLLBACK;"));
        } else {
            exec(QStringLiteral("ROLLBACK TO SAVEPOINT %1;").arg(spName));
            exec(QStringLiteral("RELEASE SAVEPOINT %1;").arg(spName));
        }
        return commitRes;
    }
    if (isOuter && hasOutboxMutation_) {
        hasOutboxMutation_ = false;
        if (postCommitHook_) postCommitHook_();
    }
    return {true, {}};
}

DbResult DatabaseManager::runWithoutOutbox(const std::function<DbResult()>& fn) {
    QMutexLocker lock(&mutex_);
    if (!db_) return {false, QStringLiteral("Database belum dibuka.")};

    qint64 maxOutboxId = 0;
    if (hasSyncOutboxTable()) {
        query(QStringLiteral("SELECT COALESCE(MAX(id), 0) FROM sync_outbox;"), {},
              [&](sqlite3_stmt* s) { maxOutboxId = sqlite3_column_int64(s, 0); });
    }

    const bool prevSuppress = suppressOutboxHook_;
    suppressOutboxHook_ = true;
    const DbResult res = transaction([&]() -> DbResult {
        const DbResult inner = fn();
        if (!inner.ok) return inner;
        if (hasSyncOutboxTable()) {
            // Remove any rows inserted by AFTER DELETE triggers during remote pull
            execPrepared(QStringLiteral("DELETE FROM sync_outbox WHERE id > ?;"), {maxOutboxId});
        }
        return {true, {}};
    });
    pendingOutbox_.clear();
    hasOutboxMutation_ = false;
    suppressOutboxHook_ = prevSuppress;
    return res;
}

QString DatabaseManager::colText(sqlite3_stmt* stmt, int col) {
    const unsigned char* txt = sqlite3_column_text(stmt, col);
    return txt ? QString::fromUtf8(reinterpret_cast<const char*>(txt)) : QString();
}

int DatabaseManager::colInt(sqlite3_stmt* stmt, int col) {
    return sqlite3_column_int(stmt, col);
}

double DatabaseManager::colDouble(sqlite3_stmt* stmt, int col) {
    return sqlite3_column_double(stmt, col);
}

} // namespace salaryreport::database
