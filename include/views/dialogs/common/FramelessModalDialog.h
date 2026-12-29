#pragma once

#include "views/theme/SalaryTheme.h"

#include <QDialog>
#include <QPoint>

class QFrame;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QVBoxLayout;

namespace salaryreport::views {

class FramelessModalDialog : public QDialog {
    Q_OBJECT
public:
    explicit FramelessModalDialog(const QString& title, ThemeMode mode = ThemeMode::Dark, QWidget* parent = nullptr);

    void setDialogTitle(const QString& title);
    QVBoxLayout* bodyLayout() const { return bodyLayout_; }
    QWidget* bodyWidget() const { return bodyWidget_; }
    QPushButton* addFooterButton(const QString& text, bool isPrimary = false, bool isDanger = false);

    static bool confirm(const QString& title, const QString& message, ThemeMode mode = ThemeMode::Dark,
                        QWidget* parent = nullptr, bool danger = false);
    static void notice(const QString& title, const QString& message, ThemeMode mode = ThemeMode::Dark,
                       QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    QFrame* frame_{nullptr};
    QWidget* headerBar_{nullptr};
    QLabel* titleLbl_{nullptr};
    QPushButton* closeBtn_{nullptr};
    QWidget* bodyWidget_{nullptr};
    QVBoxLayout* bodyLayout_{nullptr};
    QWidget* footerBar_{nullptr};
    QHBoxLayout* footerLayout_{nullptr};
    ThemeMode mode_{ThemeMode::Dark};
    bool dragging_{false};
    QPoint dragOffset_;
};

} // namespace salaryreport::views
