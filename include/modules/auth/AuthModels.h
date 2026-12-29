#pragma once

#include <QSet>
#include <QString>
#include <QVector>

namespace salaryreport::modules::auth {

struct AccountRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString departmentId;
    QString divisionId;
    QString jobTitleId;
    QString employeeCode;
    QString username;
    QString fullName;
    QString email;
    QString birthDate; // YYYY-MM-DD
    bool isActive{true};
    QString departmentName;
    QString divisionName;
    QString jobTitleName;
    QString corporationName;
    QString branchName;
    QStringList roleNames;
};

struct RoleRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString code;
    QString name;
    QString description;
    bool isSystem{false};
};

struct PermissionListItem {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString groupCode;
    QString code;
    QString name;
    QString description;
};

struct AccountRoleJunctionRecord {
    QString accountId;
    QString roleId;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString employeeCode;
    QString accountName;
    QString roleCode;
    QString roleName;
    QString createdAt;
};

struct SessionRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString accountId;
    QString username;
    QString fullName;
    QString employeeCode;
    QString corpName;
    QString branchName;
    QString token;
    QString terminalId;
    QString deviceLabel;
    QString expiresAt;
    QSet<QString> permissions;
    bool loggedIn{false};
};

} // namespace salaryreport::modules::auth
