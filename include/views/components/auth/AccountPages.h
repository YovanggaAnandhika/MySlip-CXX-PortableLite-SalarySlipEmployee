#pragma once

#include "modules/auth/AuthModels.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>

class QTableWidget;

namespace salaryreport::views {
class PaginationBar;
}

namespace salaryreport::views::auth {

class AccountListPage : public QWidget {
    Q_OBJECT
public:
    explicit AccountListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent = nullptr);
    void setTenantContext(const QString& corpId, const QString& branchId);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::auth::AccountRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::auth::AccountRecord> items_;
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
};

class RoleListPage : public QWidget {
    Q_OBJECT
public:
    explicit RoleListPage(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent = nullptr);
    void setTenantContext(const QString& corpId, const QString& branchId);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::auth::RoleRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::auth::RoleRecord> items_;
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
};

class SessionListPage : public QWidget {
    Q_OBJECT
public:
    explicit SessionListPage(const QString& corpId, const QString& branchId, QWidget* parent = nullptr);
    void setTenantContext(const QString& corpId, const QString& branchId);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);

private:
    void openSessionDetail(int row);
    QString corpId_;
    QString branchId_;
    QVector<modules::auth::SessionRecord> sessions_;
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
};

} // namespace salaryreport::views::auth
