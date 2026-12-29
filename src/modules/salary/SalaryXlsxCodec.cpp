#include "modules/salary/SalaryXlsxCodec.h"

#include <QByteArray>
#include <QDate>
#include <QFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <cmath>
#include <zip.h>

using namespace Qt::StringLiterals;

namespace salaryreport::modules::salary {

namespace {
bool readZipEntry(zip_t* archive, const char* entryName, QByteArray& outData) {
    zip_stat_t st;
    if (zip_stat(archive, entryName, 0, &st) != 0) return false;
    zip_file_t* zf = zip_fopen(archive, entryName, 0);
    if (!zf) return false;
    outData.resize(static_cast<qsizetype>(st.size));
    zip_int64_t total = 0;
    while (total < static_cast<zip_int64_t>(st.size)) {
        const zip_int64_t n = zip_fread(zf, outData.data() + total, st.size - total);
        if (n <= 0) break;
        total += n;
    }
    zip_fclose(zf);
    outData.resize(static_cast<qsizetype>(total));
    return total == static_cast<zip_int64_t>(st.size);
}

int columnIndexFromRef(const QString& ref) {
    int col = 0;
    for (const QChar ch : ref) {
        if (ch >= QLatin1Char('A') && ch <= QLatin1Char('Z')) {
            col = col * 26 + (ch.unicode() - 'A' + 1);
        } else if (ch >= QLatin1Char('a') && ch <= QLatin1Char('z')) {
            col = col * 26 + (ch.unicode() - 'a' + 1);
        } else {
            break;
        }
    }
    return col > 0 ? (col - 1) : -1;
}

QString colLetters(int index) {
    QString out;
    int n = index + 1;
    while (n > 0) {
        const int rem = (n - 1) % 26;
        out.prepend(QChar('A' + rem));
        n = (n - 1) / 26;
    }
    return out;
}

QStringList parseSharedStrings(const QByteArray& xmlBytes) {
    QStringList strings;
    QXmlStreamReader xml(xmlBytes);
    bool inSi = false;
    QString current;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            if (xml.name() == u"si"_s) {
                inSi = true;
                current.clear();
            } else if (inSi && xml.name() == u"t"_s) {
                current += xml.readElementText(QXmlStreamReader::IncludeChildElements);
            }
        } else if (xml.isEndElement() && xml.name() == u"si"_s) {
            strings.append(current);
            inSi = false;
        }
    }
    return strings;
}

bool parseSpreadsheetMlRows(const QByteArray& xmlBytes, QVector<QStringList>& outRows) {
    QXmlStreamReader xml(xmlBytes);
    QStringList currentRow;
    bool inRow = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            if (xml.name() == u"Row"_s) {
                inRow = true;
                currentRow.clear();
            } else if (inRow && xml.name() == u"Data"_s) {
                currentRow.append(xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed());
            }
        } else if (xml.isEndElement() && xml.name() == u"Row"_s) {
            if (!currentRow.isEmpty()) outRows.append(currentRow);
            inRow = false;
        }
    }
    return !outRows.isEmpty();
}

bool addZipStringEntry(zip_t* archive, const char* entryName, const QByteArray& data, QString* errorOut) {
    void* buf = std::malloc(static_cast<size_t>(data.size()));
    if (!buf) {
        if (errorOut) *errorOut = u"Alokasi memori ZIP gagal."_s;
        return false;
    }
    std::memcpy(buf, data.constData(), static_cast<size_t>(data.size()));
    zip_source_t* src = zip_source_buffer(archive, buf, static_cast<zip_uint64_t>(data.size()), 1);
    if (!src) {
        std::free(buf);
        if (errorOut) *errorOut = u"Gagal membuat buffer ZIP untuk %1."_s.arg(QString::fromLatin1(entryName));
        return false;
    }
    if (zip_file_add(archive, entryName, src, ZIP_FL_OVERWRITE | ZIP_FL_ENC_UTF_8) < 0) {
        zip_source_free(src);
        if (errorOut) *errorOut = u"Gagal menulis %1 ke arsip XLSX."_s.arg(QString::fromLatin1(entryName));
        return false;
    }
    return true;
}
} // namespace

