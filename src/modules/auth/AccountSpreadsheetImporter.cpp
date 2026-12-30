#include "modules/auth/AccountSpreadsheetImporter.h"

#include "modules/salary/SalaryXlsxCodec.h"

#include <QDate>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace salaryreport::modules::auth {

namespace {
QString normHeader(const QString& h) {
    QString s = h.trimmed().toLower();
    s.replace(QRegularExpression(u"[^a-z0-9]+"_s), u"_"_s);
    while (s.startsWith(QLatin1Char('_'))) s.remove(0, 1);
    while (s.endsWith(QLatin1Char('_'))) s.chop(1);
    return s;
}

int findCol(const QStringList& normHeaders, const QStringList& aliases) {
    for (const auto& a : aliases) {
        const int idx = normHeaders.indexOf(a);
        if (idx >= 0) return idx;
    }
    return -1;
}

QString cellAt(const QStringList& row, int idx) {
    return (idx >= 0 && idx < row.size()) ? row[idx].trimmed() : QString();
}
} // namespace

QStringList AccountSpreadsheetImporter::standardHeaders() {
    return {
        u"Kode Karyawan"_s, u"Username"_s,  u"Nama Lengkap"_s, u"Email Slip"_s,
        u"Tanggal Lahir"_s, u"Departemen"_s, u"Divisi"_s,       u"Jabatan"_s,
        u"Role"_s,          u"Password"_s,   u"Status Aktif"_s,
    };
}

QString AccountSpreadsheetImporter::normalizeDateIso(const QString& raw) {
    const QString t = raw.trimmed();
    if (t.isEmpty()) return {};

    bool isNum = false;
    const double serial = t.toDouble(&isNum);
    if (isNum && serial > 1000.0 && serial < 100000.0) {
        const QString iso = salary::SalaryXlsxCodec::excelSerialToIsoDate(serial);
        if (!iso.isEmpty()) return iso;
    }

    QDate d = QDate::fromString(t, Qt::ISODate);
    if (!d.isValid()) d = QDate::fromString(t, u"dd-MM-yyyy"_s);
    if (!d.isValid()) d = QDate::fromString(t, u"dd/MM/yyyy"_s);
    if (!d.isValid()) d = QDate::fromString(t, u"yyyy/MM/dd"_s);
    if (!d.isValid()) d = QDate::fromString(t, u"d/M/yyyy"_s);
    if (!d.isValid()) d = QDate::fromString(t, u"d-M-yyyy"_s);
    return d.isValid() ? d.toString(Qt::ISODate) : t;
}

AccountImportParseResult AccountSpreadsheetImporter::parseExcelFile(const QString& filePath) {
    AccountImportParseResult res;
    QVector<QStringList> sheetRows;
    QString err;
    if (!salary::SalaryXlsxCodec::readSheetRows(filePath, sheetRows, &err)) {
        res.error = err.isEmpty() ? u"Gagal membaca file Excel."_s : err;
        return res;
    }
    if (sheetRows.size() < 2) {
        res.error = u"File Excel kosong atau tidak memiliki baris data."_s;
        return res;
    }

    QStringList normHeaders;
    normHeaders.reserve(sheetRows[0].size());
    for (const auto& h : sheetRows[0]) {
        normHeaders.append(normHeader(h));
    }

    const int cCode = findCol(normHeaders, {u"kode_karyawan"_s, u"id_karyawan"_s, u"nik"_s, u"employee_code"_s, u"kode"_s, u"id"_s});
    const int cUser = findCol(normHeaders, {u"username"_s, u"user"_s});
    const int cName = findCol(normHeaders, {u"nama_lengkap"_s, u"nama_karyawan"_s, u"nama"_s, u"full_name"_s});
    const int cEmail = findCol(normHeaders, {u"email_slip"_s, u"email"_s, u"employee_email"_s});
    const int cBirth = findCol(normHeaders, {u"tanggal_lahir"_s, u"tgl_lahir"_s, u"birth_date"_s});
    const int cDept = findCol(normHeaders, {u"departemen"_s, u"department"_s, u"dept"_s});
    const int cDiv = findCol(normHeaders, {u"divisi"_s, u"division"_s});
    const int cJob = findCol(normHeaders, {u"jabatan"_s, u"job_title"_s, u"posisi"_s});
    const int cRole = findCol(normHeaders, {u"role"_s, u"hak_akses"_s});
    const int cPass = findCol(normHeaders, {u"password"_s, u"kata_sandi"_s});
    const int cActive = findCol(normHeaders, {u"status_aktif"_s, u"aktif"_s, u"is_active"_s, u"status"_s});

    if (cCode < 0 || cName < 0) {
        res.error = u"Header wajib tidak ditemukan (minimal kolom 'Kode Karyawan' dan 'Nama Lengkap')."_s;
        return res;
    }

    for (int r = 1; r < sheetRows.size(); ++r) {
        const auto& row = sheetRows[r];
        const QString code = cellAt(row, cCode);
        const QString name = cellAt(row, cName);
        if (code.isEmpty() && name.isEmpty()) continue;
        if (code.isEmpty() || name.isEmpty()) {
            res.warnings.append(u"Baris %1 dilewati: Kode Karyawan atau Nama Lengkap kosong."_s.arg(r + 1));
            continue;
        }

        AccountImportRow item;
        item.rowNo = r + 1;
        item.employeeCode = code;
        item.fullName = name;
        item.username = cellAt(row, cUser);
        if (item.username.isEmpty()) {
            QString u = code.toLower();
            u.replace(QRegularExpression(u"[^a-z0-9._-]"_s), u"_"_s);
            item.username = u;
        }
        item.email = cellAt(row, cEmail);
        item.birthDate = normalizeDateIso(cellAt(row, cBirth));
        item.departmentName = cellAt(row, cDept);
        item.divisionName = cellAt(row, cDiv);
        item.jobTitleName = cellAt(row, cJob);
        item.roleName = cellAt(row, cRole);
        item.passwordPlain = cellAt(row, cPass);

        const QString activeStr = cellAt(row, cActive).toUpper();
        item.isActive = !(activeStr == u"TIDAK"_s || activeStr == u"NONAKTIF"_s || activeStr == u"NO"_s ||
                          activeStr == u"0"_s || activeStr == u"FALSE"_s);

        res.rows.append(item);
    }

    if (res.rows.isEmpty()) {
        res.error = u"Tidak ada baris karyawan valid yang dapat diimpor."_s;
        return res;
    }

    res.ok = true;
    return res;
}

} // namespace salaryreport::modules::auth
