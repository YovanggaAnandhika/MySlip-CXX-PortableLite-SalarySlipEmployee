#include "views/theme/SalaryTheme.h"

using namespace Qt::StringLiterals;

namespace salaryreport::views {

ThemeColors SalaryTheme::colors(ThemeMode mode) {
    if (mode == ThemeMode::Dark) {
        return {
            QColor(u"#09090B"_s), // bgPrimary (obsidian black)
            QColor(u"#111318"_s), // bgSecondary (header/sidebar/footer)
            QColor(u"#18181B"_s), // surface (zinc-900)
            QColor(u"#27272A"_s), // surfaceHover (zinc-800)
            QColor(u"#1E293B"_s), // selectionBg
            QColor(u"#27272A"_s), // border
            QColor(u"#1F2329"_s), // borderSubtle
            QColor(u"#FAFAFA"_s), // textPrimary
            QColor(u"#A1A1AA"_s), // textSecondary
            QColor(u"#2563EB"_s), // accent
            QColor(u"#1D4ED8"_s), // accentHover
            QColor(u"#2EA043"_s), // success
            QColor(u"#D29922"_s), // warning
            QColor(u"#F85149"_s), // danger
            QColor(37, 99, 235, 45),
        };
    }
    return {
        QColor(u"#F8FAFC"_s), // bgPrimary
        QColor(u"#F1F5F9"_s), // bgSecondary
        QColor(u"#FFFFFF"_s), // surface
        QColor(u"#F1F5F9"_s), // surfaceHover
        QColor(u"#DBEAFE"_s), // selectionBg
        QColor(u"#E2E8F0"_s), // border
        QColor(u"#E2E8F0"_s), // borderSubtle
        QColor(u"#0F172A"_s), // textPrimary
        QColor(u"#64748B"_s), // textSecondary
        QColor(u"#2563EB"_s), // accent
        QColor(u"#1D4ED8"_s), // accentHover
        QColor(u"#16A34A"_s), // success
        QColor(u"#D97706"_s), // warning
        QColor(u"#DC2626"_s), // danger
        QColor(37, 99, 235, 28),
    };
}

QPalette SalaryTheme::appPalette(ThemeMode mode) {
    const auto p = colors(mode);
    QPalette pal;
    pal.setColor(QPalette::Window, p.bgPrimary);
    pal.setColor(QPalette::WindowText, p.textPrimary);
    pal.setColor(QPalette::Base, p.surface);
    pal.setColor(QPalette::AlternateBase, p.bgSecondary);
    pal.setColor(QPalette::ToolTipBase, p.bgSecondary);
    pal.setColor(QPalette::ToolTipText, p.textPrimary);
    pal.setColor(QPalette::Text, p.textPrimary);
    pal.setColor(QPalette::PlaceholderText, p.textSecondary);
    pal.setColor(QPalette::Button, p.surface);
    pal.setColor(QPalette::ButtonText, p.textPrimary);
    pal.setColor(QPalette::Highlight, p.accent);
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::Mid, p.border);
    pal.setColor(QPalette::Link, p.accentHover);
    return pal;
}

