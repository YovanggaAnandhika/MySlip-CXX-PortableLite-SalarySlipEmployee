#pragma once

#include <QColor>
#include <QPalette>
#include <QString>

namespace salaryreport::views {

enum class ThemeMode { Dark, Light };

struct ThemeColors {
    QColor bgPrimary;
    QColor bgSecondary;
    QColor surface;
    QColor surfaceHover;
    QColor selectionBg;
    QColor border;
    QColor borderSubtle;
    QColor textPrimary;
    QColor textSecondary;
    QColor accent;
    QColor accentHover;
    QColor success;
    QColor warning;
    QColor danger;
    QColor activeNavBg;
};

class SalaryTheme {
public:
    static ThemeColors colors(ThemeMode mode);
    static QPalette appPalette(ThemeMode mode);
    static QString buildStylesheet(ThemeMode mode);
};

} // namespace salaryreport::views
