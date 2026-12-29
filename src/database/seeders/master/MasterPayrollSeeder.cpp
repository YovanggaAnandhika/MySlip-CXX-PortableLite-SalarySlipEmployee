#include "database/seeders/master/MasterPayrollSeeder.h"

#include "core/crypto/PasswordHasher.h"

using namespace Qt::StringLiterals;

namespace salaryreport::database::seeders::master {

DbResult MasterPayrollSeeder::seed(const QString& corpId, const QString& branchId) {
    auto& db = DatabaseManager::instance();

    // 1. Komponen Gaji (sesuai kolom CSV lampiran)
    struct CompSeed {
        const char* code;
        const char* name;
        const char* cat;
        int order;
    };
    const CompSeed comps[] = {
        {"GP", "Gaji Pokok", "EARNING", 1},
        {"JABATAN", "Tunjangan Jabatan", "EARNING", 2},
        {"KENDARAAN", "Tunjangan Kendaraan", "EARNING", 3},
        {"LAIN2", "Tunjangan Lain-lain", "EARNING", 4},
        {"LEMBUR", "Uang Lembur", "EARNING", 5},
        {"KEHADIRAN", "Tunjangan Kehadiran", "EARNING", 6},
        {"THR", "THR", "EARNING", 7},
        {"BONUS", "Bonus", "EARNING", 8},
        {"MAKAN_TRANS", "Uang Makan / Transport", "EARNING", 9},
        {"DENDA", "Denda", "DEDUCTION", 10},
    };
    for (const auto& c : comps) {
        const QString cid = core::PasswordHasher::generateUuid();
        auto rc = db.execPrepared(
            u"INSERT OR IGNORE INTO salary_components(id, corporation_id, branch_id, code, name, category, sort_order) "
            "VALUES(?, ?, ?, ?, ?, ?, ?);"_s,
            {cid, corpId, branchId, QString::fromLatin1(c.code), QString::fromUtf8(c.name),
             QString::fromLatin1(c.cat), c.order});
        if (!rc.ok) return rc;
    }

    // 2. Pengaturan Pajak (BPJSTK, BPJS Kesehatan, PPh 21, PPN)
    struct TaxSeed {
        const char* code;
        const char* name;
        double rate;
        int deductThp;
        int active;
    };
    const TaxSeed taxes[] = {
        {"BPJSTK", "BPJS Ketenagakerjaan", 2.0, 1, 1},
        {"BPJS_KES", "BPJS Kesehatan", 1.0, 1, 1},
        {"PPH21", "PPh 21", 0.0, 1, 1},
        {"PPN", "PPN", 11.0, 0, 0},
    };
    for (const auto& t : taxes) {
        const QString tid = core::PasswordHasher::generateUuid();
        auto rt = db.execPrepared(
            u"INSERT OR IGNORE INTO tax_configs(id, corporation_id, branch_id, code, name, tax_type, rate, is_deduction_from_thp, is_default_active) "
            "VALUES(?, ?, ?, ?, ?, 'PERCENTAGE', ?, ?, ?);"_s,
            {tid, corpId, branchId, QString::fromLatin1(t.code), QString::fromUtf8(t.name),
             t.rate, t.deductThp, t.active});
        if (!rt.ok) return rt;
    }

    // 3. Mapping Kolom Excel/CSV Default
    struct MapSeed {
        const char* header;
        const char* type;
        const char* key;
        int req;
        int order;
    };
    const MapSeed maps[] = {
        {"No", "IDENTITY", "row_no", 0, 1},
        {"ID", "IDENTITY", "employee_code", 1, 2},
        {"Nama", "IDENTITY", "employee_name", 1, 3},
        {"Divisi", "IDENTITY", "division_name", 0, 4},
        {"GP", "COMPONENT", "GP", 0, 5},
        {"Jabatan", "COMPONENT", "JABATAN", 0, 6},
        {"Kendaraan", "COMPONENT", "KENDARAAN", 0, 7},
        {"Lain2", "COMPONENT", "LAIN2", 0, 8},
        {"Uang lembur", "COMPONENT", "LEMBUR", 0, 9},
        {"Tunjangan Kehadiran", "COMPONENT", "KEHADIRAN", 0, 10},
        {"THR", "COMPONENT", "THR", 0, 11},
        {"Bonus", "COMPONENT", "BONUS", 0, 12},
        {"Hadir", "IDENTITY", "attendance_days", 0, 13},
        {"Mkn/Trans", "COMPONENT", "MAKAN_TRANS", 0, 14},
        {"Total", "SUMMARY", "gross_total", 0, 15},
        {"Denda", "COMPONENT", "DENDA", 0, 16},
        {"BPJSTK", "TAX", "BPJSTK", 0, 17},
        {"BPJS Kesehatan", "TAX", "BPJS_KES", 0, 18},
        {"PPH 21", "TAX", "PPH21", 0, 19},
        {"PPN", "TAX", "PPN", 0, 20},
        {"Take Home", "SUMMARY", "take_home_pay", 1, 21},
    };
    for (const auto& m : maps) {
        const QString mid = core::PasswordHasher::generateUuid();
        auto rm = db.execPrepared(
            u"INSERT OR IGNORE INTO csv_column_mappings(id, corporation_id, branch_id, profile_name, excel_column_header, target_type, target_key, is_required, sort_order) "
            "VALUES(?, ?, ?, 'Default', ?, ?, ?, ?, ?);"_s,
            {mid, corpId, branchId, QString::fromUtf8(m.header), QString::fromLatin1(m.type),
             QString::fromLatin1(m.key), m.req, m.order});
        if (!rm.ok) return rm;
    }

    return {true, {}};
}

} // namespace salaryreport::database::seeders::master
