#include "database/seeders/auth/AuthSeeder.h"

#include "core/crypto/PasswordHasher.h"

#include <QDate>
#include <QDateTime>
#include <sqlite3.h>

using namespace Qt::StringLiterals;

namespace salaryreport::database::seeders::auth {

DbResult AuthSeeder::seed(const QString& corpId, const QString& branchId) {
    auto& db = DatabaseManager::instance();

    struct PermSeed {
        const char* group;
        const char* code;
        const char* name;
        const char* desc;
    };
    const PermSeed perms[] = {
        // Akses bertingkat (root & per modul/sub-modul)
        {"SYSTEM", "*", "Akses Penuh Semua Modul",
         "Mengizinkan seluruh modul, sub-modul, dan semua aksi termasuk hapus semua data"},
        {"SYSTEM", "system.*", "Semua Aksi Sistem",
         "Akses penuh aksi tingkat sistem termasuk hapus semua data"},
        {"SYSTEM", "system.delete_all", "Hapus Semua Data Tabel",
         "Menampilkan aksi klik kanan Hapus Semua Data dengan konfirmasi di seluruh modul"},

        // Modul Data Gaji & Sub-modul
        {"SALARY", "salary.*", "Semua Aksi Data Gaji",
         "Akses penuh ke seluruh sub-modul dan aksi Data Gaji (lihat, import, PDF, email, hapus)"},
        {"SALARY", "salary.pdf.*", "Semua Aksi Slip PDF",
         "Akses penuh pratinjau dan unduh slip gaji PDF"},
        {"SALARY", "salary.email.*", "Semua Aksi Email Slip",
         "Akses penuh pengiriman slip gaji via email"},
        {"SALARY", "salary.view", "Lihat Data Gaji", "Melihat daftar batch dan rincian gaji karyawan"},
        {"SALARY", "salary.import", "Import Excel Gaji", "Mengunggah dan memparsing file .xlsx/.xls gaji bulanan"},
        {"SALARY", "salary.delete", "Hapus Batch Gaji", "Menghapus satu batch gaji beserta rincian slipnya"},
        {"SALARY", "salary.delete_all", "Hapus Semua Data Gaji", "Menghapus seluruh batch gaji pada scope aktif"},
        {"SALARY", "salary.pdf.download", "Unduh Slip PDF", "Mengunduh template PDF kosong dan slip gaji berpassword"},
        {"SALARY", "salary.pdf.preview", "Preview Slip PDF", "Melihat pratinjau rincian slip gaji karyawan"},
        {"SALARY", "salary.email.send", "Kirim Slip Email", "Mengirim slip gaji PDF ke email karyawan via SMTP"},

        // Modul Akun, Role & Sesi (Sub-modul)
        {"AUTH", "auth.*", "Semua Aksi Akun & Keamanan",
         "Akses penuh ke sub-modul Karyawan & Akun, Role & Permission, serta Sesi Login"},
        {"AUTH", "auth.account.*", "Semua Aksi Akun Karyawan",
         "Akses penuh lihat, tambah, ubah, dan hapus akun karyawan"},
        {"AUTH", "auth.role.*", "Semua Aksi Role & Akses",
         "Akses penuh melihat dan mengelola role serta mapping akun"},
        {"AUTH", "auth.permission.*", "Semua Aksi Daftar Permission",
         "Akses penuh melihat dan mengelola daftar kode permission"},
        {"AUTH", "auth.session.*", "Semua Aksi Sesi Login",
         "Akses penuh melihat dan mencabut sesi login aktif"},
        {"AUTH", "master.account.manage", "Kelola Akun & Role", "Akses penuh manajemen akun, role, dan permission"},
        {"AUTH", "auth.account.view", "Lihat Daftar Akun", "Melihat daftar karyawan dan akun login"},
        {"AUTH", "auth.account.create", "Tambah Akun Karyawan", "Membuat akun karyawan baru"},
        {"AUTH", "auth.account.edit", "Ubah Akun Karyawan", "Mengubah data karyawan, jabatan, dan password akun"},
        {"AUTH", "auth.account.delete", "Hapus Akun Karyawan", "Menghapus akun karyawan tertentu"},
        {"AUTH", "auth.role.view", "Lihat Role & Permission", "Melihat daftar role, grup role, dan daftar permission"},
        {"AUTH", "auth.role.manage", "Kelola Role & Akses", "Menambah, mengubah, atau menghapus role serta mapping akun"},
        {"AUTH", "auth.permission.manage", "Kelola Daftar Permission", "Menambah, mengubah, atau menghapus kode permission"},
        {"AUTH", "auth.session.view", "Monitoring Sesi Login", "Melihat daftar sesi login aktif"},
        {"AUTH", "auth.session.revoke", "Putuskan Sesi Login", "Menghapus atau mencabut sesi login aktif"},

        // Modul Master Data (Sub-modul)
        {"MASTER", "master.*", "Semua Aksi Master Data",
         "Akses penuh ke seluruh sub-modul Master (Perusahaan, Cabang, Org, Komponen, Pajak, Excel)"},
        {"MASTER", "master.corp.*", "Semua Aksi Perusahaan", "Akses penuh sub-modul perusahaan"},
        {"MASTER", "master.branch.*", "Semua Aksi Cabang", "Akses penuh sub-modul cabang"},
        {"MASTER", "master.dept.*", "Semua Aksi Departemen", "Akses penuh sub-modul departemen"},
        {"MASTER", "master.division.*", "Semua Aksi Divisi", "Akses penuh sub-modul divisi"},
        {"MASTER", "master.job.*", "Semua Aksi Jabatan", "Akses penuh sub-modul jabatan"},
        {"MASTER", "master.component.*", "Semua Aksi Komponen Gaji", "Akses penuh sub-modul komponen gaji"},
        {"MASTER", "master.tax.*", "Semua Aksi Pajak", "Akses penuh sub-modul konfigurasi pajak"},
        {"MASTER", "master.csv_mapping.*", "Semua Aksi Mapping Excel", "Akses penuh sub-modul mapping kolom Excel"},
        {"MASTER", "master.org.manage", "Kelola Semua Master Data",
         "Mengelola Perusahaan, Cabang, Dept, Divisi, Jabatan, Komponen, Pajak, & Kolom Excel"},
        {"MASTER", "master.corp.manage", "Sub-modul Perusahaan", "Kelola data perusahaan (corporations)"},
        {"MASTER", "master.branch.manage", "Sub-modul Cabang", "Kelola data cabang (branches)"},
        {"MASTER", "master.dept.manage", "Sub-modul Departemen", "Kelola data departemen"},
        {"MASTER", "master.division.manage", "Sub-modul Divisi", "Kelola data divisi"},
        {"MASTER", "master.job.manage", "Sub-modul Jabatan", "Kelola data jabatan (job titles)"},
        {"MASTER", "master.component.manage", "Sub-modul Komponen Gaji", "Kelola komponen pendapatan & potongan gaji"},
        {"MASTER", "master.tax.manage", "Sub-modul Pajak (PPN/PPh)", "Kelola konfigurasi tarif pajak"},
        {"MASTER", "master.csv_mapping.manage", "Sub-modul Mapping Excel", "Kelola mapping header kolom import Excel"},

        // Modul SMTP
        {"SMTP", "smtp.*", "Semua Aksi Konfigurasi SMTP",
         "Akses penuh ke sub-modul Konfigurasi SMTP dan pengiriman uji coba"},
        {"SMTP", "smtp.test.*", "Semua Aksi Uji SMTP", "Akses penuh pengiriman uji coba SMTP"},
        {"SMTP", "config.*", "Semua Aksi Konfigurasi", "Akses penuh pengaturan konfigurasi"},
        {"SMTP", "config.smtp.*", "Semua Aksi Profil SMTP", "Akses penuh pengelolaan profil SMTP"},
        {"SMTP", "config.smtp.manage", "Kelola Konfigurasi SMTP", "Mengelola profil SMTP pengirim email slip gaji"},
        {"SMTP", "smtp.test.send", "Uji Kirim Email SMTP", "Mengirim email uji coba koneksi SMTP"},
    };

    for (const auto& p : perms) {
        auto r = db.execPrepared(
            u"INSERT OR IGNORE INTO accounts_permissions_lists(id, corporation_id, branch_id, group_code, code, name, description) "
            "VALUES(?, ?, ?, ?, ?, ?, ?);"_s,
            {core::PasswordHasher::generateUuid(), corpId, branchId, QString::fromLatin1(p.group),
             QString::fromLatin1(p.code), QString::fromUtf8(p.name), QString::fromUtf8(p.desc)});
        if (!r.ok) return r;
    }

    auto rRole = db.execPrepared(
        u"INSERT OR IGNORE INTO accounts_permissions_role(id, corporation_id, branch_id, code, name, description, is_system) "
        "VALUES(?, ?, ?, 'SUPER_ADMIN', 'Super Administrator', 'Akses penuh seluruh modul SALARYREPORT', 1);"_s,
        {core::PasswordHasher::generateUuid(), corpId, branchId});
    if (!rRole.ok) return rRole;

    QString actualAdminRoleId;
    db.query(
        u"SELECT id FROM accounts_permissions_role WHERE corporation_id=? AND branch_id=? AND code='SUPER_ADMIN';"_s,
        {corpId, branchId}, [&](sqlite3_stmt* s) { actualAdminRoleId = DatabaseManager::colText(s, 0); });

    QStringList permIds;
    db.query(u"SELECT id FROM accounts_permissions_lists WHERE corporation_id=? AND branch_id=?;"_s, {corpId, branchId},
             [&](sqlite3_stmt* s) { permIds.append(DatabaseManager::colText(s, 0)); });

    for (const QString& pid : permIds) {
        auto rrp = db.execPrepared(
            u"INSERT OR IGNORE INTO accounts_role_permissions(role_id, permission_id, corporation_id, branch_id) "
            "VALUES(?, ?, ?, ?);"_s,
            {actualAdminRoleId, pid, corpId, branchId});
        if (!rrp.ok) return rrp;
    }

    return {true, {}};
}

DbResult AuthSeeder::seedBase(const QString& corpId, const QString& branchId, QString& outAdminAccountId,
                              const QString& adminUsername, const QString& adminPassword) {
    auto r = seed(corpId, branchId);
    if (!r.ok) return r;

    const QString safeUser = adminUsername.trimmed().isEmpty() ? u"admin"_s : adminUsername.trimmed();
    const QString safePass = adminPassword.isEmpty() ? u"admin123"_s : adminPassword;
    const QString hash = core::PasswordHasher::hashPassword(safePass);

    auto& db = DatabaseManager::instance();
    db.query(u"SELECT id FROM accounts WHERE employee_code='ADMIN-001' OR username=? LIMIT 1;"_s, {safeUser},
             [&](sqlite3_stmt* s) { outAdminAccountId = DatabaseManager::colText(s, 0); });
    if (outAdminAccountId.isEmpty()) {
        outAdminAccountId = core::PasswordHasher::generateUuid();
        auto ra = db.execPrepared(
            u"INSERT INTO accounts(id, corporation_id, branch_id, employee_code, username, full_name, email, birth_date, password_hash) "
            "VALUES(?, ?, ?, 'ADMIN-001', ?, 'Administrator HRD', 'hrd@hgs.co.id', '1990-01-01', ?);"_s,
            {outAdminAccountId, corpId, branchId, safeUser, hash});
        if (!ra.ok) return ra;

        QString roleId;
        db.query(
            u"SELECT id FROM accounts_permissions_role WHERE corporation_id=? AND branch_id=? AND code='SUPER_ADMIN';"_s,
            {corpId, branchId}, [&](sqlite3_stmt* s) { roleId = DatabaseManager::colText(s, 0); });
        if (!roleId.isEmpty()) {
            auto rar = db.execPrepared(
                u"INSERT OR IGNORE INTO accounts_role(account_id, role_id, corporation_id, branch_id) VALUES(?, ?, ?, ?);"_s,
                {outAdminAccountId, roleId, corpId, branchId});
            if (!rar.ok) return rar;
        }
    } else {
        auto ru = db.execPrepared(
            u"UPDATE accounts SET username=?, password_hash=?, updated_at=datetime('now') WHERE id=?;"_s,
            {safeUser, hash, outAdminAccountId});
        if (!ru.ok) return ru;
    }
    return {true, {}};
}

DbResult AuthSeeder::seedDemo(const organization::OrgSeedIds& org, QString& outAdminAccountId,
                              const QString& adminUsername, const QString& adminPassword) {
    auto baseRes = seedBase(org.corpId, org.branchId, outAdminAccountId, adminUsername, adminPassword);
    if (!baseRes.ok) return baseRes;

    auto& db = DatabaseManager::instance();

    // Extra roles: HR_PAYROLL, FINANCE, EMPLOYEE
    struct RoleSeed {
        const char* code;
        const char* name;
        const char* desc;
    };
    const RoleSeed extraRoles[] = {
        {"HR_PAYROLL", "HRD & Payroll", "Import CSV gaji, unduh PDF, dan kirim slip via SMTP"},
        {"FINANCE", "Finance & Pajak", "Melihat data gaji dan mengelola konfigurasi pajak"},
        {"EMPLOYEE", "Karyawan", "Akses data slip gaji pribadi"},
    };
    QString empRoleId;
    for (const auto& er : extraRoles) {
        auto r = db.execPrepared(
            u"INSERT OR IGNORE INTO accounts_permissions_role(id, corporation_id, branch_id, code, name, description, is_system) "
            "VALUES(?, ?, ?, ?, ?, ?, 0);"_s,
            {core::PasswordHasher::generateUuid(), org.corpId, org.branchId, QString::fromLatin1(er.code),
             QString::fromUtf8(er.name), QString::fromUtf8(er.desc)});
        if (!r.ok) return r;
    }
    db.query(
        u"SELECT id FROM accounts_permissions_role WHERE corporation_id=? AND branch_id=? AND code='EMPLOYEE';"_s,
        {org.corpId, org.branchId}, [&](sqlite3_stmt* s) { empRoleId = DatabaseManager::colText(s, 0); });

    // 40 realistic employees (HGS-001 .. HGS-040, including HGS-034 Yovangga Anandhika Hadi Putra)
    static const char* kNames[40] = {
        "Adi Pratama Wijaya",        "Budi Santoso",             "Citra Dewi Lestari",       "Dimas Saputra",
        "Eka Putri Rahmawati",       "Fajar Nugroho",            "Gita Permata Sari",        "Hendra Kusuma",
        "Indra Gunawan",             "Joko Widodo Putra",        "Kartika Sari Dewi",        "Lukman Hakim",
        "Maya Anggraini",            "Nadia Kusumawati",         "Oki Setiawan",             "Putri Ayu Maharani",
        "Qori Ramadhani",            "Rizky Fauzan",             "Siti Nurhaliza",           "Teguh Prasetyo",
        "Umar Faruq",                "Vina Oktaviani",           "Wahyu Hidayat",            "Xavier Tanuwijaya",
        "Yani Suryani",              "Zainal Abidin",            "Agus Salim",               "Bella Puspita",
        "Candra Kirana",             "Dedi Kurniawan",           "Erna Wati",                "Farhan Maulana",
        "Galih Permana",             "Yovangga Anandhika Hadi Putra", "Hana Amelia",          "Irfan Hakim",
        "Jessica Melati",            "Kevin Wijaya",             "Laila Majnun",             "Muhammad Iqbal",
    };

    const QString empPassHash = core::PasswordHasher::hashPassword(u"karyawan123"_s);
    for (int i = 0; i < 40; ++i) {
        const QString empCode = u"HGS-%1"_s.arg(i + 1, 3, 10, QChar('0'));
        QString existingId;
        db.query(u"SELECT id FROM accounts WHERE corporation_id=? AND employee_code=?;"_s, {org.corpId, empCode},
                 [&](sqlite3_stmt* s) { existingId = DatabaseManager::colText(s, 0); });
        if (!existingId.isEmpty()) continue;

        const QString fullName = QString::fromUtf8(kNames[i]);
        const QString username = empCode.toLower().replace('-', '_');
        const QString email = u"%1@hgs.co.id"_s.arg(username);
        const QDate dob = QDate(1988 + (i % 12), 1 + (i % 12), 1 + ((i * 3) % 28));
        const QString dobStr = (empCode == u"HGS-034"_s) ? u"1995-08-17"_s : dob.toString(Qt::ISODate);

        const int divIdx = (empCode == u"HGS-034"_s) ? 0 : (i % qMax(1, org.divIds.size()));
        const QString deptId = org.deptIds.value(i % qMax(1, org.deptIds.size()));
        const QString divId = org.divIds.value(divIdx);
        const QString jobId = org.jobIds.value(i % qMax(1, org.jobIds.size()));
        const QString accId = core::PasswordHasher::generateUuid();

        auto ra = db.execPrepared(
            u"INSERT INTO accounts(id, corporation_id, branch_id, department_id, division_id, job_title_id, "
            "employee_code, username, full_name, email, birth_date, password_hash) "
            "VALUES(?, ?, ?, NULLIF(?,''), NULLIF(?,''), NULLIF(?,''), ?, ?, ?, ?, ?, ?);"_s,
            {accId, org.corpId, org.branchId, deptId, divId, jobId, empCode, username, fullName, email, dobStr,
             empPassHash});
        if (!ra.ok) return ra;

        if (!empRoleId.isEmpty()) {
            auto rar = db.execPrepared(
                u"INSERT OR IGNORE INTO accounts_role(account_id, role_id, corporation_id, branch_id) VALUES(?, ?, ?, ?);"_s,
                {accId, empRoleId, org.corpId, org.branchId});
            if (!rar.ok) return rar;
        }
    }

    // Sample active session for admin if none exists
    int sessCount = 0;
    db.query(u"SELECT count(*) FROM accounts_sessions WHERE account_id=?;"_s, {outAdminAccountId},
             [&](sqlite3_stmt* s) { sessCount = DatabaseManager::colInt(s, 0); });
    if (sessCount == 0 && !outAdminAccountId.isEmpty()) {
        db.execPrepared(
            u"INSERT INTO accounts_sessions(id, corporation_id, branch_id, account_id, token_hash, terminal_id, device_label, expires_at, last_verified_at) "
            "VALUES(?, ?, ?, ?, ?, 'WORKSTATION-HRD', 'macOS Desktop Seeder', ?, datetime('now'));"_s,
            {core::PasswordHasher::generateUuid(), org.corpId, org.branchId, outAdminAccountId,
             core::PasswordHasher::sha256Hex(u"demo_seed_session_token"_s),
             QDateTime::currentDateTimeUtc().addDays(7).toString(Qt::ISODate)});
    }

    return {true, {}};
}

} // namespace salaryreport::database::seeders::auth
