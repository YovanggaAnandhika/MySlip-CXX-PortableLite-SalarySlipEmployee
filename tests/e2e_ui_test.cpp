#include "database/DatabaseManager.h"
#include "database/LocalDbConfig.h"
#include "database/MigrationRunner.h"
#include "database/seeders/SeederRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/auth/AuthService.h"
#include "modules/salary/PdfSlipGenerator.h"
#include "views/components/auth/AccountPages.h"
#include "views/components/common/PaginationBar.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/common/tabs/LazySubTabHost.h"
#include "views/components/master/MasterPanel.h"
#include "views/components/salary/SalaryBatchListPanel.h"
#include "views/dialogs/auth/DbPassphraseDialog.h"
#include "views/dialogs/auth/LocalConfigDrawer.h"
#include "views/dialogs/auth/MigrateModeDialog.h"
#include "views/dialogs/auth/SeederModeDialog.h"
#include "views/dialogs/auth/SuperAdminSeedDialog.h"
#include "views/pages/auth/InitialSetupPage.h"
#include "views/pages/workspace/SalaryWorkspacePage.h"
#include "views/pages/workspace/WorkspaceTabWidgets.h"

#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabBar>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace Qt::StringLiterals;
using namespace salaryreport;

class E2EUiTest final : public QObject {
    Q_OBJECT

private slots:
    void testWorkspaceDefaultAllScopeAndLeftTabs() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"ui_ws.db"_s), u"UiSecret123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        const auto accounts = modules::auth::AuthRepository().listAccounts(QString(), QString());
        QVERIFY(!accounts.isEmpty());

        modules::auth::SessionRecord sess;
        sess.accountId = accounts.first().id;
        sess.corporationId = accounts.first().corporationId;
        sess.branchId = accounts.first().branchId;
        sess.username = accounts.first().username;
        sess.fullName = accounts.first().fullName;
        sess.employeeCode = accounts.first().employeeCode;
        sess.permissions = {u"*"_s};
        sess.loggedIn = true;

        views::SalaryWorkspacePage page(views::ThemeMode::Light);
        page.resize(1280, 800);
        page.refreshContext(sess);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));

        auto* tabs = page.findChild<views::WorkspaceTabWidget*>(u"WorkspaceTabs"_s);
        QVERIFY(tabs != nullptr);
        QCOMPARE(tabs->count(), 0); // Default first login: no open tabs
        QVERIFY(tabs->findChildren<QPushButton*>().isEmpty()); // Empty state has no buttons

        // Opening a module from sidebar opens tab aligned to the left
        auto* firstNav = page.findChild<QPushButton*>(u"SidebarNavBtn"_s);
        if (!firstNav) {
            for (auto* b : page.findChildren<QPushButton*>()) {
                if (b->text().contains(u"Data Gaji"_s)) {
                    firstNav = b;
                    break;
                }
            }
        }
        QVERIFY(firstNav != nullptr);
        firstNav->click();
        QVERIFY(tabs->count() >= 1);
        QCOMPARE(tabs->tabBar()->tabRect(0).left(), 0);
        QVERIFY(tabs->findChild<QLineEdit*>(u"TableSearchInput"_s) != nullptr);

        bool hasAllCorpLabel = false;
        bool hasAllBranchLabel = false;
        for (auto* lbl : page.findChildren<QLabel*>()) {
            if (lbl->text() == u"Semua Perusahaan"_s) hasAllCorpLabel = true;
            if (lbl->text() == u"Semua Cabang"_s) hasAllBranchLabel = true;
        }
        QVERIFY(hasAllCorpLabel);
        QVERIFY(hasAllBranchLabel);
        auto* creditBtn = page.findChild<QPushButton*>(u"FooterCreditBtn"_s);
        QVERIFY(creditBtn != nullptr);
        QCOMPARE(creditBtn->text(), u"Created By Yovangga Anandhika"_s);

        db.close();
    }

    void testAsyncAccountListPaginationAndLookup() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"ui_acc.db"_s), u"UiAccSecret123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        views::auth::AccountListPage accPage(QString(), QString(), views::ThemeMode::Light);
        auto* tbl = accPage.findChild<QTableWidget*>();
        auto* pg = accPage.findChild<views::PaginationBar*>();
        QVERIFY(tbl != nullptr);
        QVERIFY(pg != nullptr);

        QVERIFY(QTest::qWaitFor([tbl]() { return tbl->rowCount() == 20; }, 3000));
        QVERIFY(!tbl->item(0, 1)->text().isEmpty()); // Perusahaan resolved via LookupRepository
        QVERIFY(!tbl->item(0, 2)->text().isEmpty()); // Cabang resolved via LookupRepository
        QCOMPARE(pg->currentPage(), 1);

        auto navBtns = pg->findChildren<QPushButton*>(u"PaginationNavButton"_s);
        QCOMPARE(navBtns.size(), 4);
        navBtns[3]->click(); // Last page (page 3 -> 1 row)
        QVERIFY(QTest::qWaitFor([tbl]() { return tbl->rowCount() == 1; }, 3000));
        QCOMPARE(pg->currentPage(), 3);

        db.close();
    }

    void testLazyMasterAndRoleSubTabs() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"ui_subtabs.db"_s), u"UiSubSecret123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        views::master::MasterPanel master(QString(), QString(), views::ThemeMode::Light);
        auto* masterTabs = master.findChild<QTabBar*>(u"SubTabBar"_s);
        QVERIFY(masterTabs != nullptr);
        QCOMPARE(masterTabs->count(), 8);
        masterTabs->setCurrentIndex(1); // Cabang
        QVERIFY(QTest::qWaitFor([&master]() {
            for (auto* t : master.findChildren<QTableWidget*>()) {
                if (t->rowCount() > 0 && t->columnCount() == 6) return true;
            }
            return false;
        }, 3000));

        views::auth::RoleListPage rolePage(QString(), QString(), views::ThemeMode::Light);
        auto* roleTabs = rolePage.findChild<QTabBar*>(u"SubTabBar"_s);
        QVERIFY(roleTabs != nullptr);
        QCOMPARE(roleTabs->count(), 3);
        roleTabs->setCurrentIndex(1); // Akses Akun (junction)
        QVERIFY(QTest::qWaitFor([&rolePage]() {
            int populated = 0;
            for (auto* t : rolePage.findChildren<QTableWidget*>()) {
                if (t->rowCount() > 0) ++populated;
            }
            return populated >= 2;
        }, 3000));

        db.close();
    }

    void testCurrencyGroupingLiveAndText() {
        QLineEdit edit;
        views::ui_utils::attachCurrencyGrouping(&edit);
        QTest::keyClicks(&edit, u"5000000"_s);
        QCOMPARE(edit.text(), u"5.000.000"_s);
        QCOMPARE(views::ui_utils::parseGroupedCurrency(edit.text()), 5000000.0);
        QCOMPARE(views::ui_utils::formatGroupedNumber(123456789), u"123.456.789"_s);
        QCOMPARE(modules::salary::PdfSlipGenerator::formatCurrencyId(319675000.0), u"Rp 319.675.000"_s);
    }

    void testOneWaySetupDrawerAndMigrateModeDialog() {
        const QString defName = QFileInfo(database::LocalDbConfig::defaultDbPath()).fileName();
        QVERIFY(defName.startsWith(u"myslip-"_s) && defName.endsWith(u".db"_s));

        views::InitialSetupPage setupPage;
        auto* stepStack = setupPage.findChild<QStackedWidget*>();
        QVERIFY(stepStack != nullptr);
        QCOMPARE(stepStack->count(), 2); // Step 1: DB Path, Step 2: Passphrase
        QCOMPARE(stepStack->currentIndex(), 0);
        auto edits = setupPage.findChildren<QLineEdit*>();
        QCOMPARE(edits.size(), 3); // DB path, passphrase, confirm passphrase
        // Pressing Enter on Step 1 advances to Step 2
        QTest::keyClick(&setupPage, Qt::Key_Return);
        QCOMPARE(stepStack->currentIndex(), 1);

        auto* passEdit = setupPage.findChild<QLineEdit*>(QStringLiteral("DbPassEdit"));
        auto* confirmEdit = setupPage.findChild<QLineEdit*>(QStringLiteral("DbPassConfirmEdit"));
        auto* weakRow = setupPage.findChild<QWidget*>(QStringLiteral("WeakPassApproveRow"));
        auto* matchInd = setupPage.findChild<QWidget*>(QStringLiteral("PassMatchIndicator"));
        QVERIFY(passEdit != nullptr);
        QVERIFY(confirmEdit != nullptr);
        QVERIFY(weakRow != nullptr);
        QVERIFY(matchInd != nullptr);
        passEdit->setText(QStringLiteral("abcd"));
        QVERIFY(!weakRow->isHidden());
        passEdit->setText(QStringLiteral("MySlip@2026Strong!"));
        QVERIFY(weakRow->isHidden());
        confirmEdit->setText(QStringLiteral("MySlip@2026Strong!"));
        QVERIFY(!matchInd->isHidden());

        views::LocalConfigDrawer drawer(views::ThemeMode::Light);
        QCOMPARE(drawer.findChildren<QLineEdit*>().size(), 0); // Text-only DB path, no passphrase input
        QVERIFY(drawer.findChild<QPushButton*>(QStringLiteral("PilihDbLainBtn")) != nullptr);

        views::DbPassphraseDialog passDlg(QStringLiteral("/tmp/test.db"), views::ThemeMode::Light);
        QVERIFY(passDlg.findChild<QLineEdit*>(QStringLiteral("SwitchDbPassEdit")) != nullptr);

        views::MigrateModeDialog migDlg(views::ThemeMode::Light);
        auto* list = migDlg.findChild<QListWidget*>();
        QVERIFY(list != nullptr);
        QCOMPARE(list->count(), 2);
        QVERIFY(list->item(0)->flags() & Qt::ItemIsEnabled); // Latest migration enabled
        QVERIFY(list->item(1)->flags() & Qt::ItemIsEnabled); // Migrate Fresh enabled

        views::SuperAdminSeedDialog credDlg(views::ThemeMode::Light);
        QVERIFY(credDlg.findChild<QLineEdit*>(QStringLiteral("SeedAdminUserEdit")) != nullptr);
        QVERIFY(credDlg.findChild<QLineEdit*>(QStringLiteral("SeedAdminPassEdit")) != nullptr);
        QVERIFY(credDlg.findChild<QLineEdit*>(QStringLiteral("SeedAdminConfirmEdit")) != nullptr);
    }

    void testRbacSidebarSubTabsAndButtons() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"rbac_ui.db"_s), u"UiSecret123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        modules::auth::SessionRecord sess;
        sess.accountId = u"test-acc"_s;
        sess.username = u"limited"_s;
        sess.fullName = u"Limited User"_s;
        sess.employeeCode = u"LIM-01"_s;
        sess.loggedIn = true;

        // 1. Empty permissions: all sidebar nav buttons must be hidden
        views::SalaryWorkspacePage page(views::ThemeMode::Light);
        page.refreshContext(sess);
        for (auto* b : page.findChildren<QPushButton*>(u"SidebarNavBtn"_s)) {
            QVERIFY(b->isHidden());
        }

        // 2. Restricted to master.tax.*: only Master sidebar item visible, and MasterPanel shows only 1 sub-tab
        sess.permissions = {u"master.tax.*"_s};
        page.refreshContext(sess);
        int visibleNavCount = 0;
        QString visibleNavTitle;
        for (auto* b : page.findChildren<QPushButton*>(u"SidebarNavBtn"_s)) {
            if (!b->isHidden()) {
                ++visibleNavCount;
                visibleNavTitle = b->property("navTitle").toString();
            }
        }
        QCOMPARE(visibleNavCount, 1);
        QCOMPARE(visibleNavTitle, u"Master"_s);

        views::master::MasterPanel master(QString(), QString(), views::ThemeMode::Light);
        auto* masterTabBar = master.findChild<QTabBar*>();
        QVERIFY(masterTabBar != nullptr);
        QCOMPARE(masterTabBar->count(), 1);
        QCOMPARE(masterTabBar->tabText(0), u"Pengaturan Pajak"_s);

        // 3. Restricted to salary.view only: Import/Template buttons in SalaryBatchListPanel must be hidden
        sess.permissions = {u"salary.view"_s};
        modules::auth::AuthService::setCurrentSession(sess);
        views::SalaryBatchListPanel salPanel(QString(), QString(), u"Semua"_s, u"Semua"_s, u"test-acc"_s,
                                             views::ThemeMode::Light);
        for (auto* b : salPanel.findChildren<QPushButton*>()) {
            if (b->toolTip().contains(u"Import Excel"_s) || b->toolTip().contains(u"Unduh Template"_s)) {
                QVERIFY(b->isHidden());
            }
        }

        modules::auth::AuthService::setCurrentSession({});
        db.close();
    }
};

QTEST_MAIN(E2EUiTest)
#include "e2e_ui_test.moc"
