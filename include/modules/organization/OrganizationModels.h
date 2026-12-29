#pragma once

#include <QString>

namespace salaryreport::modules::organization {

struct CorporationRecord {
    QString id;
    QString code;
    QString name;
    QString npwp;
    QString address;
    QString phone;
    QString email;
    bool isActive{true};
};

struct BranchRecord {
    QString id;
    QString corporationId;
    QString corporationName;
    QString code;
    QString name;
    QString address;
    QString phone;
    QString email;
    bool isHeadOffice{false};
    bool isActive{true};
};

struct DepartmentRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString code;
    QString name;
    QString description;
    bool isActive{true};
};

struct DivisionRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString departmentId;
    QString departmentName;
    QString code;
    QString name;
    QString description;
    bool isActive{true};
};

struct JobTitleRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString divisionId;
    QString divisionName;
    QString code;
    QString name;
    QString level;
    QString description;
    bool isActive{true};
};

} // namespace salaryreport::modules::organization
