#include "views/components/auth/MyProfileTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/auth/AuthRepository.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QGridLayout>
#include <QLineEdit>
#include <QPushButton>

using namespace Qt::StringLiterals;

namespace salaryreport::views::auth {

MyProfileTab::MyProfileTab(const modules::auth::SessionRecord& session, ThemeMode mode, QWidget* parent)
    : QWidget(parent), accountId_(session.accountId), mode_(mode) {
    auto f = ui_utils::createFormTabScaffold(this, u"Profil Saya"_s,
                                             u"Ubah nama, username, dan password akun Anda"_s, u"SIMPAN PROFIL"_s);

    auto* codeE = new QLineEdit(session.employeeCode, f.body);
    codeE->setReadOnly(true);
    auto* nameE = new QLineEdit(session.fullName, f.body);
    nameE->setPlaceholderText(u"Nama lengkap"_s);
    auto* userE = new QLineEdit(session.username, f.body);
    userE->setPlaceholderText(u"Username"_s);
    auto* oldPassE = new QLineEdit(f.body);
    oldPassE->setPlaceholderText(u"Password saat ini"_s);
    attachPasswordToggle(oldPassE);
    auto* newPassE = new QLineEdit(f.body);
    newPassE->setPlaceholderText(u"Password baru"_s);
    attachPasswordToggle(newPassE);
    auto* confirmPassE = new QLineEdit(f.body);
    confirmPassE->setPlaceholderText(u"Konfirmasi password baru"_s);
    attachPasswordToggle(confirmPassE);

    f.grid->addWidget(ui_utils::makeFieldBlock(u"Kode Karyawan"_s, codeE, f.body), 0, 0);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Nama Lengkap"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Username"_s, userE, f.body, true), 1, 0);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Password Lama"_s, oldPassE, f.body), 1, 1);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Password Baru"_s, newPassE, f.body), 2, 0);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Konfirmasi Password Baru"_s, confirmPassE, f.body), 2, 1);

    connect(f.submitButton, &QPushButton::clicked, this, [this, nameE, userE, oldPassE, newPassE, confirmPassE]() {
        const QString newName = nameE->text().trimmed();
        const QString newUser = userE->text().trimmed();
        const QString oldPass = oldPassE->text();
        const QString newPass = newPassE->text();
        const QString confirmPass = confirmPassE->text();

        if (newName.isEmpty() || newUser.isEmpty()) {
            FramelessModalDialog::notice(u"Validasi"_s, u"Nama lengkap dan username wajib diisi."_s, mode_, this);
            return;
        }
        if (!newPass.isEmpty() && newPass != confirmPass) {
            FramelessModalDialog::notice(u"Validasi"_s, u"Konfirmasi password baru tidak sama."_s, mode_, this);
            return;
        }

        const QString accountId = accountId_;
        core::AsyncTaskRunner::run(
            this,
            [accountId, newName, newUser, oldPass, newPass]() {
                return modules::auth::AuthRepository().updateSelfProfile(accountId, newName, newUser, oldPass, newPass);
            },
            [this, newName, newUser, oldPassE, newPassE, confirmPassE](const database::DbResult& res) {
                if (!res.ok) {
                    FramelessModalDialog::notice(u"Gagal Menyimpan"_s, res.error, mode_, this);
                    return;
                }
                oldPassE->clear();
                newPassE->clear();
                confirmPassE->clear();
                emit profileUpdated(newName, newUser);
                FramelessModalDialog::notice(u"Profil Diperbarui"_s, u"Profil akun Anda berhasil disimpan."_s, mode_,
                                             this);
            });
    });
}

} // namespace salaryreport::views::auth
