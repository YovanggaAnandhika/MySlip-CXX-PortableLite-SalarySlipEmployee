#pragma once

#include <QMutex>
#include <QString>
#include <QVariant>
#include <QVector>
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

    static QString colText(sqlite3_stmt* stmt, int col);
    static int colInt(sqlite3_stmt* stmt, int col);
    static double colDouble(sqlite3_stmt* stmt, int col);

private:
    DatabaseManager() = default;
    ~DatabaseManager();

    DbResult bindParams(sqlite3_stmt* stmt, const QVector<QVariant>& params);

    mutable QMutex mutex_;
    sqlite3* db_{nullptr};
    QString dbPath_;
    QString passphrase_;
};

} // namespace salaryreport::database
