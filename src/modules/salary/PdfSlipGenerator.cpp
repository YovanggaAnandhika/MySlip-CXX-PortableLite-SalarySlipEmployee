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

namespace {
constexpr int kA4PreviewWidth = 1240;
constexpr int kA4PreviewHeight = 1754;

struct SlipExtras {
    QString corpAddress;
    QString jobTitle;
};

SlipExtras resolveSlipExtras(const QString& corpId, const QString& accountId) {
    SlipExtras ex;
    auto& db = database::DatabaseManager::instance();
    if (!db.isOpen()) return ex;

    if (!corpId.isEmpty()) {
        db.query(u"SELECT COALESCE(address,'') FROM corporations WHERE id=? LIMIT 1;"_s, {corpId},
                 [&](sqlite3_stmt* s) { ex.corpAddress = database::DatabaseManager::colText(s, 0).trimmed(); });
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

    const int margin = 75;
    const int topY = 75;
    const int boxX = margin;
    const int boxW = pageW - 2 * margin;
    const int midX = boxX + boxW / 2;
    int y = topY;

    QFont corpFont(u"Times New Roman"_s, 18, QFont::Bold);
    QFont addrFont(u"Helvetica"_s, 9, QFont::Normal);
    QFont titleFont(u"Helvetica"_s, 11, QFont::Bold);
    QFont secFont(u"Helvetica"_s, 8, QFont::Bold);
    QFont bodyFont(u"Helvetica"_s, 8, QFont::Normal);
    QFont boldFont(u"Helvetica"_s, 8, QFont::Bold);

    const QPen blackPen(QColor(u"#000000"_s), 1);
    const QPen boldPen(QColor(u"#000000"_s), 1.5);

    // 1. Header: Logo + Company Name + Address
    const QImage logo(u":/icons/hgs_logo.png"_s);
    int textStartX = boxX + 16;
    if (!logo.isNull()) {
        const QImage scaled = logo.scaledToHeight(74, Qt::SmoothTransformation);
        p.drawImage(boxX + 12, y + 12, scaled);
        textStartX = boxX + 12 + scaled.width() + 18;
    }

    const QString displayCorp = corpName.trimmed().isEmpty() ? u"PT. HND GEMILANG SOLUSINDO"_s : corpName.toUpper();
    const QString displayAddr =
        !extras.corpAddress.isEmpty()
            ? extras.corpAddress
            : (branchName.trimmed().isEmpty() ? u"Jl. A. Mappaodang no. 97 Makassar"_s : branchName);

    p.setPen(QColor(u"#000000"_s));
    p.setFont(corpFont);
    p.drawText(QRect(textStartX, y + 16, boxX + boxW - textStartX - 12, 34), Qt::AlignLeft | Qt::AlignVCenter,
               displayCorp);
    p.setFont(addrFont);
    p.drawText(QRect(textStartX, y + 50, boxX + boxW - textStartX - 12, 24), Qt::AlignLeft | Qt::AlignVCenter,
               displayAddr);

    y += 98;
    p.setPen(boldPen);
    p.drawLine(boxX, y, boxX + boxW, y);
    y += 6;

    // 2. Title: SLIP GAJI
    p.setFont(titleFont);
    p.setPen(QColor(u"#000000"_s));
    p.drawText(QRect(boxX, y, boxW, 26), Qt::AlignCenter, u"SLIP GAJI"_s);
    y += 30;

    // 3. Employee Info (2 Columns)
    const int leftLblX = boxX + 10;
    const int leftColX = boxX + 145;
    const int leftValX = boxX + 160;
    const int rightLblX = boxX + static_cast<int>(boxW * 0.57);
    const int rightColX = rightLblX + 140;
    const int rightValX = rightColX + 15;
    const int infoRowH = 22;

    auto drawInfo = [&](int rowIdx, const QString& l1, const QString& v1, const QString& l2 = {},
                        const QString& v2 = {}) {
        const int ry = y + rowIdx * infoRowH;
        p.setFont(bodyFont);
        p.setPen(QColor(u"#000000"_s));
        p.drawText(QRect(leftLblX, ry, 130, infoRowH), Qt::AlignLeft | Qt::AlignVCenter, l1);
        p.drawText(QRect(leftColX, ry, 12, infoRowH), Qt::AlignLeft | Qt::AlignVCenter, u":"_s);
        p.drawText(QRect(leftValX, ry, rightLblX - leftValX - 10, infoRowH), Qt::AlignLeft | Qt::AlignVCenter, v1);
        if (!l2.isEmpty()) {
            p.drawText(QRect(rightLblX, ry, 135, infoRowH), Qt::AlignLeft | Qt::AlignVCenter, l2);
            p.drawText(QRect(rightColX, ry, 12, infoRowH), Qt::AlignLeft | Qt::AlignVCenter, u":"_s);
            p.drawText(QRect(rightValX, ry, boxX + boxW - rightValX - 10, infoRowH),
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

    y += 4 * infoRowH + 10;
    p.setPen(blackPen);
    p.drawLine(boxX, y, boxX + boxW, y);

    // 4. PENERIMAAN | POTONGAN Header
    p.setFont(secFont);
    p.setPen(QColor(u"#000000"_s));
    p.drawText(QRect(boxX + 10, y + 2, midX - boxX - 20, 22), Qt::AlignLeft | Qt::AlignVCenter, u"PENERIMAAN"_s);
    p.drawText(QRect(midX + 10, y + 2, boxX + boxW - midX - 20, 22), Qt::AlignLeft | Qt::AlignVCenter, u"POTONGAN"_s);
    y += 24;
    p.drawLine(boxX, y, boxX + boxW, y);
    y += 6;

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
    const int itemRowH = 22;
    const int earnColonX = boxX + 210;
    const int earnAmtRightX = midX - 110;
    const int dedColonX = midX + 210;
    const int dedAmtRightX = boxX + boxW - 14;

    p.setFont(bodyFont);
    p.setPen(QColor(u"#000000"_s));
    for (int i = 0; i < maxRows; ++i) {
        if (i < earnRows.size()) {
            p.drawText(QRect(boxX + 10, y, earnColonX - boxX - 14, itemRowH), Qt::AlignLeft | Qt::AlignVCenter,
                       earnRows[i].first);
            p.drawText(QRect(earnColonX, y, 12, itemRowH), Qt::AlignLeft | Qt::AlignVCenter, u":"_s);
            p.drawText(QRect(earnColonX + 12, y, earnAmtRightX - (earnColonX + 12), itemRowH),
                       Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(earnRows[i].second, true));
        }
        if (i < dedRows.size()) {
            p.drawText(QRect(midX + 10, y, dedColonX - midX - 14, itemRowH), Qt::AlignLeft | Qt::AlignVCenter,
                       dedRows[i].first);
            p.drawText(QRect(dedColonX, y, 12, itemRowH), Qt::AlignLeft | Qt::AlignVCenter, u":"_s);
            p.drawText(QRect(dedColonX + 12, y, dedAmtRightX - (dedColonX + 12), itemRowH),
                       Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(dedRows[i].second, true));
        }
        y += itemRowH;
    }

    y += 12;
    p.setPen(blackPen);
    p.drawLine(boxX, y, boxX + boxW, y);

    // 6. TOTAL PENERIMAAN | TOTAL POTONGAN
    const double gross = (item && !isBlankTemplate) ? item->grossTotal : 0.0;
    const double dedAndTax = (item && !isBlankTemplate) ? (item->deductionTotal + item->taxTotal + item->ppnTotal) : 0.0;
    const double thp = (item && !isBlankTemplate) ? item->takeHomePay : 0.0;

    p.setFont(boldFont);
    p.drawText(QRect(boxX + 10, y + 2, 190, 24), Qt::AlignLeft | Qt::AlignVCenter, u"TOTAL PENERIMAAN"_s);
    p.drawText(QRect(earnColonX + 12, y + 2, earnAmtRightX - (earnColonX + 12), 24),
               Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(gross, false));

    p.drawText(QRect(midX + 10, y + 2, 190, 24), Qt::AlignLeft | Qt::AlignVCenter, u"TOTAL POTONGAN"_s);
    p.drawText(QRect(dedColonX + 12, y + 2, dedAmtRightX - (dedColonX + 12), 24),
               Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(dedAndTax, false));

    y += 26;
    p.drawLine(boxX, y, boxX + boxW, y);
    y += 12;

    // 7. Take Home Pay + Double Underline
    p.setFont(boldFont);
    p.drawText(QRect(boxX + 36, y, 160, 24), Qt::AlignLeft | Qt::AlignVCenter, u"Take Home Pay"_s);
    p.drawText(QRect(earnColonX + 12, y, earnAmtRightX - (earnColonX + 12), 24),
               Qt::AlignRight | Qt::AlignVCenter, formatSlipNumber(thp, false));
    const int dblLineY = y + 25;
    p.drawLine(boxX + 145, dblLineY, earnAmtRightX + 4, dblLineY);
    p.drawLine(boxX + 145, dblLineY + 3, earnAmtRightX + 4, dblLineY + 3);
    y += 56;

    // 8. Transfer Info & Signature Footer
    p.setFont(bodyFont);
    p.drawText(QRect(boxX + 10, y, 300, 20), Qt::AlignLeft | Qt::AlignVCenter, u"Di transfer Ke:"_s);
    p.drawText(QRect(boxX + 10, y + 24, 300, 20), Qt::AlignLeft | Qt::AlignVCenter, u"Transfer Bank"_s);
    p.drawText(QRect(boxX + 10, y + 46, 300, 20), Qt::AlignLeft | Qt::AlignVCenter,
               (item && !isBlankTemplate) ? item->employeeName : u"________________"_s);
    p.drawText(QRect(boxX + 10, y + 84, 300, 20), Qt::AlignLeft | Qt::AlignVCenter, u"Catatan :"_s);

    const int sig1X = midX + 20;
    const int sig1W = 160;
    const int sig2X = sig1X + sig1W + 24;
    const int sig2W = boxX + boxW - sig2X - 16;

    p.drawText(QRect(sig1X, y, sig1W, 20), Qt::AlignCenter, u"Disetujui Oleh"_s);
    p.drawText(QRect(sig2X, y, sig2W, 20), Qt::AlignCenter, u"Diterima Oleh,"_s);

    QFont ulFont = bodyFont;
    ulFont.setUnderline(true);
    p.setFont(ulFont);
    p.drawText(QRect(sig1X, y + 66, sig1W, 20), Qt::AlignCenter, u"Hendro"_s);
    p.setFont(bodyFont);
    p.drawText(QRect(sig1X, y + 86, sig1W, 20), Qt::AlignCenter, u"Direktur Utama"_s);
    p.drawText(QRect(sig2X, y + 66, sig2W, 20), Qt::AlignCenter,
               (item && !isBlankTemplate) ? item->employeeName : u"________________"_s);

    y += 120;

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
                        bool isBlankTemplate, const QString& corpId, QString* errorOut) {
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
    renderSlipToPainter(p, writer.width(), corpName, branchName, periodLabel, batchNumber, item, isBlankTemplate,
                        corpId);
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
    renderSlipToPainter(p, kA4PreviewWidth, corpName, branchName, batch.periodLabel, batch.batchNumber, &item, false,
                        batch.corporationId);
    p.end();
    return img;
}

bool PdfSlipGenerator::generateBlankTemplatePdf(const QString& outputPath, const QString& corpName,
                                                const QString& branchName, QString* errorOut) {
    return renderSlipToRawPdf(outputPath, corpName, branchName, QString(), QString(), nullptr, true, {}, errorOut);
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
                            batch.corporationId, errorOut)) {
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
