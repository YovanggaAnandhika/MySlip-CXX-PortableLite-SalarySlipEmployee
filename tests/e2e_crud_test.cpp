#include "core/crypto/PasswordHasher.h"
#include "database/DatabaseManager.h"
#include "database/MigrationRunner.h"
#include "database/seeders/SeederRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/auth/AuthService.h"
#include "modules/common/LookupRepository.h"
#include "modules/master/MasterConfigRepository.h"
#include "modules/organization/OrganizationRepository.h"
#include "modules/salary/SalaryRepository.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace Qt::StringLiterals;
using namespace salaryreport;

class E2ECrudTest final : public QObject {
    Q_OBJECT

private slots:
    void testOrganizationCrudAndPaged() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"crud_org.db"_s), u"CrudPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);

        modules::organization::OrganizationRepository orgRepo;
        modules::organization::CorporationRecord corp;
        corp.code = u"E2EC"_s;
        corp.name = u"PT E2E Nusantara"_s;
        QVERIFY(orgRepo.upsertCorporation(corp).ok);

        modules::organization::BranchRecord br;
        br.corporationId = corp.id;
        br.code = u"CAB1"_s;
        br.name = u"Cabang E2E"_s;
        QVERIFY(orgRepo.upsertBranch(br).ok);

        modules::organization::DepartmentRecord dept;
        dept.corporationId = corp.id;
        dept.branchId = br.id;
        dept.code = u"ENG"_s;
        dept.name = u"Engineering"_s;
        QVERIFY(orgRepo.upsertDepartment(dept).ok);

        modules::organization::DivisionRecord div;
        div.corporationId = corp.id;
        div.branchId = br.id;
        div.departmentId = dept.id;
        div.code = u"DEV"_s;
        div.name = u"Software Dev"_s;
        QVERIFY(orgRepo.upsertDivision(div).ok);

        modules::organization::JobTitleRecord job;
        job.corporationId = corp.id;
        job.branchId = br.id;
        job.divisionId = div.id;
        job.code = u"SWE"_s;
        job.name = u"Engineer"_s;
        QVERIFY(orgRepo.upsertJobTitle(job).ok);

        const auto pagedDepts = orgRepo.listDepartmentsPaged(QString(), QString(), 10, 0);
        QCOMPARE(pagedDepts.totalCount, 1);
        QCOMPARE(pagedDepts.items.first().code, u"ENG"_s);

        modules::common::LookupRepository lookup;
        QCOMPARE(lookup.resolveCorporationNames({corp.id}).value(corp.id), u"PT E2E Nusantara"_s);
        QCOMPARE(lookup.resolveBranchNames({br.id}).value(br.id), u"Cabang E2E"_s);
        QCOMPARE(lookup.resolveDepartmentNames({dept.id}).value(dept.id), u"Engineering"_s);
        QCOMPARE(lookup.resolveDivisionNames({div.id}).value(div.id), u"Software Dev"_s);
        QCOMPARE(lookup.resolveJobTitleNames({job.id}).value(job.id), u"Engineer"_s);

        QVERIFY(orgRepo.deleteJobTitle(job.id).ok);
        QVERIFY(orgRepo.deleteDivision(div.id).ok);
        QVERIFY(orgRepo.deleteDepartment(dept.id).ok);
        QVERIFY(orgRepo.deleteBranch(br.id).ok);
        QVERIFY(orgRepo.deleteCorporation(corp.id).ok);
        QCOMPARE(orgRepo.listCorporations().size(), 0);
        db.close();
    }

    void testAuthRbacJunctionCrudAndPaged() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"crud_auth.db"_s), u"CrudAuth123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        modules::auth::AuthRepository authRepo;
        const auto page1 = authRepo.listAccountsPaged(QString(), QString(), 20, 0);
        QCOMPARE(page1.totalCount, 41);
        QCOMPARE(page1.items.size(), 20);
        const auto page3 = authRepo.listAccountsPaged(QString(), QString(), 20, 40);
        QCOMPARE(page3.items.size(), 1);

        const auto corps = modules::organization::OrganizationRepository().listCorporations();
        const auto branches = modules::organization::OrganizationRepository().listBranches(corps.first().id);
        const QString corpId = corps.first().id;
        const QString branchId = branches.first().id;

        modules::auth::PermissionListItem perm;
        perm.id = core::PasswordHasher::generateUuid();
        perm.corporationId = corpId;
        perm.branchId = branchId;
        perm.groupCode = u"E2E"_s;
        perm.code = u"e2e.test"_s;
        perm.name = u"E2E Permission"_s;
        QVERIFY(authRepo.upsertPermission(perm).ok);

        modules::auth::RoleRecord role;
        role.id = core::PasswordHasher::generateUuid();
        role.corporationId = corpId;
        role.branchId = branchId;
        role.code = u"E2E_ROLE"_s;
        role.name = u"E2E Role"_s;
        QVERIFY(authRepo.upsertRole(role, {perm.id}).ok);

        const QString accId = page1.items.first().id;
        QVERIFY(authRepo.upsertAccountRole(QString(), QString(), accId, role.id, corpId, branchId).ok);
        const auto junctions = authRepo.listAccountRoleJunctions(corpId, branchId);
        bool foundJunction = false;
        for (const auto& j : junctions) {
            if (j.accountId == accId && j.roleId == role.id) foundJunction = true;
        }
        QVERIFY(foundJunction);

        QVERIFY(authRepo.deleteAccountRole(accId, role.id).ok);
        QVERIFY(authRepo.deleteRole(role.id).ok);
        QVERIFY(authRepo.deletePermission(perm.id).ok);
        db.close();
    }

    void testSessionDeletedOnLogout() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"crud_session.db"_s), u"SessPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        modules::auth::AuthService auth;
        const auto login = auth.login(u"admin"_s, u"admin123"_s);
        QVERIFY2(login.ok, qPrintable(login.error));
        QVERIFY(!login.session.token.isEmpty());

        const QString tokenHash = core::PasswordHasher::sha256Hex(login.session.token);
        int cntBefore = 0;
        db.query(u"SELECT count(*) FROM accounts_sessions WHERE token_hash=?;"_s, {tokenHash},
                 [&](sqlite3_stmt* s) { cntBefore = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(cntBefore, 1);

        auth.logout();

        int cntAfter = -1;
        db.query(u"SELECT count(*) FROM accounts_sessions WHERE token_hash=?;"_s, {tokenHash},
                 [&](sqlite3_stmt* s) { cntAfter = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(cntAfter, 0);
        QVERIFY(!modules::auth::AuthService::currentSession().loggedIn);
        db.close();
    }
};

QTEST_MAIN(E2ECrudTest)
#include "e2e_crud_test.moc"
