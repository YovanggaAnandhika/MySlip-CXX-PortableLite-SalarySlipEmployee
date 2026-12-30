#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace salaryreport::modules::auth {

struct AccountImportRow {
    int rowNo{0};
    QString employeeCode;
    QString username;
    QString fullName;
    QString email;
    QString birthDate; // YYYY-MM-DD
    QString departmentName;
    QString divisionName;
    QString jobTitleName;
    QString roleName;
    QString passwordPlain;
    bool isActive{true};

    bool isUpdate{false};
    bool willCreateDept{false};
    bool willCreateDiv{false};
    bool willCreateJob{false};
};

struct AccountImportParseResult {
    bool ok{false};
    QString error;
    QVector<AccountImportRow> rows;
    QStringList warnings;
};

struct AccountImportSummary {
    bool ok{false};
    QString error;
    int insertedCount{0};
    int updatedCount{0};
    int createdDepartments{0};
    int createdDivisions{0};
    int createdJobTitles{0};
};

class AccountSpreadsheetImporter {
public:
    static QStringList standardHeaders();
    static QString normalizeDateIso(const QString& raw);
    static AccountImportParseResult parseExcelFile(const QString& filePath);
};

} // namespace salaryreport::modules::auth
