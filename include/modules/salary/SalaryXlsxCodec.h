#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace salaryreport::modules::salary {

class SalaryXlsxCodec {
public:
    static bool readSheetRows(const QString& filePath, QVector<QStringList>& outRows, QString* errorOut = nullptr);
    static bool writeTemplateXlsx(const QString& filePath, const QStringList& headers,
                                  const QVector<QStringList>& sampleRows, QString* errorOut = nullptr);
    static QString excelSerialToIsoDate(double serial);
};

} // namespace salaryreport::modules::salary