QString SalaryXlsxCodec::excelSerialToIsoDate(double serial) {
    if (serial < 1.0 || serial > 100000.0) return QString();
    int days = static_cast<int>(std::floor(serial));
    if (days > 59) --days; // Excel 1900 leap-year bug
    const QDate d = QDate(1899, 12, 31).addDays(days);
    return d.isValid() ? d.toString(Qt::ISODate) : QString();
}

bool SalaryXlsxCodec::readSheetRows(const QString& filePath, QVector<QStringList>& outRows, QString* errorOut) {
    outRows.clear();

    if (filePath.endsWith(u".xls"_s, Qt::CaseInsensitive)) {
        QFile f(filePath);
        if (!f.open(QIODevice::ReadOnly)) {
            if (errorOut) *errorOut = u"Gagal membuka file Excel: %1"_s.arg(f.errorString());
            return false;
        }
        const QByteArray bytes = f.readAll();
        if (bytes.contains("<Workbook") && parseSpreadsheetMlRows(bytes, outRows)) {
            return true;
        }
        if (errorOut) {
            *errorOut = u"File .xls biner lama tidak didukung langsung. Simpan ulang file sebagai .xlsx."_s;
        }
        return false;
    }

    int errCode = 0;
    const QByteArray nativePath = QFile::encodeName(filePath);
    zip_t* archive = zip_open(nativePath.constData(), ZIP_RDONLY, &errCode);
    if (!archive) {
        if (errorOut) *errorOut = u"Gagal membuka file Excel (.xlsx), kode error ZIP: %1"_s.arg(errCode);
        return false;
    }

    QStringList sharedStrings;
    QByteArray ssBytes;
    if (readZipEntry(archive, "xl/sharedStrings.xml", ssBytes)) {
        sharedStrings = parseSharedStrings(ssBytes);
    }

    QByteArray sheetBytes;
    if (!readZipEntry(archive, "xl/worksheets/sheet1.xml", sheetBytes)) {
        zip_close(archive);
        if (errorOut) *errorOut = u"Worksheet xl/worksheets/sheet1.xml tidak ditemukan di file .xlsx."_s;
        return false;
    }
    zip_close(archive);

    QXmlStreamReader xml(sheetBytes);
    QStringList currentRow;
    bool inRow = false;
    int nextCol = 0;
    QString cellType;
    int cellCol = -1;

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const auto tag = xml.name();
            if (tag == u"row"_s) {
                inRow = true;
                currentRow.clear();
                nextCol = 0;
            } else if (inRow && tag == u"c"_s) {
                const auto attrs = xml.attributes();
                cellType = attrs.value(u"t"_s).toString();
                const int parsedCol = columnIndexFromRef(attrs.value(u"r"_s).toString());
                cellCol = (parsedCol >= 0) ? parsedCol : nextCol;
                nextCol = cellCol + 1;
                while (currentRow.size() <= cellCol) currentRow.append(QString());
            } else if (inRow && tag == u"v"_s && cellCol >= 0) {
                const QString raw = xml.readElementText();
                if (cellType == u"s"_s) {
                    bool okIdx = false;
                    const int idx = raw.toInt(&okIdx);
                    currentRow[cellCol] = (okIdx && idx >= 0 && idx < sharedStrings.size()) ? sharedStrings[idx] : raw;
                } else {
                    currentRow[cellCol] = raw;
                }
            } else if (inRow && tag == u"is"_s && cellCol >= 0) {
                QString inlineText;
                while (!(xml.isEndElement() && xml.name() == u"is"_s) && !xml.atEnd()) {
                    xml.readNext();
                    if (xml.isStartElement() && xml.name() == u"t"_s) {
                        inlineText += xml.readElementText(QXmlStreamReader::IncludeChildElements);
                    }
                }
                currentRow[cellCol] = inlineText;
            }
        } else if (xml.isEndElement() && xml.name() == u"row"_s) {
            bool anyNonEmpty = false;
            for (const QString& cell : currentRow) {
                if (!cell.trimmed().isEmpty()) {
                    anyNonEmpty = true;
                    break;
                }
            }
            if (anyNonEmpty) outRows.append(currentRow);
            inRow = false;
            cellCol = -1;
        }
    }

    if (outRows.isEmpty()) {
        if (errorOut) *errorOut = u"Sheet1 pada file Excel kosong."_s;
        return false;
    }
    return true;
}

