#pragma once

#include "modules/auth/AuthModels.h"
#include "views/theme/SalaryTheme.h"

#include <QWidget>

namespace salaryreport::views::auth {

class MyProfileTab : public QWidget {
    Q_OBJECT
public:
    explicit MyProfileTab(const modules::auth::SessionRecord& session, ThemeMode mode, QWidget* parent = nullptr);

signals:
    void profileUpdated(const QString& newFullName, const QString& newUsername);

private:
    QString accountId_;
    ThemeMode mode_;
};

} // namespace salaryreport::views::auth
