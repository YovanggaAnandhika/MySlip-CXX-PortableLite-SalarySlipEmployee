#pragma once

#include "database/DatabaseManager.h"
#include "modules/auth/AccountSpreadsheetImporter.h"
#include "modules/auth/AuthModels.h"
#include "modules/common/PagedResult.h"

namespace salaryreport::modules::auth {

class AuthRepository {
public:
    bool findByUsernameOrEmail(const QString& identifier, AccountRecord& outAccount, QString& outPasswordHash) const;
    QVector<AccountRecord> listAccounts(const QString& corpId, const QString& branchId) const;
    PagedResult<AccountRecord> listAccountsPaged(const QString& corpId, const QString& branchId, int limit,
                                                 int offset) const;
    database::DbResult createAccount(const AccountRecord& acc, const QString& passwordHash, const QStringList& roleIds);
    database::DbResult updateAccount(const AccountRecord& acc, const QString& newPasswordHashIfAny, const QStringList& roleIds);
    database::DbResult updateSelfProfile(const QString& accountId, const QString& fullName, const QString& username,
                                         const QString& currentPassword, const QString& newPassword);
    AccountImportSummary importAccountsAtomic(const QString& corpId, const QString& branchId,
                                              const QVector<AccountImportRow>& rows);
    database::DbResult deleteAccount(const QString& id);

    QVector<RoleRecord> listRoles(const QString& corpId, const QString& branchId) const;
    PagedResult<RoleRecord> listRolesPaged(const QString& corpId, const QString& branchId, int limit, int offset) const;
    database::DbResult upsertRole(const RoleRecord& role, const QStringList& permissionIds);
    database::DbResult deleteRole(const QString& id);

    QVector<AccountRoleJunctionRecord> listAccountRoleJunctions(const QString& corpId, const QString& branchId) const;
    PagedResult<AccountRoleJunctionRecord> listAccountRoleJunctionsPaged(const QString& corpId, const QString& branchId,
                                                                       int limit, int offset) const;
    database::DbResult upsertAccountRole(const QString& oldAccountId, const QString& oldRoleId,
                                         const QString& newAccountId, const QString& newRoleId,
                                         const QString& corpId, const QString& branchId);
    database::DbResult deleteAccountRole(const QString& accountId, const QString& roleId);

    QVector<PermissionListItem> listPermissions(const QString& corpId, const QString& branchId) const;
    PagedResult<PermissionListItem> listPermissionsPaged(const QString& corpId, const QString& branchId, int limit,
                                                       int offset) const;
    database::DbResult upsertPermission(const PermissionListItem& perm);
    database::DbResult deletePermission(const QString& id);
    QSet<QString> getRolePermissionIds(const QString& roleId) const;
    QSet<QString> getAccountPermissionCodes(const QString& accountId) const;
    QStringList getAccountRoleIds(const QString& accountId) const;

    database::DbResult createSession(const SessionRecord& session, const QString& tokenHash);
    bool verifySessionToken(const QString& tokenHash, SessionRecord& outSession);
    database::DbResult revokeSession(const QString& tokenHash);
    database::DbResult deleteSession(const QString& tokenHash);
    QVector<SessionRecord> listActiveSessions(const QString& corpId, const QString& branchId) const;
    PagedResult<SessionRecord> listActiveSessionsPaged(const QString& corpId, const QString& branchId, int limit,
                                                       int offset) const;
};

} // namespace salaryreport::modules::auth
