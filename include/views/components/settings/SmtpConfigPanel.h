#pragma once

#include "modules/smtp/SmtpModels.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>
#include <atomic>
#include <memory>

class QTableWidget;

namespace salaryreport::views {

class PaginationBar;

class SmtpConfigPanel : public QWidget {
    Q_OBJECT
public:
    explicit SmtpConfigPanel(const QString& corpId, const QString& branchId, ThemeMode mode, QWidget* parent = nullptr);
    void setTenantContext(const QString& corpId, const QString& branchId);

signals:
    void openFormTabRequested(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeFormTabRequested(const QString& tabKey);

private:
    void refresh();
    void openSmtpFormTab(const modules::smtp::SmtpConfigRecord* existing = nullptr);

    QString corpId_;
    QString branchId_;
    ThemeMode mode_{ThemeMode::Dark};
    QVector<modules::smtp::SmtpConfigRecord> configs_;
    QTableWidget* table_{nullptr};
    PaginationBar* pagination_{nullptr};
    std::shared_ptr<std::atomic_uint64_t> loadGen_{std::make_shared<std::atomic_uint64_t>(0)};
};

} // namespace salaryreport::views
