#include "modules/salary/PdfSlipGenerator.h"
#include "database/DatabaseManager.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <cmath>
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

QString PdfSlipGenerator::defaultSlipFilename(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item) {
    QString code = item.employeeCode.trimmed();
    code.remove(QLatin1Char('-')).remove(QLatin1Char(' '));
    QString name = item.employeeName.trimmed();
    name.remove(QRegularExpression(u"[^A-Za-z0-9]"_s));
    QString period = batch.periodLabel.trimmed();
    period.replace(QLatin1Char(' '), QLatin1Char('_'));
    if (code.isEmpty()) code = u"EMP"_s;
    if (name.isEmpty()) name = u"Karyawan"_s;
    if (period.isEmpty()) period = u"Periode"_s;
    return u"SlipGaji-%1-%2-%3.pdf"_s.arg(code, name, period);
}

namespace {
QSize previewCanvasSize(PdfPaperSize paperSize) {
    switch (paperSize) {
    case PdfPaperSize::Letter:
        return {2550, 3300};
    case PdfPaperSize::F4:
        return {2540, 3898};
    case PdfPaperSize::A5:
        return {1748, 2480};
    case PdfPaperSize::A4:
    default:
        return {2480, 3508};
    }
}

QPageSize toQPageSize(PdfPaperSize paperSize) {
    switch (paperSize) {
    case PdfPaperSize::Letter:
        return QPageSize(QPageSize::Letter);
    case PdfPaperSize::F4:
        return QPageSize(QSizeF(215.0, 330.0), QPageSize::Millimeter, u"F4"_s);
    case PdfPaperSize::A5:
        return QPageSize(QPageSize::A5);
    case PdfPaperSize::A4:
    default:
        return QPageSize(QPageSize::A4);
    }
}

struct SlipExtras {
    QString corpName;
    QString corpAddress;
    QString logoBase64;
    QString jobTitle;
};

SlipExtras resolveSlipExtras(const QString& corpId, const QString& accountId) {
    SlipExtras ex;
    auto& db = database::DatabaseManager::instance();
    if (!db.isOpen()) return ex;

    if (!corpId.isEmpty()) {
        db.query(
            u"SELECT COALESCE(name,''), COALESCE(address,''), COALESCE(logo_base64,'') FROM corporations WHERE id=? LIMIT 1;"_s,
            {corpId}, [&](sqlite3_stmt* s) {
                ex.corpName = database::DatabaseManager::colText(s, 0).trimmed();
                ex.corpAddress = database::DatabaseManager::colText(s, 1).trimmed();
                ex.logoBase64 = database::DatabaseManager::colText(s, 2).trimmed();
            });
    }
    if (!accountId.isEmpty()) {
        db.query(
            u"SELECT COALESCE(jt.name,'') FROM accounts a "
            "LEFT JOIN accounts_job_titles jt ON jt.id = a.job_title_id "
            "WHERE a.id=? LIMIT 1;"_s,
            {accountId},
            [&](sqlite3_stmt* s) { ex.jobTitle = database::DatabaseManager::colText(s, 0).trimmed(); });
    }
    return ex;
}

QString formatSlipNumber(double amount, bool dashIfZero = true) {
    if (dashIfZero && std::abs(amount) < 0.5) return u"-"_s;
    const QLocale idLocale(QLocale::Indonesian, QLocale::Indonesia);
    return idLocale.toString(qRound64(amount));
}

void renderSlipToPainter(QPainter& p, int pageW, const QString& corpName, const QString& branchName,
                         const QString& periodLabel, const QString& batchNumber, const InvoiceSalaryItemRecord* item,
                         bool isBlankTemplate, const QString& corpId = {}) {
    Q_UNUSED(batchNumber);
    const SlipExtras extras =
        item ? resolveSlipExtras(corpId.isEmpty() ? item->corporationId : corpId, item->accountId)
             : resolveSlipExtras(corpId, {});

    const double s = static_cast<double>(pageW) / 1240.0;
    auto px = [s](int v) { return qMax(1, qRound(v * s)); };

    const int margin = px(75);
    const int topY = px(75);
    const int boxX = margin;
    const int boxW = pageW - 2 * margin;
    const int midX = boxX + boxW / 2;
    int y = topY;

    QFont corpFont(u"Times New Roman"_s);
    corpFont.setBold(true);
    corpFont.setPixelSize(px(24));

    QFont addrFont(u"Helvetica"_s);
    addrFont.setPixelSize(px(12));

    QFont titleFont(u"Helvetica"_s);
    titleFont.setBold(true);
    titleFont.setPixelSize(px(15));

    QFont secFont(u"Helvetica"_s);
    secFont.setBold(true);
    secFont.setPixelSize(px(11));

    QFont bodyFont(u"Helvetica"_s);
    bodyFont.setPixelSize(px(11));

    QFont boldFont(u"Helvetica"_s);
    boldFont.setBold(true);
    boldFont.setPixelSize(px(11));

    const QPen blackPen(QColor(u"#000000"_s), 1);
    const QPen boldPen(QColor(u"#000000"_s), 1.5);

    // 1. Header: Logo + Company Name + Address
    QImage logo;
    if (!extras.logoBase64.isEmpty()) {
        logo.loadFromData(QByteArray::fromBase64(extras.logoBase64.toLatin1()));
    }
    if (logo.isNull() && isBlankTemplate) {
        logo = QImage(u":/icons/hgs_logo.png"_s);
    }
    int textStartX = boxX + px(16);
    if (!logo.isNull()) {
        const QImage scaled = logo.scaledToHeight(px(74), Qt::SmoothTransformation);
        p.drawImage(boxX + px(12), y + px(12), scaled);
        textStartX = boxX + px(12) + scaled.width() + px(18);
    }

    QString resolvedCorp = corpName.trimmed();
    if ((resolvedCorp.isEmpty() || resolvedCorp.compare(u"Semua Perusahaan"_s, Qt::CaseInsensitive) == 0) &&
        !extras.corpName.isEmpty()) {
        resolvedCorp = extras.corpName;
    }
    const QString displayCorp =
        resolvedCorp.isEmpty() ? u"PT. HND GEMILANG SOLUSINDO"_s : resolvedCorp.toUpper();
    const QString displayAddr =
        !extras.corpAddress.isEmpty()
            ? extras.corpAddress
            : (branchName.trimmed().isEmpty() || branchName.compare(u"Semua Cabang"_s, Qt::CaseInsensitive) == 0
                   ? u"Jl. A. Mappaodang no. 97 Makassar"_s
                   : branchName);

    p.setPen(QColor(u"#000000"_s));
    p.setFont(corpFont);
    p.drawText(QRect(textStartX, y + px(20), boxX + boxW - textStartX - px(12), px(28)),
               Qt::AlignLeft | Qt::AlignVCenter, displayCorp);
    p.setFont(addrFont);
    p.drawText(QRect(textStartX, y + px(47), boxX + boxW - textStartX - px(12), px(20)),
               Qt::AlignLeft | Qt::AlignVCenter, displayAddr);

    y += px(88);
    p.setPen(boldPen);
    p.drawLine(boxX, y, boxX + boxW, y);
    y += px(4);

    // 2. Title: SLIP GAJI
    p.setFont(titleFont);
    p.setPen(QColor(u"#000000"_s));
    p.drawText(QRect(boxX, y, boxW, px(22)), Qt::AlignCenter, u"SLIP GAJI"_s);
    y += px(24);

    // 3. Employee Info (2 Columns)
    const int leftLblX = boxX + px(10);
    const int leftColX = boxX + px(145);
    const int leftValX = boxX + px(160);
    const int rightLblX = boxX + static_cast<int>(boxW * 0.55);
    const int rightColX = rightLblX + px(145);
    const int rightValX = rightColX + px(15);
    const int infoRowH = px(16);

    auto drawInfo = [&](int rowIdx, const QString& l1, const QString& v1, const QString& l2 = {},
                        const QString& v2 = {}) {
        const int ry = y + rowIdx * infoRowH;
        p.setFont(bodyFont);
        p.setPen(QColor(u"#000000"_s));
        p.drawText(QRect(leftLblX, ry, px(130), infoRowH), Qt::AlignLeft | Qt::AlignVCenter, l1);
        p.drawText(QRect(leftColX, ry, px(12), infoRowH), Qt::AlignLeft | Qt::AlignVCenter, u":"_s);
        p.drawText(QRect(leftValX, ry, rightLblX - leftValX - px(10), infoRowH), Qt::AlignLeft | Qt::AlignVCenter, v1);
        if (!l2.isEmpty()) {
            p.drawText(QRect(rightLblX, ry, px(135), infoRowH), Qt::AlignLeft | Qt::AlignVCenter, l2);
            p.drawText(QRect(rightColX, ry, px(12), infoRowH), Qt::AlignLeft | Qt::AlignVCenter, u":"_s);
            p.drawText(QRect(rightValX, ry, boxX + boxW - rightValX - px(10), infoRowH),
                       Qt::AlignLeft | Qt::AlignVCenter, v2);
        }
    };

    if (isBlankTemplate || !item) {
        drawInfo(0, u"ID"_s, u"________________"_s, u"Periode"_s, u"________________"_s);
        drawInfo(1, u"NAMA"_s, u"________________"_s, u"Jumlah Kehadiran"_s, u"____"_s);
        drawInfo(2, u"JABATAN"_s, u"________________"_s);
        drawInfo(3, u"DIVISI"_s, u"________________"_s);
    } else {
        drawInfo(0, u"ID"_s, item->employeeCode, u"Periode"_s,
                 periodLabel.isEmpty() ? u"-"_s : periodLabel.toUpper());
        drawInfo(1, u"NAMA"_s, item->employeeName, u"Jumlah Kehadiran"_s,
                 QString::number(item->attendanceDays, 'f', 0));
        drawInfo(2, u"JABATAN"_s, extras.jobTitle.isEmpty() ? u"-"_s : extras.jobTitle);
        drawInfo(3, u"DIVISI"_s, item->divisionName.isEmpty() ? u"-"_s : item->divisionName);
    }

    y += 4 * infoRowH + px(6);
    p.setPen(blackPen);
    p.drawLine(boxX, y, boxX + boxW, y);

    // 4. PENERIMAAN | POTONGAN Header
    p.setFont(secFont);
    p.setPen(QColor(u"#000000"_s));
    p.drawText(QRect(boxX + px(10), y + px(1), midX - boxX - px(20), px(18)), Qt::AlignLeft | Qt::AlignVCenter,
               u"PENERIMAAN"_s);
    p.drawText(QRect(midX + px(10), y + px(1), boxX + boxW - midX - px(20), px(18)), Qt::AlignLeft | Qt::AlignVCenter,
               u"POTONGAN"_s);
    y += px(19);
    p.drawLine(boxX, y, boxX + boxW, y);
    y += px(4);

    // 5. Dynamic Item Rows (memanjang sesuai jumlah item)
    QList<QPair<QString, double>> earnRows;
    QList<QPair<QString, double>> dedRows;

    if (isBlankTemplate || !item) {
        for (const auto& name :
             {u"Gaji Pokok"_s, u"Tunj. Jabatan"_s, u"Tunj. Kehadiran"_s, u"Tunj. Lainnya"_s, u"Tunj. Hari Raya"_s,
              u"Transport"_s, u"Uang Makan"_s, u"Lembur"_s, u"Bonus"_s}) {
            earnRows.append({name, 0.0});
        }
        for (const auto& name : {u"Denda Keterlambatan"_s, u"BPJS-Ketenagakerjaan"_s, u"BPJS-Kesehatan"_s, u"PPH 21"_s}) {
            dedRows.append({name, 0.0});
        }
    } else {
        for (const auto& c : item->components) {
            if (c.category == u"EARNING"_s) {
                earnRows.append({c.componentName, c.amount});
            } else if (c.category == u"DEDUCTION"_s) {
                dedRows.append({c.componentName, c.amount});
            }
        }
        for (const auto& t : item->taxes) {
            dedRows.append({t.taxName, t.taxAmount});
        }
        if (earnRows.isEmpty() && item->grossTotal > 0.0) {
            earnRows.append({u"Gaji Pokok"_s, item->grossTotal});
        }
    }

    const int maxRows = qMax(1, qMax(earnRows.size(), dedRows.size()));
    const int itemRowH = px(16);
    const int earnColonX = boxX + px(210);
    const int earnAmtRightX = midX - px(110);
    const int dedColonX = midX + px(210);
    const int dedAmtRightX = boxX + boxW - px(14);

    p.setFont(bodyFont);
    p.setPen(QColor(u"#000000"_s));
    for (int i = 0; i < maxRows; ++i) {
        if (i < earnRows.size()) {
            p.drawText(QRect(boxX + px(10), y, earnColonX - boxX - px(14), itemRowH), Qt::AlignLeft | Qt::AlignVCenter,
                       earnRows[i].first);
            p.drawText(QRect(earnColonX, y, px(12), itemRowH), Qt::AlignLeft | Qt::AlignVCenter, u":"_s);
            p.drawText(QRect(earnColonX + px(12), y, earnAmtRightX - (earnColonX + px(12)), itemRowH),
                       Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(earnRows[i].second, true));
        }
        if (i < dedRows.size()) {
            p.drawText(QRect(midX + px(10), y, dedColonX - midX - px(14), itemRowH), Qt::AlignLeft | Qt::AlignVCenter,
                       dedRows[i].first);
            p.drawText(QRect(dedColonX, y, px(12), itemRowH), Qt::AlignLeft | Qt::AlignVCenter, u":"_s);
            p.drawText(QRect(dedColonX + px(12), y, dedAmtRightX - (dedColonX + px(12)), itemRowH),
                       Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(dedRows[i].second, true));
        }
        y += itemRowH;
    }

    y += px(6);
    p.setPen(blackPen);
    p.drawLine(boxX, y, boxX + boxW, y);

    // 6. TOTAL PENERIMAAN | TOTAL POTONGAN
    const double gross = (item && !isBlankTemplate) ? item->grossTotal : 0.0;
    const double dedAndTax = (item && !isBlankTemplate) ? (item->deductionTotal + item->taxTotal + item->ppnTotal) : 0.0;
    const double thp = (item && !isBlankTemplate) ? item->takeHomePay : 0.0;

    p.setFont(boldFont);
    p.drawText(QRect(boxX + px(10), y + px(1), px(190), px(20)), Qt::AlignLeft | Qt::AlignVCenter,
               u"TOTAL PENERIMAAN"_s);
    p.drawText(QRect(earnColonX + px(12), y + px(1), earnAmtRightX - (earnColonX + px(12)), px(20)),
               Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(gross, false));

    p.drawText(QRect(midX + px(10), y + px(1), px(190), px(20)), Qt::AlignLeft | Qt::AlignVCenter,
               u"TOTAL POTONGAN"_s);
    p.drawText(QRect(dedColonX + px(12), y + px(1), dedAmtRightX - (dedColonX + px(12)), px(20)),
               Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(dedAndTax, false));

    y += px(22);
    p.drawLine(boxX, y, boxX + boxW, y);
    y += px(8);

    // 7. Take Home Pay + Double Underline
    p.setFont(boldFont);
    p.drawText(QRect(boxX + px(36), y, px(160), px(20)), Qt::AlignLeft | Qt::AlignVCenter, u"Take Home Pay"_s);
    p.drawText(QRect(earnColonX + px(12), y, earnAmtRightX - (earnColonX + px(12)), px(20)),
               Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(thp, false));
    const int dblLineY = y + px(21);
    p.drawLine(boxX + px(145), dblLineY, earnAmtRightX + px(4), dblLineY);
    p.drawLine(boxX + px(145), dblLineY + px(3), earnAmtRightX + px(4), dblLineY + px(3));
    y += px(42);

    // 8. Transfer Info & Signature Footer
    p.setFont(bodyFont);
    p.drawText(QRect(boxX + px(10), y, px(300), px(16)), Qt::AlignLeft | Qt::AlignVCenter, u"Di transfer Ke:"_s);
    p.drawText(QRect(boxX + px(10), y + px(18), px(300), px(16)), Qt::AlignLeft | Qt::AlignVCenter,
               u"Transfer Bank"_s);
    p.drawText(QRect(boxX + px(10), y + px(34), px(300), px(16)), Qt::AlignLeft | Qt::AlignVCenter,
               (item && !isBlankTemplate) ? item->employeeName : u"________________"_s);
    p.drawText(QRect(boxX + px(10), y + px(66), px(300), px(16)), Qt::AlignLeft | Qt::AlignVCenter, u"Catatan :"_s);

    const int sig1X = midX + px(20);
    const int sig1W = px(160);
    const int sig2X = sig1X + sig1W + px(24);
    const int sig2W = boxX + boxW - sig2X - px(16);

    p.drawText(QRect(sig1X, y, sig1W, px(16)), Qt::AlignCenter, u"Disetujui Oleh"_s);
    p.drawText(QRect(sig2X, y, sig2W, px(16)), Qt::AlignCenter, u"Diterima Oleh,"_s);

    QFont ulFont = bodyFont;
    ulFont.setUnderline(true);
    p.setFont(ulFont);
    p.drawText(QRect(sig1X, y + px(52), sig1W, px(16)), Qt::AlignCenter, u"Hendro"_s);
    p.setFont(bodyFont);
    p.drawText(QRect(sig1X, y + px(68), sig1W, px(16)), Qt::AlignCenter, u"Direktur Utama"_s);
    p.drawText(QRect(sig2X, y + px(52), sig2W, px(16)), Qt::AlignCenter,
               (item && !isBlankTemplate) ? item->employeeName : u"________________"_s);

    y += px(94);

    // Outer Border enclosing the entire slip
    p.setPen(blackPen);
    p.drawRect(boxX, topY, boxW, y - topY);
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
                        bool isBlankTemplate, const QString& corpId, PdfPaperSize paperSize, QString* errorOut) {
    if (!ensureWritableOutputDir(rawPdfPath, errorOut)) {
        return false;
    }
    QPdfWriter writer(rawPdfPath);
    writer.setPageSize(toQPageSize(paperSize));
    writer.setResolution(150);

    QPainter p(&writer);
    if (!p.isActive()) {
        if (errorOut) *errorOut = u"Gagal menginisialisasi QPdfWriter."_s;
        return false;
    }
    renderSlipToPainter(p, writer.width(), corpName, branchName, periodLabel, batchNumber, item, isBlankTemplate,
                        corpId);
    p.end();
    return true;
}
} // namespace

