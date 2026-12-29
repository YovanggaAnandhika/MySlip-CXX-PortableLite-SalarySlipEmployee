#pragma once

#include "modules/organization/OrganizationModels.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>

class QTableWidget;

namespace salaryreport::views::organization {

class CorporationListPage : public QWidget {
    Q_OBJECT
public:
    explicit CorporationListPage(ThemeMode mode, QWidget* parent = nullptr);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::organization::CorporationRecord* existing = nullptr);
    ThemeMode mode_;
    QVector<modules::organization::CorporationRecord> items_;
    QTableWidget* table_{nullptr};
};

class BranchListPage : public QWidget {
    Q_OBJECT
public:
    explicit BranchListPage(const QString& corpId, ThemeMode mode, QWidget* parent = nullptr);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::organization::BranchRecord* existing = nullptr);
    QString corpId_;
    ThemeMode mode_;
    QVector<modules::organization::BranchRecord> items_;
    QTableWidget* table_{nullptr};
};

class DepartmentListPage : public QWidget {
    Q_OBJECT
public:
    explicit DepartmentListPage(const QString& corpId, const QString& branchId, ThemeMode mode,
                                QWidget* parent = nullptr);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::organization::DepartmentRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::organization::DepartmentRecord> items_;
    QTableWidget* table_{nullptr};
};

class DivisionListPage : public QWidget {
    Q_OBJECT
public:
    explicit DivisionListPage(const QString& corpId, const QString& branchId, ThemeMode mode,
                              QWidget* parent = nullptr);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::organization::DivisionRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::organization::DivisionRecord> items_;
    QTableWidget* table_{nullptr};
};

class JobTitleListPage : public QWidget {
    Q_OBJECT
public:
    explicit JobTitleListPage(const QString& corpId, const QString& branchId, ThemeMode mode,
                              QWidget* parent = nullptr);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::organization::JobTitleRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::organization::JobTitleRecord> items_;
    QTableWidget* table_{nullptr};
};

} // namespace salaryreport::views::organization
