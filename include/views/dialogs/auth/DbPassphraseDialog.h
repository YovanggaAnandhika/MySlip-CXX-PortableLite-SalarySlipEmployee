#pragma once

#include "views/theme/SalaryTheme.h"

#include <QDialog>

class QLineEdit;

namespace salaryreport::views {

class DbPassphraseDialog : public QDialog {
    Q_OBJECT
public:
    explicit DbPassphraseDialog(const QString& dbPath, ThemeMode theme, QWidget* parent = nullptr);
    QString passphrase() const;

private slots:
    void validateAndAccept();

private:
    ThemeMode theme_;
    QLineEdit* passEdit_{nullptr};
};

} // namespace salaryreport::views