QString SalaryTheme::buildStylesheet(ThemeMode mode) {
    const auto p = colors(mode);
    const QString navActiveBg =
        (mode == ThemeMode::Dark) ? u"#F5F5F5"_s : u"rgba(37, 99, 235, 0.12)"_s;
    const QString navActiveFg = (mode == ThemeMode::Dark) ? u"#111318"_s : u"#1D4ED8"_s;

    QString css = QStringLiteral(R"(
        * { font-family: -apple-system, 'Segoe UI', Roboto, sans-serif; outline: none; }
        QMainWindow, QDialog, QWidget#LoginPage, QWidget#InitialSetupPage, QWidget#WorkspacePage {
            background-color: __BG_PRIMARY__;
            color: __TEXT_PRIMARY__;
        }
        QLabel, QCheckBox { background: transparent; color: __TEXT_PRIMARY__; border: none; }
        QLabel#MutedLbl { color: __TEXT_SECONDARY__; font-size: 12px; font-weight: 500; }
        QLabel#SectionTitle { color: __TEXT_SECONDARY__; font-size: 10.5px; font-weight: 700; letter-spacing: 0.7px; padding: 10px 10px 4px 10px; }
        QLabel#FormFieldLabel { color: __TEXT_SECONDARY__; font-size: 11px; font-weight: 600; padding-left: 1px; }
        QScrollArea#FormScroll { background: transparent; border: none; }
        QWidget#FormBody { background: transparent; }
        QWidget#WorkspaceHeader { background-color: __SURFACE__; border-bottom: 1px solid __BORDER__; }
        QWidget#WorkspaceSidebar { background-color: __BG_SECONDARY__; border-right: 1px solid __BORDER__; }
        QWidget#WorkspaceFooter { background-color: __BG_SECONDARY__; border-top: 1px solid __BORDER__; }
        QWidget#PanelHeaderBar { background-color: __SURFACE__; border-bottom: 1px solid __BORDER__; }
        QWidget#TableSearchBar { background-color: __SURFACE__; border-bottom: 1px solid __BORDER__; }
        QWidget#PaginationBar { background-color: __SURFACE__; border-top: 1px solid __BORDER__; }
        QLabel#PaginationInfoLabel, QLabel#PaginationSizeLabel, QLabel#PaginationPageLabel {
            color: __TEXT_SECONDARY__; font-size: 12px; font-weight: 500;
        }
        QPushButton#PaginationNavButton {
            background-color: __SURFACE__; color: __TEXT_PRIMARY__; border: 1px solid __BORDER__;
            border-radius: 6px; padding: 0px; min-width: 32px; max-width: 32px; min-height: 32px; max-height: 32px;
        }
        QPushButton#PaginationNavButton:hover:!disabled { background-color: __SURFACE_HOVER__; border-color: __ACCENT__; }
        QPushButton#PaginationNavButton:disabled { opacity: 0.4; }
        QLineEdit#PaginationPageInput { padding: 2px 4px; min-height: 24px; border-radius: 6px; font-weight: 700; }

        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QDateEdit, QTextEdit, QPlainTextEdit {
            background-color: __SURFACE__;
            color: __TEXT_PRIMARY__;
            border: 1px solid __BORDER__;
            border-radius: 8px;
            padding: 6px 12px;
            min-height: 26px;
            font-size: 13px;
            selection-background-color: __SELECTION_BG__;
        }
        QLineEdit:hover, QComboBox:hover, QSpinBox:hover, QDoubleSpinBox:hover { border-color: __TEXT_SECONDARY__; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border: 2px solid __ACCENT__; }
        QLineEdit:read-only { background-color: __BG_SECONDARY__; color: __TEXT_SECONDARY__; }
        QComboBox { combobox-popup: 0; padding: 5px 32px 5px 12px; min-height: 26px; }
        QComboBox::drop-down {
            subcontrol-origin: padding;
            subcontrol-position: top right;
            width: 30px;
            border: none;
            background: transparent;
        }
        QComboBox::down-arrow {
            image: url(:/icons/chevron-down.svg);
            width: 14px;
            height: 14px;
        }
        QComboBox QAbstractItemView, QListView {
            background-color: __SURFACE__;
            color: __TEXT_PRIMARY__;
            border: 1px solid __BORDER__;
            border-radius: 8px;
            padding: 4px;
            outline: none;
            selection-background-color: __SELECTION_BG__;
            selection-color: __TEXT_PRIMARY__;
        }
        QComboBox QAbstractItemView::item, QListView::item {
            min-height: 24px;
            padding: 4px 10px;
            border-radius: 5px;
        }
        QComboBox QAbstractItemView::item:selected, QListView::item:selected {
            background-color: __SELECTION_BG__;
            color: __TEXT_PRIMARY__;
        }
        QSpinBox::up-button, QDoubleSpinBox::up-button,
        QSpinBox::down-button, QDoubleSpinBox::down-button {
            width: 0px;
            height: 0px;
            border: none;
            background: transparent;
        }
        QAbstractSpinBox QLineEdit { border: none; background: transparent; padding: 0px; min-height: 0px; }

        QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid __BORDER__; border-radius: 4px; background-color: __SURFACE__; }
        QCheckBox::indicator:checked { background-color: __ACCENT__; border-color: __ACCENT__; }

        QPushButton {
            background-color: __SURFACE__;
            color: __TEXT_PRIMARY__;
            border: 1px solid __BORDER__;
            border-radius: 8px;
            padding: 8px 14px;
            font-weight: 600;
        }
        QPushButton:hover { background-color: __SURFACE_HOVER__; }
        QPushButton#PrimaryBtn { background-color: __ACCENT__; color: #FFFFFF; border: none; }
        QPushButton#PrimaryBtn:hover { background-color: __ACCENT_HOVER__; }
        QPushButton#DangerBtn { background-color: __DANGER__; color: #FFFFFF; border: none; }

        QPushButton#ToolbarIconBtn {
            background-color: __SURFACE__; color: __TEXT_PRIMARY__; border: 1px solid __BORDER__; border-radius: 8px;
            padding: 0px; min-width: 32px; max-width: 32px; min-height: 32px; max-height: 32px;
        }
        QPushButton#ToolbarIconBtn:hover { background-color: __SURFACE_HOVER__; border-color: __ACCENT__; }
        QPushButton#PrimaryIconBtn {
            background-color: __ACCENT__; color: #FFFFFF; border: none; border-radius: 8px;
            padding: 0px; min-width: 32px; max-width: 32px; min-height: 32px; max-height: 32px;
        }
        QPushButton#PrimaryIconBtn:hover { background-color: __ACCENT_HOVER__; }
        QPushButton#DangerIconBtn {
            background-color: transparent; color: __DANGER__; border: 1px solid __BORDER__; border-radius: 8px;
            padding: 0px; min-width: 32px; max-width: 32px; min-height: 32px; max-height: 32px;
        }
        QPushButton#DangerIconBtn:hover { background-color: rgba(239, 68, 68, 0.14); border-color: __DANGER__; }

        QPushButton#PayButton {
            background-color: __ACCENT__; color: #FFFFFF; border: none; border-radius: 0px;
            min-height: 38px; max-height: 40px; font-size: 12px; font-weight: 700; letter-spacing: 0.8px;
        }
        QPushButton#PayButton:hover { background-color: __ACCENT_HOVER__; }

        QPushButton#SidebarNavBtn { background: transparent; border: none; border-radius: 8px; padding: 0px; text-align: left; }
        QPushButton#SidebarNavBtn:hover { background-color: __SURFACE_HOVER__; }

        QWidget#SubTabWrap { background-color: __SURFACE__; border-bottom: 1px solid __BORDER__; }
        QTabBar#SubTabBar { background: transparent; border: none; }
        QTabBar#SubTabBar::tab {
            background: transparent; color: __TEXT_SECONDARY__; padding: 12px 16px; margin: 0px;
            border: none; border-bottom: 2px solid transparent; font-size: 12.5px; font-weight: 700;
        }
        QTabBar#SubTabBar::tab:hover:!selected { color: __TEXT_PRIMARY__; background-color: __SURFACE_HOVER__; }
        QTabBar#SubTabBar::tab:selected { color: __ACCENT__; border-bottom: 2px solid __ACCENT__; font-weight: 700; }

        QTableWidget {
            background-color: __SURFACE__; color: __TEXT_PRIMARY__; border: 1px solid __BORDER__; border-radius: 8px;
            gridline-color: __BORDER_SUBTLE__; selection-background-color: __SELECTION_BG__; selection-color: __TEXT_PRIMARY__;
        }
        QTableWidget#EdgeTable { border: none; border-radius: 0px; }
        QTableWidget::item { color: __TEXT_PRIMARY__; padding: 0px; border-bottom: 1px solid __BORDER_SUBTLE__; border-radius: 0px; }
        QTableWidget::item:selected { background-color: __SELECTION_BG__; color: __TEXT_PRIMARY__; border-radius: 0px; }
        QHeaderView::section {
            background-color: __BG_SECONDARY__; color: __TEXT_SECONDARY__; padding: 10px 12px;
            border: none; border-bottom: 1px solid __BORDER__; border-right: 1px solid __BORDER_SUBTLE__;
            font-weight: 700; font-size: 11px; text-align: left;
        }
        QHeaderView::section:first { padding-left: 20px; }
        QHeaderView::section:last { padding-right: 20px; border-right: none; }

        QTabWidget#WorkspaceTabs::pane { border: none; background-color: __BG_PRIMARY__; }
        QTabWidget#WorkspaceTabs > QTabBar { background-color: __BG_SECONDARY__; border-bottom: 1px solid __BORDER__; }
        QTabWidget#WorkspaceTabs > QTabBar::scroller { width: 0px; }
        QTabWidget#WorkspaceTabs > QTabBar QToolButton { width: 0px; height: 0px; border: none; background: transparent; }
        QTabWidget#WorkspaceTabs > QTabBar::tear { width: 0px; border: none; }
        QTabWidget#WorkspaceTabs > QTabBar::tab {
            background-color: __BG_SECONDARY__; color: __TEXT_SECONDARY__; margin: 0px; min-width: 110px;
            padding: 9px 14px 9px 16px; border: none; border-right: 1px solid __BORDER__;
            font-weight: 600; font-size: 12.5px;
        }
        QTabWidget#WorkspaceTabs > QTabBar::tab:selected {
            background-color: __SURFACE__; color: __TEXT_PRIMARY__; font-weight: 700; border-top: 2px solid __ACCENT__;
        }
        QMenu {
            background-color: __SURFACE__; color: __TEXT_PRIMARY__; border: 1px solid __BORDER__; border-radius: 6px; padding: 4px; min-width: 170px;
        }
        QMenu::item {
            min-height: 24px; padding: 5px 12px 5px 10px; border-radius: 4px; font-size: 12px; font-weight: 500;
        }
        QMenu::item:selected { background-color: __SELECTION_BG__; color: __TEXT_PRIMARY__; }
        QMenu::separator { height: 1px; background: __BORDER_SUBTLE__; margin: 4px 6px; }
        QScrollBar:vertical { width: 8px; background: transparent; }
        QScrollBar::handle:vertical { background: __BORDER__; border-radius: 4px; min-height: 24px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { width: 0px; height: 0px; }
        QScrollBar:horizontal { height: 8px; background: transparent; }
        QScrollBar::handle:horizontal { background: __BORDER__; border-radius: 4px; min-width: 24px; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; height: 0px; }
    )");

    css.replace(u"__BG_PRIMARY__"_s, p.bgPrimary.name());
    css.replace(u"__TEXT_PRIMARY__"_s, p.textPrimary.name());
    css.replace(u"__SURFACE__"_s, p.surface.name());
    css.replace(u"__BORDER__"_s, p.border.name());
    css.replace(u"__ACCENT__"_s, p.accent.name());
    css.replace(u"__BG_SECONDARY__"_s, p.bgSecondary.name());
    css.replace(u"__BORDER_SUBTLE__"_s, p.borderSubtle.name());
    css.replace(u"__SELECTION_BG__"_s, p.selectionBg.name());
    css.replace(u"__TEXT_SECONDARY__"_s, p.textSecondary.name());
    css.replace(u"__SURFACE_HOVER__"_s, p.surfaceHover.name());
    css.replace(u"__ACCENT_HOVER__"_s, p.accentHover.name());
    css.replace(u"__DANGER__"_s, p.danger.name());
    css.replace(u"__NAV_ACTIVE_BG__"_s, navActiveBg);
    css.replace(u"__NAV_ACTIVE_FG__"_s, navActiveFg);
    return css;
}

} // namespace salaryreport::views