bool SalaryXlsxCodec::writeTemplateXlsx(const QString& filePath, const QStringList& headers,
                                          const QVector<QStringList>& sampleRows, QString* errorOut) {
    int errCode = 0;
    const QByteArray nativePath = QFile::encodeName(filePath);
    zip_t* archive = zip_open(nativePath.constData(), ZIP_CREATE | ZIP_TRUNCATE, &errCode);
    if (!archive) {
        if (errorOut) *errorOut = u"Gagal membuat file Excel (.xlsx), kode ZIP: %1"_s.arg(errCode);
        return false;
    }

    const QByteArray contentTypes =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
        "</Types>";

    const QByteArray rootRels =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships>";

    const QByteArray wbRels =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "</Relationships>";

    const QByteArray workbook =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheets><sheet name=\"Payroll\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
        "</workbook>";

    const QByteArray styles =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
        "<font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
        "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFEFF6FF\"/></patternFill></fill></fills>"
        "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"2\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"1\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\"/>"
        "</cellXfs>"
        "</styleSheet>";

    QByteArray sheetXml;
    {
        QXmlStreamWriter w(&sheetXml);
        w.writeStartDocument(u"1.0"_s, true);
        w.writeStartElement(u"worksheet"_s);
        w.writeDefaultNamespace(u"http://schemas.openxmlformats.org/spreadsheetml/2006/main"_s);

        w.writeStartElement(u"cols"_s);
        for (int c = 0; c < headers.size(); ++c) {
            int len = headers[c].size();
            for (const auto& sr : sampleRows) {
                if (c < sr.size()) len = qMax(len, sr[c].size());
            }
            const int width = qBound(10, len + 5, 36);
            w.writeStartElement(u"col"_s);
            w.writeAttribute(u"min"_s, QString::number(c + 1));
            w.writeAttribute(u"max"_s, QString::number(c + 1));
            w.writeAttribute(u"width"_s, QString::number(width));
            w.writeAttribute(u"customWidth"_s, u"1"_s);
            w.writeEndElement();
        }
        w.writeEndElement();

        w.writeStartElement(u"sheetData"_s);
        auto writeRow = [&](int rowNum, const QStringList& vals, bool isHeader) {
            w.writeStartElement(u"row"_s);
            w.writeAttribute(u"r"_s, QString::number(rowNum));
            for (int c = 0; c < vals.size(); ++c) {
                const QString cellRef = colLetters(c) + QString::number(rowNum);
                const QString& v = vals[c];
                bool isNum = false;
                if (!isHeader) {
                    (void)v.toDouble(&isNum);
                }
                w.writeStartElement(u"c"_s);
                w.writeAttribute(u"r"_s, cellRef);
                if (isHeader) w.writeAttribute(u"s"_s, u"1"_s);
                if (isNum && !v.trimmed().isEmpty()) {
                    w.writeTextElement(u"v"_s, v.trimmed());
                } else {
                    w.writeAttribute(u"t"_s, u"inlineStr"_s);
                    w.writeStartElement(u"is"_s);
                    w.writeTextElement(u"t"_s, v);
                    w.writeEndElement();
                }
                w.writeEndElement();
            }
            w.writeEndElement();
        };

        writeRow(1, headers, true);
        for (int i = 0; i < sampleRows.size(); ++i) {
            writeRow(i + 2, sampleRows[i], false);
        }
        w.writeEndElement();
        w.writeEndElement();
        w.writeEndDocument();
    }

    const bool ok = addZipStringEntry(archive, "[Content_Types].xml", contentTypes, errorOut) &&
                    addZipStringEntry(archive, "_rels/.rels", rootRels, errorOut) &&
                    addZipStringEntry(archive, "xl/_rels/workbook.xml.rels", wbRels, errorOut) &&
                    addZipStringEntry(archive, "xl/workbook.xml", workbook, errorOut) &&
                    addZipStringEntry(archive, "xl/styles.xml", styles, errorOut) &&
                    addZipStringEntry(archive, "xl/worksheets/sheet1.xml", sheetXml, errorOut);

    if (zip_close(archive) != 0) {
        if (errorOut && errorOut->isEmpty()) *errorOut = u"Gagal menutup arsip XLSX."_s;
        return false;
    }
    return ok;
}

} // namespace salaryreport::modules::salary
