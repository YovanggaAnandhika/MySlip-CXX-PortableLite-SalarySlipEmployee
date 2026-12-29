#pragma once

#include <QString>
#include <QVector>

namespace salaryreport::modules::salary {

struct InvoiceSalaryComponentItem {
    QString id;
    QString corporationId;
    QString branchId;
    QString salaryItemId;
    QString componentId;
    QString componentCode;
    QString componentName;
    QString category; // EARNING, DEDUCTION, ATTENDANCE
    double amount{0.0};
    QString sourceColumnName;
};

struct InvoiceSalaryTaxItem {
    QString id;
    QString corporationId;
    QString branchId;
    QString salaryItemId;
    QString taxConfigId;
    QString taxCode;
    QString taxName;
    double taxRate{0.0};
    double taxBaseAmount{0.0};
    double taxAmount{0.0};
    QString sourceColumnName;
};

struct InvoiceSalaryItemRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString invoiceSalaryId;
    QString accountId;
    int rowNo{0};
    QString employeeCode;
    QString employeeName;
    QString employeeEmail;
    QString birthDate; // YYYY-MM-DD
    QString divisionName;
    double attendanceDays{0.0};
    double grossTotal{0.0};
    double deductionTotal{0.0};
    double taxTotal{0.0};
    double ppnTotal{0.0};
    double takeHomePay{0.0};
    QString emailStatus{QStringLiteral("PENDING")}; // PENDING, SENT, FAILED
    QString emailSentAt;
    QString emailError;
    QString pdfDownloadedAt;

    QVector<InvoiceSalaryComponentItem> components;
    QVector<InvoiceSalaryTaxItem> taxes;
    bool accountMatched{false};
};

struct InvoiceSalaryRecord {
    QString id;
    QString corporationId;
    QString branchId;
    QString corporationName;
    QString branchName;
    QString batchNumber;
    int periodMonth{1};
    int periodYear{2026};
    QString periodLabel;
    QString sourceFilename;
    int totalEmployees{0};
    double totalGross{0.0};
    double totalDeductions{0.0};
    double totalTax{0.0};
    double totalPpn{0.0};
    double totalTakeHome{0.0};
    QString status{QStringLiteral("DRAFT")};
    QString createdBy;
    QString createdAt;
};

struct CsvParseResult {
    bool ok{false};
    QString error;
    QStringList headers;
    QVector<InvoiceSalaryItemRecord> items;
    QStringList warnings;
};

} // namespace salaryreport::modules::salary
