#include "modules/salary/SalaryCsvParser.h"

#include "modules/auth/AuthRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "modules/salary/SalaryXlsxCodec.h"

#include <QFile>
#include <QHash>
#include <QTextStream>
#include <cmath>

using namespace Qt::StringLiterals;

namespace salaryreport::modules::salary {

double SalaryCsvParser::parseIndonesianNumber(const QString& raw) {
    QString s = raw.trimmed();
    if (s.isEmpty() || s == u"-"_s) {
        return 0.0;
    }
    s.remove(u"Rp"_s, Qt::CaseInsensitive);
    s.remove(' ');

    // Format Indonesia: "2.560.000" atau "124.445" -> hapus titik ribuan
    // Jika ada koma desimal (mis "2.560.000,50"), ubah koma ke titik
    if (s.contains(',') && s.contains('.')) {
        s.remove('.');
        s.replace(',', '.');
    } else if (s.count('.') >= 1) {
        // Cek apakah titik adalah pemisah ribuan (3 digit setelah titik terakhir)
        const int lastDot = s.lastIndexOf('.');
        const int afterDot = s.size() - lastDot - 1;
        if (afterDot == 3 || s.count('.') > 1) {
            s.remove('.');
        }
    } else if (s.contains(',')) {
        const int lastComma = s.lastIndexOf(',');
        const int afterComma = s.size() - lastComma - 1;
        if (afterComma == 3 || s.count(',') > 1) {
            s.remove(',');
        } else {
            s.replace(',', '.');
        }
    }

    bool ok = false;
    const double val = s.toDouble(&ok);
    return ok ? val : 0.0;
}

QChar SalaryCsvParser::detectDelimiter(const QString& headerLine) {
    const int commas = headerLine.count(',');
    const int semis = headerLine.count(';');
    const int tabs = headerLine.count('\t');
    if (semis >= commas && semis >= tabs && semis > 0) return ';';
    if (tabs >= commas && tabs >= semis && tabs > 0) return '\t';
    return ',';
}

QStringList SalaryCsvParser::splitCsvLine(const QString& line, QChar delimiter) {
    QStringList fields;
    QString cur;
    bool inQuotes = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line[i];
        if (c == '"') {
            if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
                cur.append('"');
                ++i;
            } else {
                inQuotes = !inQuotes;
            }
        } else if (c == delimiter && !inQuotes) {
            fields.append(cur.trimmed());
            cur.clear();
        } else {
            cur.append(c);
        }
    }
    fields.append(cur.trimmed());
    return fields;
}

