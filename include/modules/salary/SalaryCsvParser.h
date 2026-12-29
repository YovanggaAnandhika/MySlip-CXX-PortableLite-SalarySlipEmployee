#pragma once

#include "modules/master/MasterConfigModels.h"
#include "modules/salary/SalaryModels.h"

namespace salaryreport::modules::salary {

class SalaryCsvParser {
public:
    static double parseIndonesianNumber(const QString& raw);
    static QChar detectDelimiter(const QString& headerLine);
    static QStringList splitCsvLine(const QString& line, QChar delimiter);

    static CsvParseResult parseFile(const QString& filePath, const QString& corpId, const QString& branchId,
                                    const QString& profileName = QStringLiteral("Default"),
                                    double optionalPpnRate = 0.0);
};

} // namespace salaryreport::modules::salary
