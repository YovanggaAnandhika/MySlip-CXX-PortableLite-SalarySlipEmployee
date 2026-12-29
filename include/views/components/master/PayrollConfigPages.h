#pragma once

#include "modules/master/MasterConfigModels.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>

class QTableWidget;

namespace salaryreport::views::master {

class SalaryComponentListPage : public QWidget {
    Q_OBJECT
public:
    explicit SalaryComponentListPage(const QString& corpId, const QString& branchId, ThemeMode mode,
                                     QWidget* parent = nullptr);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::master::SalaryComponentRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::master::SalaryComponentRecord> items_;
    QTableWidget* table_{nullptr};
};

class TaxConfigListPage : public QWidget {
    Q_OBJECT
public:
    explicit TaxConfigListPage(const QString& corpId, const QString& branchId, ThemeMode mode,
                               QWidget* parent = nullptr);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::master::TaxConfigRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::master::TaxConfigRecord> items_;
    QTableWidget* table_{nullptr};
};

class CsvMappingListPage : public QWidget {
    Q_OBJECT
public:
    explicit CsvMappingListPage(const QString& corpId, const QString& branchId, ThemeMode mode,
                                QWidget* parent = nullptr);
    void refresh();

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void openForm(const modules::master::CsvColumnMappingRecord* existing = nullptr);
    QString corpId_;
    QString branchId_;
    ThemeMode mode_;
    QVector<modules::master::CsvColumnMappingRecord> items_;
    QTableWidget* table_{nullptr};
};

} // namespace salaryreport::views::master