QImage PdfSlipGenerator::renderBlankPreviewImage(const QString& corpName, const QString& branchName,
                                                 PdfPaperSize paperSize) {
    const QSize sz = previewCanvasSize(paperSize);
    QImage img(sz.width(), sz.height(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    renderSlipToPainter(p, sz.width(), corpName, branchName, QString(), QString(), nullptr, true);
    p.end();
    return img;
}

QImage PdfSlipGenerator::renderSlipPreviewImage(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item,
                                                const QString& corpName, const QString& branchName,
                                                PdfPaperSize paperSize) {
    const QSize sz = previewCanvasSize(paperSize);
    QImage img(sz.width(), sz.height(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    renderSlipToPainter(p, sz.width(), corpName, branchName, batch.periodLabel, batch.batchNumber, &item, false,
                        batch.corporationId);
    p.end();
    return img;
}

bool PdfSlipGenerator::generateBlankTemplatePdf(const QString& outputPath, const QString& corpName,
                                                const QString& branchName, QString* errorOut,
                                                PdfPaperSize paperSize) {
    return renderSlipToRawPdf(outputPath, corpName, branchName, QString(), QString(), nullptr, true, {}, paperSize,
                              errorOut);
}

bool PdfSlipGenerator::generateEncryptedSlipPdf(const InvoiceSalaryRecord& batch, const InvoiceSalaryItemRecord& item,
                                                const QString& corpName, const QString& branchName,
                                                const QString& outputPath, QString* errorOut,
                                                PdfPaperSize paperSize) {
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
                            batch.corporationId, paperSize, errorOut)) {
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
