#include "database/DatabaseManager.h"

#include <QDir>
#include <QFileInfo>
#include <sqlite3.h>

namespace salaryreport::database {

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
    return {true, {}};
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
    const QString commitSql = isOuter ? QStringLiteral("COMMIT;")
                                      : QStringLiteral("RELEASE SAVEPOINT %1;").arg(spName);
    const auto commitRes = exec(commitSql);
    if (!commitRes.ok) {
        if (isOuter) {
            exec(QStringLiteral("ROLLBACK;"));
        } else {
            exec(QStringLiteral("ROLLBACK TO SAVEPOINT %1;").arg(spName));
            exec(QStringLiteral("RELEASE SAVEPOINT %1;").arg(spName));
        }
        return commitRes;
    }
    return {true, {}};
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
