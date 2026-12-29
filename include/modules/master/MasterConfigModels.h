#pragma once

#include <QString>

namespace salaryreport::modules::master {

struct SalaryComponentRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString code;
    QString name;
    QString category; // EARNING, DEDUCTION, ATTENDANCE
    bool isTaxable{true};
    int sortOrder{0};
    bool isActive{true};
};

struct TaxConfigRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString code;
    QString name;
    QString taxType; // PERCENTAGE, FIXED, PROGRESSIVE
    double rate{0.0};
    bool isDeductionFromThp{true};
    bool isDefaultActive{true};
    QString description;
};

struct CsvColumnMappingRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString profileName{QStringLiteral("Default")};
    QString excelColumnHeader;
    QString targetType; // IDENTITY, COMPONENT, TAX, SUMMARY
    QString targetKey;
    bool isRequired{false};
    bool isActive{true};
    int sortOrder{0};
};

} // namespace salaryreport::modules::master
