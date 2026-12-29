#include "modules/common/LookupRepository.h"

#include "database/DatabaseManager.h"

#include <QSet>
#include <sqlite3.h>

using namespace Qt::StringLiterals;
using salaryreport::database::DatabaseManager;

namespace salaryreport::modules::common {

namespace {
QStringList uniqueNonEmpty(const QStringList& raw) {
    QSet<QString> seen;
    QStringList out;
    for (const QString& s : raw) {
        const QString t = s.trimmed();
        if (!t.isEmpty() && !seen.contains(t)) {
            seen.insert(t);
            out.append(t);
        }
    }
    return out;
}

QHash<QString, QString> resolveIdNameTable(const QString& table, const QStringList& rawIds) {
    QHash<QString, QString> map;
    const QStringList ids = uniqueNonEmpty(rawIds);
    if (ids.isEmpty()) return map;

    QStringList placeholders;
    QVector<QVariant> params;
    placeholders.reserve(ids.size());
    params.reserve(ids.size());
    for (const QString& id : ids) {
        placeholders.append(u"?"_s);
        params.append(id);
    }

    const QString sql = u"SELECT id, name FROM %1 WHERE id IN (%2);"_s.arg(table, placeholders.join(QLatin1Char(',')));
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        map.insert(DatabaseManager::colText(s, 0), DatabaseManager::colText(s, 1));
    });
    return map;
}
} // namespace

QHash<QString, QString> LookupRepository::resolveCorporationNames(const QStringList& ids) const {
    return resolveIdNameTable(u"corporations"_s, ids);
}

QHash<QString, QString> LookupRepository::resolveBranchNames(const QStringList& ids) const {
    return resolveIdNameTable(u"branches"_s, ids);
}

QHash<QString, QString> LookupRepository::resolveDepartmentNames(const QStringList& ids) const {
    return resolveIdNameTable(u"accounts_departments"_s, ids);
}

QHash<QString, QString> LookupRepository::resolveDivisionNames(const QStringList& ids) const {
    return resolveIdNameTable(u"accounts_divisions"_s, ids);
}

QHash<QString, QString> LookupRepository::resolveJobTitleNames(const QStringList& ids) const {
    return resolveIdNameTable(u"accounts_job_titles"_s, ids);
}

QHash<QString, AccountSummary> LookupRepository::resolveAccountSummaries(const QStringList& rawIds) const {
    QHash<QString, AccountSummary> map;
    const QStringList ids = uniqueNonEmpty(rawIds);
    if (ids.isEmpty()) return map;

    QStringList placeholders;
    QVector<QVariant> params;
    for (const QString& id : ids) {
        placeholders.append(u"?"_s);
        params.append(id);
    }

    const QString sql = u"SELECT id, employee_code, full_name, username FROM accounts WHERE id IN (%1);"_s.arg(
        placeholders.join(QLatin1Char(',')));
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        AccountSummary a;
        a.employeeCode = DatabaseManager::colText(s, 1);
        a.fullName = DatabaseManager::colText(s, 2);
        a.username = DatabaseManager::colText(s, 3);
        map.insert(DatabaseManager::colText(s, 0), a);
    });
    return map;
}

QHash<QString, RoleSummary> LookupRepository::resolveRoleSummaries(const QStringList& rawIds) const {
    QHash<QString, RoleSummary> map;
    const QStringList ids = uniqueNonEmpty(rawIds);
    if (ids.isEmpty()) return map;

    QStringList placeholders;
    QVector<QVariant> params;
    for (const QString& id : ids) {
        placeholders.append(u"?"_s);
        params.append(id);
    }

    const QString sql = u"SELECT id, code, name FROM accounts_permissions_role WHERE id IN (%1);"_s.arg(
        placeholders.join(QLatin1Char(',')));
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        RoleSummary r;
        r.code = DatabaseManager::colText(s, 1);
        r.name = DatabaseManager::colText(s, 2);
        map.insert(DatabaseManager::colText(s, 0), r);
    });
    return map;
}

QHash<QString, QStringList> LookupRepository::resolveAccountRoleNames(const QStringList& rawAccountIds) const {
    QHash<QString, QStringList> map;
    const QStringList ids = uniqueNonEmpty(rawAccountIds);
    if (ids.isEmpty()) return map;

    QStringList placeholders;
    QVector<QVariant> params;
    for (const QString& id : ids) {
        placeholders.append(u"?"_s);
        params.append(id);
    }

    const QString sql =
        u"SELECT ar.account_id, r.name FROM accounts_role ar "
        "JOIN accounts_permissions_role r ON r.id = ar.role_id "
        "WHERE ar.account_id IN (%1) ORDER BY r.name ASC;"_s.arg(placeholders.join(QLatin1Char(',')));
    DatabaseManager::instance().query(sql, params, [&](sqlite3_stmt* s) {
        map[DatabaseManager::colText(s, 0)].append(DatabaseManager::colText(s, 1));
    });
    return map;
}

} // namespace salaryreport::modules::common
