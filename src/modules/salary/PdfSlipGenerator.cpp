#include "modules/salary/PdfSlipGenerator.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QTemporaryFile>
#include <qpdf/QPDF.hh>
#include <qpdf/QPDFWriter.hh>

using namespace Qt::StringLiterals;

namespace salaryreport::modules::salary {

QString PdfSlipGenerator::formatBirthDatePassword(const QString& birthDate) {
    const QString clean = birthDate.trimmed();
    if (clean.isEmpty()) return {};

    QDate d = QDate::fromString(clean, Qt::ISODate);
    if (!d.isValid()) d = QDate::fromString(clean, u"dd-MM-yyyy"_s);
    if (!d.isValid()) d = QDate::fromString(clean, u"dd/MM/yyyy"_s);
    if (!d.isValid()) d = QDate::fromString(clean, u"ddMMyyyy"_s);
    if (!d.isValid()) return {};

    return d.toString(u"ddMMyyyy"_s);
}

QString PdfSlipGenerator::formatCurrencyId(double amount) {
    const QLocale idLocale(QLocale::Indonesian, QLocale::Indonesia);
    return u"Rp %1"_s.arg(idLocale.toString(qRound64(amount)));
}

namespace {
constexpr int kA4PreviewWidth = 1240;
constexpr int kA4PreviewHeight = 1754;

void renderSlipToPainter(QPainter& p, int pageW, const QString& corpName, const QString& branchName,
                         const QString& periodLabel, const QString& batchNumber, const InvoiceSalaryItemRecord* item,
                         bool isBlankTemplate) {
    const int margin = 90;
    int y = 95;

    QFont titleFont(u"Helvetica"_s, 14, QFont::Bold);
    QFont subFont(u"Helvetica"_s, 9, QFont::Normal);
    QFont secFont(u"Helvetica"_s, 10, QFont::Bold);
    QFont bodyFont(u"Helvetica"_s, 9, QFont::Normal);
    QFont boldFont(u"Helvetica"_s, 9, QFont::Bold);

    // Header Perusahaan
    p.setFont(titleFont);
    p.setPen(QColor(u"#0F172A"_s));
    p.drawText(margin, y, corpName.isEmpty() ? u"PERUSAHAAN"_s : corpName);

    if (!batchNumber.isEmpty() && !isBlankTemplate) {
        p.setFont(subFont);
        p.setPen(QColor(u"#64748B"_s));
        p.drawText(QRect(margin, y - 22, pageW - 2 * margin, 26), Qt::AlignRight | Qt::AlignVCenter,
                   u"Batch: %1"_s.arg(batchNumber));
    }
    y += 30;

    p.setFont(subFont);
    p.setPen(QColor(u"#475569"_s));
    p.drawText(margin, y, u"Cabang: %1"_s.arg(branchName.isEmpty() ? u"Pusat"_s : branchName));
    y += 28;

    p.setPen(QPen(QColor(u"#CBD5E1"_s), 2));
    p.drawLine(margin, y, pageW - margin, y);
    y += 42;

    // Judul Slip
    p.setFont(titleFont);
    p.setPen(QColor(u"#1E293B"_s));
    p.drawText(QRect(margin, y, pageW - 2 * margin, 36), Qt::AlignCenter,
               isBlankTemplate ? u"CONTOH SLIP GAJI KARYAWAN (TEMPLATE)"_s : u"SLIP GAJI KARYAWAN"_s);
    y += 42;

    p.setFont(subFont);
    p.setPen(QColor(u"#64748B"_s));
    p.drawText(QRect(margin, y, pageW - 2 * margin, 24), Qt::AlignCenter,
               u"Periode: %1"_s.arg(periodLabel.isEmpty() ? u"____________________"_s : periodLabel));
    y += 46;

    // Info Karyawan (2 Kolom rapi)
    const int halfW = (pageW - 2 * margin) / 2;
    const int rightColX = margin + halfW + 20;
    auto drawInfoRow = [&](const QString& l1, const QString& v1, const QString& l2, const QString& v2) {
        p.setPen(QColor(u"#0F172A"_s));
        p.setFont(boldFont);
        p.drawText(QRect(margin, y - 18, 130, 24), Qt::AlignLeft | Qt::AlignVCenter, l1);
        p.setFont(bodyFont);
        p.drawText(QRect(margin + 132, y - 18, halfW - 142, 24), Qt::AlignLeft | Qt::AlignVCenter, v1);

        p.setFont(boldFont);
        p.drawText(QRect(rightColX, y - 18, 130, 24), Qt::AlignLeft | Qt::AlignVCenter, l2);
        p.setFont(bodyFont);
        p.drawText(QRect(rightColX + 132, y - 18, halfW - 152, 24), Qt::AlignLeft | Qt::AlignVCenter, v2);
        y += 28;
    };

    if (isBlankTemplate || !item) {
        drawInfoRow(u"ID Karyawan"_s, u": ________________"_s, u"Divisi"_s, u": ________________"_s);
        drawInfoRow(u"Nama"_s, u": ________________"_s, u"Kehadiran"_s, u": ____ Hari"_s);
        drawInfoRow(u"Email"_s, u": ________________"_s, u"Tgl Lahir"_s, u": ____-__-____"_s);
    } else {
        drawInfoRow(u"ID Karyawan"_s, u": %1"_s.arg(item->employeeCode), u"Divisi"_s,
                    u": %1"_s.arg(item->divisionName.isEmpty() ? u"-"_s : item->divisionName));
        drawInfoRow(u"Nama"_s, u": %1"_s.arg(item->employeeName), u"Kehadiran"_s,
                    u": %1 Hari"_s.arg(item->attendanceDays, 0, 'f', 0));
        drawInfoRow(u"Email"_s, u": %1"_s.arg(item->employeeEmail.isEmpty() ? u"-"_s : item->employeeEmail),
                    u"Tgl Lahir"_s, u": %1"_s.arg(item->birthDate.isEmpty() ? u"-"_s : item->birthDate));
    }

    y += 18;
    p.setPen(QPen(QColor(u"#CBD5E1"_s), 1));
    p.drawLine(margin, y, pageW - margin, y);
    y += 34;

    // Kolom Kiri (Pendapatan) & Kanan (Potongan & Pajak)
    const int colW = (pageW - 2 * margin - 44) / 2;
    const int leftX = margin;
    const int rightX = margin + colW + 44;
    int yLeft = y;
    int yRight = y;

    p.setFont(secFont);
    p.setPen(QColor(u"#0F172A"_s));
    p.drawText(leftX, yLeft, u"PENDAPATAN"_s);
    p.drawText(rightX, yRight, u"POTONGAN & PAJAK"_s);
    yLeft += 30;
    yRight += 30;

    auto drawAmountLine = [&](int x, int& curY, const QString& label, const QString& valStr) {
        p.setFont(bodyFont);
        p.setPen(QColor(u"#334155"_s));
        p.drawText(QRect(x, curY - 18, colW - 185, 24), Qt::AlignLeft | Qt::AlignVCenter, label);
        p.drawText(QRect(x + colW - 180, curY - 18, 180, 24), Qt::AlignRight | Qt::AlignVCenter, valStr);
        curY += 26;
    };

    if (isBlankTemplate || !item) {
        const QStringList sampleEarn = {u"Gaji Pokok (GP)"_s, u"Tunjangan Jabatan"_s, u"Tunjangan Kendaraan"_s,
                                        u"Tunjangan Lain-lain"_s, u"Uang Lembur"_s, u"Tunjangan Kehadiran"_s,
                                        u"THR"_s, u"Bonus"_s, u"Makan / Transport"_s};
        for (const auto& s : sampleEarn) drawAmountLine(leftX, yLeft, s, u"Rp 0"_s);

        const QStringList sampleDed = {u"Denda"_s, u"BPJS Ketenagakerjaan"_s, u"BPJS Kesehatan"_s, u"PPh 21"_s, u"PPN"_s};
        for (const auto& s : sampleDed) drawAmountLine(rightX, yRight, s, u"Rp 0"_s);
    } else {
        int earnCount = 0;
        int dedCount = 0;
        for (const auto& c : item->components) {
            if (c.category == u"EARNING"_s) {
                drawAmountLine(leftX, yLeft, c.componentName, PdfSlipGenerator::formatCurrencyId(c.amount));
                ++earnCount;
            } else if (c.category == u"DEDUCTION"_s) {
                drawAmountLine(rightX, yRight, c.componentName, PdfSlipGenerator::formatCurrencyId(c.amount));
                ++dedCount;
            }
        }
        for (const auto& t : item->taxes) {
            const QString lbl =
                (t.taxRate > 0.0) ? u"%1 (%2%)"_s.arg(t.taxName).arg(t.taxRate, 0, 'f', 1) : t.taxName;
            drawAmountLine(rightX, yRight, lbl, PdfSlipGenerator::formatCurrencyId(t.taxAmount));
            ++dedCount;
        }
        if (earnCount == 0) drawAmountLine(leftX, yLeft, u"Total Pendapatan"_s, PdfSlipGenerator::formatCurrencyId(item->grossTotal));
        if (dedCount == 0) drawAmountLine(rightX, yRight, u"Tidak ada potongan"_s, u"Rp 0"_s);
    }

    y = qMax(yLeft, yRight) + 20;
    p.setPen(QPen(QColor(u"#CBD5E1"_s), 1));
    p.drawLine(margin, y, pageW - margin, y);
    y += 32;

    p.setFont(boldFont);
    p.setPen(QColor(u"#0F172A"_s));
    const double gross = (item && !isBlankTemplate) ? item->grossTotal : 0.0;
    const double dedAndTax = (item && !isBlankTemplate) ? (item->deductionTotal + item->taxTotal) : 0.0;
    const double thp = (item && !isBlankTemplate) ? item->takeHomePay : 0.0;

    p.drawText(leftX, y, u"Total Pendapatan"_s);
    p.drawText(QRect(leftX + colW - 180, y - 18, 180, 24), Qt::AlignRight | Qt::AlignVCenter,
               PdfSlipGenerator::formatCurrencyId(gross));
    p.drawText(rightX, y, u"Total Potongan & Pajak"_s);
    p.drawText(QRect(rightX + colW - 180, y - 18, 180, 24), Qt::AlignRight | Qt::AlignVCenter,
               PdfSlipGenerator::formatCurrencyId(dedAndTax));
    y += 45;

    // Box Take Home Pay
    p.fillRect(QRect(margin, y, pageW - 2 * margin, 56), QColor(u"#EFF6FF"_s));
    p.setPen(QPen(QColor(u"#2563EB"_s), 2));
    p.drawRect(QRect(margin, y, pageW - 2 * margin, 56));
    p.setFont(titleFont);
    p.setPen(QColor(u"#1E3A8A"_s));
    p.drawText(QRect(margin + 20, y, 360, 56), Qt::AlignVCenter | Qt::AlignLeft, u"TAKE HOME PAY"_s);
    p.drawText(QRect(margin, y, pageW - 2 * margin - 20, 56), Qt::AlignVCenter | Qt::AlignRight,
               PdfSlipGenerator::formatCurrencyId(thp));

    y += 95;
    p.setFont(subFont);
    p.setPen(QColor(u"#64748B"_s));
    p.drawText(margin, y,
               isBlankTemplate
                   ? u"Catatan: File ini adalah contoh template kosong slip gaji."_s
                   : u"Dokumen ini bersifat rahasia dan terproteksi password tanggal lahir (DDMMYYYY)."_s);
}

bool ensureWritableOutputDir(const QString& outputPath, QString* errorOut) {
    const QFileInfo fi(outputPath);
    const QString dirPath = fi.absolutePath();
    if (dirPath.isEmpty() || dirPath == u"/"_s) {
        if (errorOut) {
            *errorOut = u"Lokasi penyimpanan tidak valid (%1). Pilih folder yang dapat ditulisi (mis. Downloads)."_s
                            .arg(outputPath);
        }
        return false;
    }
    if (!QDir().mkpath(dirPath)) {
        if (errorOut) *errorOut = u"Gagal membuat folder tujuan: %1"_s.arg(dirPath);
        return false;
    }
    return true;
}

bool renderSlipToRawPdf(const QString& rawPdfPath, const QString& corpName, const QString& branchName,
                        const QString& periodLabel, const QString& batchNumber, const InvoiceSalaryItemRecord* item,
                        bool isBlankTemplate, QString* errorOut) {
    if (!ensureWritableOutputDir(rawPdfPath, errorOut)) {
        return false;
    }
    QPdfWriter writer(rawPdfPath);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setResolution(150);

    QPainter p(&writer);
    if (!p.isActive()) {
        if (errorOut) *errorOut = u"Gagal menginisialisasi QPdfWriter."_s;
        return false;
    }
    renderSlipToPainter(p, writer.width(), corpName, branchName, periodLabel, batchNumber, item, isBlankTemplate);
    p.end();
    return true;
}
} // namespace

QImage PdfSlipGenerator::renderBlankPreviewImage(const QString& corpName, const QString& branchName) {
    QImage img(kA4PreviewWidth, kA4PreviewHeight, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    renderSlipToPainter(p, kA4PreviewWidth, corpName, branchName, QString(), QString(), nullptr, true);
    p.end();
    return img;
}

QImage PdfSlipGenerator::renderSlipPreviewImage(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item,
                                                const QString& corpName, const QString& branchName) {
    QImage img(kA4PreviewWidth, kA4PreviewHeight, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    renderSlipToPainter(p, kA4PreviewWidth, corpName, branchName, batch.periodLabel, batch.batchNumber, &item, false);
    p.end();
    return img;
}

bool PdfSlipGenerator::generateBlankTemplatePdf(const QString& outputPath, const QString& corpName,
                                                const QString& branchName, QString* errorOut) {
    return renderSlipToRawPdf(outputPath, corpName, branchName, QString(), QString(), nullptr, true, errorOut);
}

bool PdfSlipGenerator::generateEncryptedSlipPdf(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item,
                                                const QString& corpName, const QString& branchName,
                                                const QString& outputPath, QString* errorOut) {
    if (!ensureWritableOutputDir(outputPath, errorOut)) {
        return false;
    }

    const QString password = formatBirthDatePassword(item.birthDate);
    if (password.isEmpty()) {
        if (errorOut) {
            *errorOut = u"Tanggal lahir karyawan '%1' (%2) belum diisi. Tidak dapat membuat password PDF (DDMMYYYY)."_s
                            .arg(item.employeeName, item.employeeCode);
        }
        return false;
    }

    QTemporaryFile tempRaw(QDir::tempPath() + u"/salary_raw_XXXXXX.pdf"_s);
    tempRaw.setAutoRemove(true);
    if (!tempRaw.open()) {
        if (errorOut) *errorOut = u"Gagal membuat file sementara PDF."_s;
        return false;
    }
    const QString rawPath = tempRaw.fileName();
    tempRaw.close();

    if (!renderSlipToRawPdf(rawPath, corpName, branchName, batch.periodLabel, batch.batchNumber, &item, false,
                            errorOut)) {
        return false;
    }

    try {
        QPDF qpdf;
        qpdf.processFile(rawPath.toUtf8().constData());

        QPDFWriter writer(qpdf, outputPath.toUtf8().constData());
        const std::string userPw = password.toStdString();
        const std::string ownerPw = (password + u"_OWNER"_s).toStdString();
        writer.setR6EncryptionParameters(userPw.c_str(), ownerPw.c_str(),
                                         true,  // allow accessibility
                                         true,  // allow extract
                                         true,  // allow assemble
                                         true,  // allow annotate and form
                                         true,  // allow form filling
                                         true,  // allow modify other
                                         qpdf_r3p_full,
                                         true); // encrypt metadata AES
        writer.write();
        return true;
    } catch (const std::exception& ex) {
        if (errorOut) *errorOut = u"Gagal mengenkripsi PDF (libqpdf): %1"_s.arg(QString::fromUtf8(ex.what()));
        return false;
    }
}

} // namespace salaryreport::modules::salary
