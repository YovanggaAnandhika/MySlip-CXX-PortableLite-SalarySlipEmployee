#pragma once

#include "modules/auth/AuthModels.h"
#include "views/theme/SalaryTheme.h"

#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QSplitter;

namespace salaryreport::views {

class WorkspaceTabWidget;

class SalaryWorkspacePage : public QWidget {
    Q_OBJECT
public:
    explicit SalaryWorkspacePage(ThemeMode mode, QWidget* parent = nullptr);

    void setThemeMode(ThemeMode mode);
    void refreshContext(const modules::auth::SessionRecord& session);
    void openOrFocusModuleTab(int moduleIdx, const QString& title);
    void openBatchDetailTab(const QString& batchId, const QString& batchTitle);
    void openSlipDetailTab(const QString& itemId, const QString& slipTitle);
    void openBlankSlipPreviewTab();
    void openFormTab(const QString& tabKey, const QString& title, QWidget* formWidget);
    void closeTabByKey(const QString& tabKey);
    void handleCloseActiveTab();

signals:
    void logoutRequested();
    void themeToggleRequested();

private:
    void setupUi();
    void setupHeaderBar();
    void setupSidebar();
    void setupTabWorkspace();
    void setupFooterBar();
    void setSidebarCollapsed(bool collapsed);
    void updateHeaderBrandAreaWidth();
    void updateClock();
    void updateTelemetry();
    void applyHeaderVisuals();
    void applySidebarVisuals();
    void openTenantSwitcher();
    void applyTenantContext(const QString& corpId, const QString& corpName, const QString& branchId,
                            const QString& branchName);
    void loadCorpBranchSelectors();
    void updateSidebarPermissions();
    bool focusExistingTab(const QString& tabKey);
    void attachTabCloseButton(int tabIndex);
    void closeTabAt(int index);
    void showTabContextMenu(const QPoint& pos);
    void openMyProfileTab();
    QWidget* createModuleWidget(int moduleIdx);

    ThemeMode mode_{ThemeMode::Light};
    modules::auth::SessionRecord session_;
    QString activeCorpId_;
    QString activeBranchId_;
    QString activeCorpName_;
    QString activeBranchName_;
    bool sidebarCollapsed_{false};
    int activeNavIdx_{-1};

    QWidget* headerBar_{nullptr};
    QWidget* headerBrandArea_{nullptr};
    QLabel* brandLogoLbl_{nullptr};
    QWidget* brandTextWrap_{nullptr};
    QLabel* brandTitleLbl_{nullptr};
    QLabel* brandSubLbl_{nullptr};
    QPushButton* sidebarToggleBtn_{nullptr};
    QPushButton* tenantSwitchBtn_{nullptr};
    QLabel* tenantCorpLbl_{nullptr};
    QLabel* tenantBranchLbl_{nullptr};
    QLabel* clockDateLbl_{nullptr};
    QLabel* clockTimeLbl_{nullptr};
    QLabel* ramIconLbl_{nullptr};
    QLabel* ramInfoLbl_{nullptr};
    QLabel* trafficIconLbl_{nullptr};
    QLabel* trafficInfoLbl_{nullptr};
    QLabel* userNameLbl_{nullptr};
    QLabel* userRoleLbl_{nullptr};
    QPushButton* avatarBtn_{nullptr};
    quint64 lastTrafficBytes_{0};

    QSplitter* bodySplitter_{nullptr};
    QWidget* sidebar_{nullptr};
    QVector<QPushButton*> navButtons_;

    QWidget* rightPane_{nullptr};
    WorkspaceTabWidget* tabWidget_{nullptr};
    QWidget* footerBar_{nullptr};
    QLabel* footerStatusLbl_{nullptr};
};

} // namespace salaryreport::views
