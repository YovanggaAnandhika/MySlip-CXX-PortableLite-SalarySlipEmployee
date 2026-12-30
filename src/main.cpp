#include "core/async/AsyncTaskRunner.h"
#include "core/sync/FirestoreSyncEngine.h"
#include "database/DatabaseManager.h"
#include "modules/auth/AuthService.h"
#include "views/pages/shell/MainWindow.h"

#include <QApplication>
#include <QIcon>
#include <QNetworkInformation>
#ifdef Q_OS_UNIX
#include <QSocketNotifier>
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {
#ifdef Q_OS_UNIX
int g_sigFd[2] = {-1, -1};

void unixSignalHandler(int) {
    char b = 1;
    if (g_sigFd[0] >= 0) {
        [[maybe_unused]] const ssize_t n = ::write(g_sigFd[0], &b, sizeof(b));
    }
}

void installUnixSignalHandlers(QApplication& app) {
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, g_sigFd) != 0) return;

    auto* notifier = new QSocketNotifier(g_sigFd[1], QSocketNotifier::Read, &app);
    QObject::connect(notifier, &QSocketNotifier::activated, &app, [notifier]() {
        notifier->setEnabled(false);
        char tmp = 0;
        [[maybe_unused]] const ssize_t n = ::read(g_sigFd[1], &tmp, sizeof(tmp));
        QApplication::quit();
    });

    struct sigaction sa {};
    sa.sa_handler = unixSignalHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    ::sigaction(SIGTERM, &sa, nullptr);
    ::sigaction(SIGINT, &sa, nullptr);
    ::sigaction(SIGHUP, &sa, nullptr);
}
#else
void installUnixSignalHandlers(QApplication&) {}
#endif
} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral(SALARYREPORT_ORG_NAME));
    app.setApplicationName(QStringLiteral(SALARYREPORT_APP_NAME));
    app.setApplicationVersion(QStringLiteral(SALARYREPORT_APP_VERSION));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/app_logo.png")));

    installUnixSignalHandlers(app);

    salaryreport::database::DatabaseManager::instance().setPostCommitHook(
        []() { salaryreport::core::sync::FirestoreSyncEngine::instance().notifyNewChanges(); });
    salaryreport::core::sync::FirestoreSyncEngine::instance().start();

    if (QNetworkInformation::loadDefaultBackend()) {
        if (auto* netInfo = QNetworkInformation::instance()) {
            QObject::connect(netInfo, &QNetworkInformation::reachabilityChanged, &app,
                             [](QNetworkInformation::Reachability r) {
                                 if (r == QNetworkInformation::Reachability::Online) {
                                     salaryreport::core::sync::FirestoreSyncEngine::instance().notifyNewChanges();
                                 }
                             });
        }
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, []() {
        salaryreport::core::AsyncTaskRunner::workerPool()->waitForDone(3000);
        salaryreport::modules::auth::AuthService().logout();
        salaryreport::core::sync::FirestoreSyncEngine::instance().stopAndFlush(1500);
        salaryreport::database::DatabaseManager::instance().close();
    });

    salaryreport::views::MainWindow win;
    win.show();
    return app.exec();
}
