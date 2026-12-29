#include "views/pages/shell/MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("DKA"));
    app.setApplicationName(QStringLiteral("SALARYREPORT"));
    app.setApplicationVersion(QStringLiteral(SALARYREPORT_APP_VERSION));

    salaryreport::views::MainWindow win;
    win.show();
    return app.exec();
}
