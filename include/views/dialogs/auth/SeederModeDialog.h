#pragma once

#include "views/theme/SalaryTheme.h"

#include <QDialog>
#include <QVector>

class QFrame;
class QPushButton;

namespace salaryreport::views {

class SeederModeDialog : public QDialog {
    Q_OBJECT
public:
    enum class Mode { Base, Demo };

    explicit SeederModeDialog(ThemeMode theme, QWidget* parent = nullptr);
    Mode selectedMode() const { return selectedMode_; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    struct SeederOption {
        Mode mode;
        QString title;
        QString description;
    };
    void updateCardVisuals();
    void acceptSelection();

    ThemeMode theme_;
    Mode selectedMode_{Mode::Demo};
    int activeIndex_{1};
    QVector<SeederOption> options_;
    QVector<QFrame*> cards_;
    QPushButton* runBtn_{nullptr};
};

} // namespace salaryreport::views
