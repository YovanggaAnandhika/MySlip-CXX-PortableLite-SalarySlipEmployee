#pragma once

#include "modules/salary/SalaryModels.h"

#include <QImage>

namespace salaryreport::modules::salary {

enum class PdfPaperSize { A4, Letter, F4, A5 };

class PdfSlipGenerator {
public:
    static QString formatBirthDatePassword(const QString& birthDate);
    static QString formatCurrencyId(double amount);
    static QString defaultSlipFilename(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item);

    static QImage renderBlankPreviewImage(const QString& corpName, const QString& branchName,
                                          PdfPaperSize paperSize = PdfPaperSize::A4);
    static QImage renderSlipPreviewImage(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item,
                                         const QString& corpName, const QString& branchName,
                                         PdfPaperSize paperSize = PdfPaperSize::A4);

    static bool generateBlankTemplatePdf(const QString& outputPath, const QString& corpName,
                                         const QString& branchName, QString* errorOut = nullptr,
                                         PdfPaperSize paperSize = PdfPaperSize::A4);

    static bool generateEncryptedSlipPdf(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item,
                                         const QString& corpName, const QString& branchName, const QString& outputPath,
                                         QString* errorOut = nullptr, PdfPaperSize paperSize = PdfPaperSize::A4);
};

} // namespace salaryreport::modules::salary