CsvParseResult SalaryCsvParser::parseFile(const QString& filePath, const QString& corpId, const QString& branchId,
                                          const QString& profileName, double optionalPpnRate) {
    CsvParseResult result;
    QVector<QStringList> sheetRows;

    if (filePath.endsWith(u".xlsx"_s, Qt::CaseInsensitive) || filePath.endsWith(u".xls"_s, Qt::CaseInsensitive)) {
        QString xlsxErr;
        if (!SalaryXlsxCodec::readSheetRows(filePath, sheetRows, &xlsxErr)) {
            result.error = xlsxErr;
            return result;
        }
        result.headers = sheetRows.first();
    } else {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            result.error = u"Gagal membuka file: %1"_s.arg(filePath);
            return result;
        }

        QTextStream in(&file);
        in.setEncoding(QStringConverter::Utf8);
        QString firstLine;
        while (!in.atEnd()) {
            firstLine = in.readLine();
            if (!firstLine.trimmed().isEmpty()) break;
        }
        if (firstLine.isEmpty()) {
            result.error = u"File kosong."_s;
            return result;
        }
        if (firstLine.startsWith(QChar(0xFEFF))) {
            firstLine.remove(0, 1);
        }

        const QChar delim = detectDelimiter(firstLine);
        result.headers = splitCsvLine(firstLine, delim);
        sheetRows.append(result.headers);
        while (!in.atEnd()) {
            const QString line = in.readLine();
            if (!line.trimmed().isEmpty()) {
                sheetRows.append(splitCsvLine(line, delim));
            }
        }
    }

    master::MasterConfigRepository masterRepo;
    auto mappings = masterRepo.listCsvMappings(corpId, branchId, profileName);
    if (mappings.isEmpty() && !corpId.isEmpty()) mappings = masterRepo.listCsvMappings(corpId, QString(), profileName);
    if (mappings.isEmpty()) mappings = masterRepo.listCsvMappings(QString(), QString(), profileName);

    auto components = masterRepo.listSalaryComponents(corpId, branchId);
    if (components.isEmpty() && !corpId.isEmpty()) components = masterRepo.listSalaryComponents(corpId, QString());
    if (components.isEmpty()) components = masterRepo.listSalaryComponents(QString(), QString());

    auto taxes = masterRepo.listTaxConfigs(corpId, branchId);
    if (taxes.isEmpty() && !corpId.isEmpty()) taxes = masterRepo.listTaxConfigs(corpId, QString());
    if (taxes.isEmpty()) taxes = masterRepo.listTaxConfigs(QString(), QString());

    QHash<QString, master::CsvColumnMappingRecord> mapByHeader;
    for (const auto& m : mappings) {
        if (m.isActive) {
            mapByHeader.insert(m.excelColumnHeader.trimmed().toLower(), m);
        }
    }
    if (mapByHeader.isEmpty()) {
        const struct {
            const char* hdr;
            const char* type;
            const char* key;
        } defaults[] = {
            {"no", "IDENTITY", "row_no"},
            {"id", "IDENTITY", "employee_code"},
            {"nama", "IDENTITY", "employee_name"},
            {"divisi", "IDENTITY", "division_name"},
            {"email", "IDENTITY", "employee_email"},
            {"tgl lahir", "IDENTITY", "birth_date"},
            {"hadir", "IDENTITY", "attendance_days"},
            {"gp", "COMPONENT", "GP"},
            {"jabatan", "COMPONENT", "JABATAN"},
            {"kendaraan", "COMPONENT", "KENDARAAN"},
            {"lain2", "COMPONENT", "LAIN2"},
            {"uang lembur", "COMPONENT", "LEMBUR"},
            {"tunjangan kehadiran", "COMPONENT", "KEHADIRAN"},
            {"thr", "COMPONENT", "THR"},
            {"bonus", "COMPONENT", "BONUS"},
            {"mkn/trans", "COMPONENT", "MAKAN_TRANS"},
            {"denda", "COMPONENT", "DENDA"},
            {"bpjstk", "TAX", "BPJSTK"},
            {"bpjs kesehatan", "TAX", "BPJS_KES"},
            {"pph 21", "TAX", "PPH21"},
            {"ppn", "TAX", "PPN"},
            {"total", "SUMMARY", "gross_total"},
            {"take home", "SUMMARY", "take_home_pay"},
        };
        for (const auto& d : defaults) {
            master::CsvColumnMappingRecord m;
            m.excelColumnHeader = QString::fromLatin1(d.hdr);
            m.targetType = QString::fromLatin1(d.type);
            m.targetKey = QString::fromLatin1(d.key);
            m.isActive = true;
            mapByHeader.insert(m.excelColumnHeader, m);
        }
    }

    QHash<QString, master::SalaryComponentRecord> compByCode;
    for (const auto& c : components) {
        compByCode.insert(c.code.toUpper(), c);
    }

    QHash<QString, master::TaxConfigRecord> taxByCode;
    for (const auto& t : taxes) {
        taxByCode.insert(t.code.toUpper(), t);
    }

    // Index existing accounts by employee_code for auto-matching email & birth_date
    auth::AuthRepository authRepo;
    const auto accounts = authRepo.listAccounts(corpId, branchId);
    QHash<QString, auth::AccountRecord> accByCode;
    for (const auto& a : accounts) {
        accByCode.insert(a.employeeCode.trimmed().toUpper(), a);
    }

    for (int rowIdx = 1; rowIdx < sheetRows.size(); ++rowIdx) {
        const QStringList& cols = sheetRows[rowIdx];
        const int lineNum = rowIdx + 1;
        InvoiceSalaryItemRecord item;
        bool hasExplicitGross = false;
        bool hasExplicitThp = false;
        bool hasExplicitPpn = false;
        double sumEarnings = 0.0;
        double sumDeductions = 0.0;
        double sumTaxes = 0.0;

        for (int i = 0; i < result.headers.size() && i < cols.size(); ++i) {
            const QString hdr = result.headers[i].trimmed();
            const QString hdrKey = hdr.toLower();
            const QString val = cols[i].trimmed();

            if (!mapByHeader.contains(hdrKey)) {
                continue;
            }
            const auto& m = mapByHeader[hdrKey];
            if (m.targetType == u"IDENTITY"_s) {
                if (m.targetKey == u"row_no"_s) {
                    item.rowNo = val.toInt();
                } else if (m.targetKey == u"employee_code"_s) {
                    item.employeeCode = val;
                } else if (m.targetKey == u"employee_name"_s) {
                    item.employeeName = val;
                } else if (m.targetKey == u"employee_email"_s) {
                    item.employeeEmail = val;
                } else if (m.targetKey == u"birth_date"_s) {
                    bool isSerial = false;
                    const double serial = val.toDouble(&isSerial);
                    if (isSerial && serial > 1000.0) {
                        item.birthDate = SalaryXlsxCodec::excelSerialToIsoDate(serial);
                    } else {
                        item.birthDate = val;
                    }
                } else if (m.targetKey == u"division_name"_s) {
                    item.divisionName = val;
                } else if (m.targetKey == u"attendance_days"_s) {
                    item.attendanceDays = parseIndonesianNumber(val);
                }
            } else if (m.targetType == u"COMPONENT"_s) {
                const double amt = parseIndonesianNumber(val);
                const auto comp = compByCode.value(m.targetKey.toUpper());
                InvoiceSalaryComponentItem ci;
                ci.componentId = comp.id;
                ci.componentCode = comp.code.isEmpty() ? m.targetKey.toUpper() : comp.code;
                ci.componentName = comp.name.isEmpty() ? hdr : comp.name;
                ci.category = comp.category.isEmpty() ? u"EARNING"_s : comp.category;
                ci.amount = amt;
                ci.sourceColumnName = hdr;
                item.components.append(ci);

                if (ci.category == u"EARNING"_s) {
                    sumEarnings += amt;
                } else if (ci.category == u"DEDUCTION"_s) {
                    sumDeductions += amt;
                }
            } else if (m.targetType == u"TAX"_s) {
                const double amt = parseIndonesianNumber(val);
                const auto tax = taxByCode.value(m.targetKey.toUpper());
                InvoiceSalaryTaxItem ti;
                ti.taxConfigId = tax.id;
                ti.taxCode = tax.code.isEmpty() ? m.targetKey.toUpper() : tax.code;
                ti.taxName = tax.name.isEmpty() ? hdr : tax.name;
                ti.taxRate = tax.rate;
                ti.taxAmount = amt;
                ti.sourceColumnName = hdr;
                item.taxes.append(ti);

                if (ti.taxCode == u"PPN"_s) {
                    hasExplicitPpn = true;
                    item.ppnTotal += amt;
                } else {
                    sumTaxes += amt;
                }
            } else if (m.targetType == u"SUMMARY"_s) {
                const double amt = parseIndonesianNumber(val);
                if (m.targetKey == u"gross_total"_s) {
                    hasExplicitGross = true;
                    item.grossTotal = amt;
                } else if (m.targetKey == u"take_home_pay"_s) {
                    hasExplicitThp = true;
                    item.takeHomePay = amt;
                }
            }
        }

        if (item.employeeCode.isEmpty() && item.employeeName.isEmpty()) {
            continue;
        }

        if (!hasExplicitGross) {
            item.grossTotal = sumEarnings;
        } else if (std::abs(item.grossTotal - sumEarnings) > 1.0 && sumEarnings > 0.0) {
            result.warnings.append(u"Baris %1 (%2): Total CSV (%3) berbeda dari jumlah komponen (%4)"_s
                                       .arg(lineNum)
                                       .arg(item.employeeCode)
                                       .arg(item.grossTotal, 0, 'f', 0)
                                       .arg(sumEarnings, 0, 'f', 0));
        }

        item.deductionTotal = sumDeductions;
        item.taxTotal = sumTaxes;

        if (!hasExplicitPpn && optionalPpnRate > 0.0) {
            const auto ppnCfg = taxByCode.value(u"PPN"_s);
            const double ppnAmt = std::round(item.grossTotal * (optionalPpnRate / 100.0));
            InvoiceSalaryTaxItem ppnItem;
            ppnItem.taxConfigId = ppnCfg.id;
            ppnItem.taxCode = u"PPN"_s;
            ppnItem.taxName = ppnCfg.name.isEmpty() ? u"PPN"_s : ppnCfg.name;
            ppnItem.taxRate = optionalPpnRate;
            ppnItem.taxBaseAmount = item.grossTotal;
            ppnItem.taxAmount = ppnAmt;
            ppnItem.sourceColumnName = u"AUTO_PPN"_s;
            item.taxes.append(ppnItem);
            item.ppnTotal = ppnAmt;
        }

        if (!hasExplicitThp) {
            item.takeHomePay = item.grossTotal - item.deductionTotal - item.taxTotal;
        }

        // Auto-match account by employee_code
        const QString codeKey = item.employeeCode.trimmed().toUpper();
        if (accByCode.contains(codeKey)) {
            const auto& acc = accByCode[codeKey];
            item.accountId = acc.id;
            item.accountMatched = true;
            if (item.employeeEmail.isEmpty()) item.employeeEmail = acc.email;
            if (item.birthDate.isEmpty()) item.birthDate = acc.birthDate;
        }

        result.items.append(item);
    }

    if (result.items.isEmpty()) {
        result.error = u"Tidak ada baris karyawan valid yang berhasil diparsing."_s;
        return result;
    }

    result.ok = true;
    return result;
}

} // namespace salaryreport::modules::salary
