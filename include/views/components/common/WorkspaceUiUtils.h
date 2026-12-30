#pragma once

#include "views/theme/SalaryTheme.h"

#include <QColor>
#include <QIcon>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <functional>

class QGridLayout;
class QHBoxLayout;
class QPushButton;
class QTabBar;
class QTableWidget;
class QVBoxLayout;
class QWidget;

namespace salaryreport::views {
class PaginationBar;
}

namespace salaryreport::views::ui_utils {

enum class MenuIconKind {
    Add,
    Edit,
    Delete,
    Refresh,
    UploadCsv,
    DownloadPdf,
    SendEmail,
    OpenTab,
    Preview,
    Copy,
    ZoomIn,
    ZoomOut,
    Building,
    Branch,
    OrgTree,
    Users,
    Shield,
    Clock,
    Tax,
    TableMap,
    Mail
};

QIcon makeMenuIcon(MenuIconKind kind, const QColor& color);

QPushButton* createIconActionBtn(MenuIconKind kind, const QString& tooltip, QWidget* parent, bool isPrimary = false,
                                 bool isDanger = false);

QWidget* createPanelTitleBlock(const QString& title, const QString& subtitle, QWidget* parent);

QTabBar* createSubTabBar(const QStringList& labels, QWidget* parent, QWidget** outWrapper);

QTableWidget* createCleanTable(const QStringList& headers, int stretchCol, QWidget* parent);

void fitTableColumnsToContent(QTableWidget* table);
void enableTableAutoFit(QTableWidget* table, int stretchCol = -1);

struct TableContextCallbacks {
    std::function<void()> onAdd;
    std::function<void(int row)> onEdit;
    std::function<void(int row)> onDelete;
    std::function<void()> onRefresh;
    QString openLabel;
    std::function<void(int row)> onOpen;
    QString detailLabel;
    std::function<void(int row)> onDetail;
    std::function<void()> onDeleteAll;
    QString deleteAllPermission{QStringLiteral("system.delete_all")};
    QStringList addPermissions;
    QStringList editPermissions;
    QStringList deletePermissions;
    QStringList detailPermissions;
    QStringList openPermissions;
};

struct ScaffoldPermissions {
    QStringList addPerms;
    QStringList editPerms;
    QStringList deletePerms;
};

void attachTableContextMenu(QTableWidget* table, const TableContextCallbacks& cb);

QString defaultSaveFilePath(const QString& defaultFileName);

struct RecordDetailAction {
    MenuIconKind kind;
    QString tooltip;
    bool isPrimary{false};
    bool isDanger{false};
    std::function<void()> onTriggered;
};

QWidget* createRecordDetailTab(const QString& title, const QString& subtitle,
                               const QList<QPair<QString, QString>>& fields, QWidget* parent,
                               const QStringList& tableHeaders = {}, const QList<QStringList>& tableRows = {},
                               bool showSignatures = false, const QList<RecordDetailAction>& headerActions = {});

struct PageRange {
    int offset{0};
    int end{0};
};

PageRange computePageRange(PaginationBar* bar, int totalItems);

bool ensureTenantForAction(const QString& currentCorpId, const QString& currentBranchId, QString& outCorpId,
                           QString& outBranchId, ThemeMode mode, QWidget* parent, bool needBranch = true);

QTableWidget* createStandardListScaffold(QWidget* host, const QString& title, const QString& subtitle,
                                         const QStringList& headers, int stretchCol, const QString& addTip,
                                         const std::function<void()>& onRefresh, const std::function<void()>& onAdd,
                                         const std::function<void(int)>& onEdit,
                                         const std::function<void(int)>& onDelete,
                                         const std::function<void(int)>& onDetail = {},
                                         PaginationBar** outPagination = nullptr,
                                         const std::function<void()>& onDeleteAll = {},
                                         const ScaffoldPermissions& perms = {});

QTableWidget* createSubTabTable(QWidget* host, const QStringList& headers, int stretchCol,
                                const std::function<void()>& onRefresh, const std::function<void()>& onAdd,
                                const std::function<void(int)>& onEdit, const std::function<void(int)>& onDelete,
                                PaginationBar** outPagination = nullptr,
                                const std::function<void()>& onDeleteAll = {},
                                const ScaffoldPermissions& perms = {});

QWidget* createTableSearchBar(QTableWidget* table, QWidget* parent, PaginationBar* pagination = nullptr,
                               const std::function<void()>& onReload = {});

QWidget* makeFieldBlock(const QString& labelText, QWidget* inputWidget, QWidget* parent, bool required = false);
QWidget* makeToggleBlock(const QString& labelText, QWidget* toggleWidget, QWidget* parent);

void attachCurrencyGrouping(QLineEdit* edit);
double parseGroupedCurrency(const QString& text);
QString formatGroupedNumber(qint64 amount);

struct FormTabScaffold {
    QVBoxLayout* rootLayout{nullptr};
    QWidget* headerBar{nullptr};
    QHBoxLayout* headerRow{nullptr};
    QWidget* body{nullptr};
    QVBoxLayout* bodyLayout{nullptr};
    QGridLayout* grid{nullptr};
    QPushButton* submitButton{nullptr};
};

FormTabScaffold createFormTabScaffold(QWidget* host, const QString& title, const QString& subtitle,
                                      const QString& submitText);

} // namespace salaryreport::views::ui_utils
