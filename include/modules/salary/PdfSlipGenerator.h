#pragma once

#include "modules/salary/SalaryModels.h"

#include <QImage>

namespace salaryreport::modules::salary {

class PdfSlipGenerator {
public:
    static QString formatBirthDatePassword(const QString& birthDate);
    static QString formatCurrencyId(double amount);

    static QImage renderBlankPreviewImage(const QString& corpName, const QString& branchName);
    static QImage renderSlipPreviewImage(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item,
                                         const QString& corpName, const QString& branchName);

    static bool generateBlankTemplatePdf(const QString& outputPath, const QString& corpName,
                                         const QString& branchName, QString* errorOut = nullptr);

    static bool generateEncryptedSlipPdf(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item,
                                         const QString& corpName, const QString& branchName, const QString& outputPath,
                                         QString* errorOut = nullptr);
};

} // namespace salaryreport::modules::salary
