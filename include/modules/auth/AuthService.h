#pragma once

#include "modules/auth/AuthModels.h"
#include "modules/auth/AuthRepository.h"

namespace salaryreport::modules::auth {

struct LoginOutcome {
    bool ok{false};
    QString error;
    SessionRecord session;
};

class AuthService {
public:
    LoginOutcome login(const QString& usernameOrEmail, const QString& password);
    bool restoreSavedSession(SessionRecord& outSession);
    void logout();
    static SessionRecord currentSession();
    static void setCurrentSession(const SessionRecord& session);
    static bool hasPermission(const QString& permissionCode);
    static bool hasAnyPermission(const QStringList& permissionCodes);

private:
    AuthRepository repo_;
};

} // namespace salaryreport::modules::auth
