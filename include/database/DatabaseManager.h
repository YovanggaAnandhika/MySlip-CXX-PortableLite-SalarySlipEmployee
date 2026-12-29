#pragma once

#include <QMutex>
#include <QRecursiveMutex>
#include <QString>
#include <QVariant>
#include <QVector>
#include <atomic>
#include <functional>

struct sqlite3;
struct sqlite3_stmt;

namespace salaryreport::database {

struct DbResult {
    bool ok{false};
    QString error;
};

class DatabaseManager {
public:
    static DatabaseManager& instance();

    DbResult open(const QString& dbPath, const QString& passphrase);
    void close();
    bool isOpen() const;

    QString dbPath() const { return dbPath_; }
    QString passphrase() const { return passphrase_; }

    DbResult exec(const QString& sql);
    DbResult execPrepared(const QString& sql, const QVector<QVariant>& params);

    bool query(const QString& sql, const QVector<QVariant>& params,
               const std::function<void(sqlite3_stmt*)>& rowCallback, QString* errorOut = nullptr);

    DbResult transaction(const std::function<DbResult()>& fn);
    DbResult runWithoutOutbox(const std::function<DbResult()>& fn);

    static QString colText(sqlite3_stmt* stmt, int col);
    static int colInt(sqlite3_stmt* stmt, int col);
    static double colDouble(sqlite3_stmt* stmt, int col);

    static void appendTenantFilter(QString& sql, QVector<QVariant>& params, const QString& alias,
                                   const QString& corpId, const QString& branchId) {
        const QString prefix = alias.isEmpty() ? QString() : (alias + QLatin1Char('.'));
        if (!corpId.trimmed().isEmpty()) {
            sql += QStringLiteral(" AND %1corporation_id = ?").arg(prefix);
            params.append(corpId.trimmed());
        }
        if (!branchId.trimmed().isEmpty()) {
            sql += QStringLiteral(" AND %1branch_id = ?").arg(prefix);
            params.append(branchId.trimmed());
        }
    }

    void recordTxBytes(quint64 bytes) { txBytes_.fetch_add(bytes, std::memory_order_relaxed); }
    void recordRxBytes(quint64 bytes) { rxBytes_.fetch_add(bytes, std::memory_order_relaxed); }
    quint64 txBytes() const { return txBytes_.load(std::memory_order_relaxed); }
    quint64 rxBytes() const { return rxBytes_.load(std::memory_order_relaxed); }
    void setPostCommitHook(std::function<void()> hook);

private:
    struct PendingOutboxEvent {
        QString tableName;
        qint64 rowid{0};
    };

    DatabaseManager() = default;
    ~DatabaseManager();

    DbResult bindParams(sqlite3_stmt* stmt, const QVector<QVariant>& params);
    void flushPendingOutbox();
    bool hasSyncOutboxTable();
    static void sqliteUpdateHook(void* userData, int op, const char* dbName, const char* tableName, qint64 rowid);

    mutable QRecursiveMutex mutex_;
    sqlite3* db_{nullptr};
    int txDepth_{0};
    bool suppressOutboxHook_{false};
    bool hasOutboxMutation_{false};
    QVector<PendingOutboxEvent> pendingOutbox_;
    std::function<void()> postCommitHook_;
    QString dbPath_;
    QString passphrase_;
    std::atomic<quint64> txBytes_{0};
    std::atomic<quint64> rxBytes_{0};
};

} // namespace salaryreport::database
