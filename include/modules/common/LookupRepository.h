#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

namespace salaryreport::modules::common {

struct AccountSummary {
    QString employeeCode;
    QString fullName;
    QString username;
};

struct RoleSummary {
    QString code;
    QString name;
};

class LookupRepository {
public:
    QHash<QString, QString> resolveCorporationNames(const QStringList& ids) const;
    QHash<QString, QString> resolveBranchNames(const QStringList& ids) const;
    QHash<QString, QString> resolveDepartmentNames(const QStringList& ids) const;
    QHash<QString, QString> resolveDivisionNames(const QStringList& ids) const;
    QHash<QString, QString> resolveJobTitleNames(const QStringList& ids) const;
    QHash<QString, AccountSummary> resolveAccountSummaries(const QStringList& ids) const;
    QHash<QString, RoleSummary> resolveRoleSummaries(const QStringList& ids) const;
    QHash<QString, QStringList> resolveAccountRoleNames(const QStringList& accountIds) const;
};

} // namespace salaryreport::modules::common
