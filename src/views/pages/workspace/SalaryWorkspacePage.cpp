#include "views/pages/workspace/SalaryWorkspacePage.h"

#include "core/async/AsyncTaskRunner.h"
#include "core/sync/FirestoreSyncEngine.h"
#include "database/DatabaseManager.h"
#include "modules/auth/AuthRepository.h"
#include "modules/auth/AuthService.h"
#include "modules/organization/OrganizationRepository.h"
#include "views/components/auth/AccountPages.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/master/MasterPanel.h"
#include "views/components/salary/SalaryBatchListPanel.h"
#include "views/components/salary/detail/SalaryBatchDetailTab.h"
#include "views/components/salary/detail/SalarySlipDetailTab.h"
#include "views/components/settings/SmtpConfigPanel.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/dialogs/common/OptionPickerDialog.h"
#include "views/pages/workspace/WorkspaceTabWidgets.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSplitter>
#include <QStyle>
#include <QSvgRenderer>
#include <QTabBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#ifdef Q_OS_MACOS
#include <mach/mach.h>
#elif defined(Q_OS_WIN)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <psapi.h>
#include <windows.h>
#elif defined(Q_OS_LINUX)
#include <QFile>
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

namespace salaryreport::views {

namespace {
quint64 currentProcessMemoryBytes() {
#ifdef Q_OS_MACOS
    mach_task_basic_info info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) ==
        KERN_SUCCESS) {
        return static_cast<quint64>(info.resident_size);
    }
    return 0;
#elif defined(Q_OS_WIN)
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        return static_cast<quint64>(pmc.WorkingSetSize);
    }
    return 0;
#elif defined(Q_OS_LINUX)
    QFile f(u"/proc/self/statm"_s);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QList<QByteArray> parts = f.readLine().trimmed().split(' ');
        if (parts.size() >= 2) {
            bool ok = false;
            const quint64 pages = parts.at(1).toULongLong(&ok);
            if (ok) {
                const long pageSize = sysconf(_SC_PAGESIZE);
                return pages * static_cast<quint64>(pageSize > 0 ? pageSize : 4096);
            }
        }
    }
    return 0;
#else
    return 0;
#endif
}

QString formatByteSize(quint64 bytes) {
    constexpr double kKB = 1024.0;
    constexpr double kMB = 1024.0 * 1024.0;
    constexpr double kGB = 1024.0 * 1024.0 * 1024.0;
    if (bytes < 1024ULL) {
        return u"%1 B"_s.arg(bytes);
    }
    if (bytes < 1024ULL * 1024ULL) {
        return u"%1 KB"_s.arg(static_cast<double>(bytes) / kKB, 0, 'f', 1);
    }
    if (bytes < 1024ULL * 1024ULL * 1024ULL) {
        return u"%1 MB"_s.arg(static_cast<double>(bytes) / kMB, 0, 'f', 1);
    }
    return u"%1 GB"_s.arg(static_cast<double>(bytes) / kGB, 0, 'f', 2);
}

QPixmap makeBrandLogoPixmap(bool, int logicalSize, qreal dpr) {
    return renderHiDpiPixmap(logicalSize, dpr, [](QPainter& p, int sz) {
        QSvgRenderer renderer(u":/icons/app_logo.svg"_s);
        renderer.render(&p, QRectF(0, 0, sz, sz));
    });
}

QIcon makeSidebarToggleIcon(bool collapsed, const QColor& color) {
    return renderHiDpiIcon(18, [collapsed, color](QPainter& p, int) {
        p.setPen(QPen(color, 2.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (collapsed) {
            p.drawLine(QPointF(7.2, 4.8), QPointF(11.6, 9.0));
            p.drawLine(QPointF(11.6, 9.0), QPointF(7.2, 13.2));
        } else {
            p.drawLine(QPointF(10.8, 4.8), QPointF(6.4, 9.0));
            p.drawLine(QPointF(6.4, 9.0), QPointF(10.8, 13.2));
        }
    });
}

QPixmap makeRamIconPixmap(const QColor& color, qreal dpr) {
    return renderHiDpiPixmap(14, dpr, [color](QPainter& p, int sz) {
        p.scale(sz / 14.0, sz / 14.0);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(color, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(2.5, 3.0, 9.0, 8.0), 1.5, 1.5);
        p.drawRect(QRectF(4.8, 5.2, 4.4, 3.6));
        for (const qreal x : {4.5, 7.0, 9.5}) {
            p.drawLine(QPointF(x, 1.5), QPointF(x, 3.0));
            p.drawLine(QPointF(x, 11.0), QPointF(x, 12.5));
        }
    });
}

QPixmap makeTrafficIconPixmap(const QColor& color, qreal dpr) {
    return renderHiDpiPixmap(14, dpr, [color](QPainter& p, int sz) {
        p.scale(sz / 14.0, sz / 14.0);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(color, 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(QPointF(4.5, 11.5), QPointF(4.5, 2.5));
        p.drawLine(QPointF(2.2, 4.8), QPointF(4.5, 2.5));
        p.drawLine(QPointF(6.8, 4.8), QPointF(4.5, 2.5));
        p.drawLine(QPointF(9.5, 2.5), QPointF(9.5, 11.5));
        p.drawLine(QPointF(7.2, 9.2), QPointF(9.5, 11.5));
        p.drawLine(QPointF(11.8, 9.2), QPointF(9.5, 11.5));
    });
}
} // namespace

SalaryWorkspacePage::SalaryWorkspacePage(ThemeMode mode, QWidget* parent) : QWidget(parent), mode_(mode) {
    setObjectName(u"WorkspacePage"_s);
    setupUi();

    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this]() {
        updateClock();
        updateTelemetry();
    });
    timer->start(1000);
    updateClock();
    updateTelemetry();

    connect(&core::sync::FirestoreSyncEngine::instance(), &core::sync::FirestoreSyncEngine::remoteChangesApplied,
            this, [this]() {
                loadCorpBranchSelectors();
                updateSidebarPermissions();
                applyTenantContext(activeCorpId_, activeCorpName_, activeBranchId_, activeBranchName_);
            },
            Qt::QueuedConnection);
}

void SalaryWorkspacePage::setupUi() {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    setupHeaderBar();
    outer->addWidget(headerBar_);

    bodySplitter_ = new QSplitter(Qt::Horizontal, this);
    bodySplitter_->setHandleWidth(1);
    setupSidebar();
    setupTabWorkspace();
    setupFooterBar();

    bodySplitter_->addWidget(sidebar_);
    bodySplitter_->addWidget(rightPane_);
    bodySplitter_->setStretchFactor(0, 0);
    bodySplitter_->setStretchFactor(1, 1);

    outer->addWidget(bodySplitter_, 1);
}

void SalaryWorkspacePage::setupHeaderBar() {
    headerBar_ = new QWidget(this);
    headerBar_->setObjectName(u"WorkspaceHeader"_s);
    headerBar_->setAttribute(Qt::WA_StyledBackground, true);
    headerBar_->setFixedHeight(60);

    auto* hLayout = new QGridLayout(headerBar_);
    hLayout->setContentsMargins(16, 8, 16, 8);
    hLayout->setHorizontalSpacing(12);
    hLayout->setVerticalSpacing(0);
    hLayout->setColumnStretch(0, 1);
    hLayout->setColumnStretch(1, 0);
    hLayout->setColumnStretch(2, 1);

    // Zona Kiri: Brand Area (Logo + Nama App & Subtitle rapat + Tombol Collapse/Expand di kanan) + Corp/Branch
    auto* leftWrap = new QWidget(headerBar_);
    leftWrap->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* leftWrapLayout = new QHBoxLayout(leftWrap);
    leftWrapLayout->setContentsMargins(0, 0, 0, 0);
    leftWrapLayout->setSpacing(10);

    headerBrandArea_ = new QWidget(leftWrap);
    auto* brandAreaLayout = new QHBoxLayout(headerBrandArea_);
    brandAreaLayout->setContentsMargins(0, 0, 0, 0);
    brandAreaLayout->setSpacing(10);

    brandLogoLbl_ = new QLabel(headerBrandArea_);
    brandLogoLbl_->setFixedSize(34, 34);

    brandTextWrap_ = new QWidget(headerBrandArea_);
    auto* brandTextCol = new QVBoxLayout(brandTextWrap_);
    brandTextCol->setContentsMargins(0, 0, 0, 0);
    brandTextCol->setSpacing(0);
    brandTextCol->addStretch(1);

    brandTitleLbl_ = new QLabel(QStringLiteral(SALARYREPORT_BRAND_UPPER), brandTextWrap_);
    QFont brandFont = brandTitleLbl_->font();
    brandFont.setWeight(QFont::Black);
    brandTitleLbl_->setFont(brandFont);
    brandTitleLbl_->setStyleSheet(u"font-size: 15.5px; font-weight: 900; letter-spacing: 1.2px;"_s);

    brandSubLbl_ = new QLabel(u"Payroll & Slip Terminal"_s, brandTextWrap_);
    brandSubLbl_->setObjectName(u"MutedLbl"_s);
    brandSubLbl_->setStyleSheet(u"font-size: 10px; font-weight: 600;"_s);

    brandTextCol->addWidget(brandTitleLbl_);
    brandTextCol->addWidget(brandSubLbl_);
    brandTextCol->addStretch(1);

    sidebarToggleBtn_ = new QPushButton(headerBrandArea_);
    sidebarToggleBtn_->setObjectName(u"SidebarToggleButton"_s);
    sidebarToggleBtn_->setFixedSize(30, 30);
    sidebarToggleBtn_->setIconSize(QSize(18, 18));
    sidebarToggleBtn_->setCursor(Qt::PointingHandCursor);
    sidebarToggleBtn_->setFocusPolicy(Qt::NoFocus);
    sidebarToggleBtn_->setToolTip(u"Sembunyikan / Tampilkan Sidebar"_s);
    connect(sidebarToggleBtn_, &QPushButton::clicked, this, [this]() { setSidebarCollapsed(!sidebarCollapsed_); });

    brandAreaLayout->addWidget(brandLogoLbl_);
    brandAreaLayout->addWidget(brandTextWrap_);
    brandAreaLayout->addStretch(1);
    brandAreaLayout->addWidget(sidebarToggleBtn_);

    auto* tenantSwitchBox = new QWidget(leftWrap);
    auto* tenantSwitchLayout = new QHBoxLayout(tenantSwitchBox);
    tenantSwitchLayout->setContentsMargins(0, 0, 0, 0);
    tenantSwitchLayout->setSpacing(6);

    auto* tenantBtn = new ModernIconButton(IconKind::Building, u"F9"_s, u"Pilih Perusahaan / Cabang [F9]"_s,
                                           tenantSwitchBox);
    tenantBtn->setObjectName(u"WsTenantSwitchBtn"_s);
    tenantBtn->applyTheme(mode_);
    tenantSwitchBtn_ = tenantBtn;
    connect(tenantBtn, &QPushButton::clicked, this, &SalaryWorkspacePage::openTenantSwitcher);

    auto* tenantInfoBox = new QFrame(tenantSwitchBox);
    tenantInfoBox->setObjectName(u"HeaderTenantBox"_s);
    auto* tenantInfoCol = new QVBoxLayout(tenantInfoBox);
    tenantInfoCol->setContentsMargins(2, 0, 4, 0);
    tenantInfoCol->setSpacing(0);
    tenantInfoCol->addStretch(1);
    tenantCorpLbl_ = new QLabel(u"-"_s, tenantInfoBox);
    tenantCorpLbl_->setStyleSheet(u"font-size: 12px; font-weight: 700;"_s);
    tenantBranchLbl_ = new QLabel(u"-"_s, tenantInfoBox);
    tenantBranchLbl_->setObjectName(u"MutedLbl"_s);
    tenantBranchLbl_->setStyleSheet(u"font-size: 10px; font-weight: 600;"_s);
    tenantInfoCol->addWidget(tenantCorpLbl_);
    tenantInfoCol->addWidget(tenantBranchLbl_);
    tenantInfoCol->addStretch(1);

    tenantSwitchLayout->addWidget(tenantBtn, 0, Qt::AlignVCenter);
    tenantSwitchLayout->addWidget(tenantInfoBox, 0, Qt::AlignVCenter);

    auto* f9Shortcut = new QShortcut(QKeySequence(Qt::Key_F9), this);
    f9Shortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(f9Shortcut, &QShortcut::activated, this, &SalaryWorkspacePage::openTenantSwitcher);

    leftWrapLayout->addWidget(headerBrandArea_);
    leftWrapLayout->addWidget(tenantSwitchBox);
    leftWrapLayout->addStretch(1);

    // Zona Tengah: Jam & Tanggal Realtime di Tengah Header
    auto* centerWrap = new QWidget(headerBar_);
    auto* centerLayout = new QHBoxLayout(centerWrap);
    centerLayout->setContentsMargins(4, 0, 4, 0);
    centerLayout->setAlignment(Qt::AlignCenter);

    auto* clockBox = new QFrame(centerWrap);
    clockBox->setObjectName(u"HeaderClockBox"_s);
    auto* clockCol = new QVBoxLayout(clockBox);
    clockCol->setContentsMargins(10, 2, 10, 2);
    clockCol->setSpacing(1);
    clockDateLbl_ = new QLabel(u"-"_s, clockBox);
    clockDateLbl_->setObjectName(u"MutedLbl"_s);
    clockDateLbl_->setAlignment(Qt::AlignCenter);
    clockDateLbl_->setStyleSheet(u"font-size: 10.5px; font-weight: 600;"_s);
    clockTimeLbl_ = new QLabel(u"--:--:--"_s, clockBox);
    clockTimeLbl_->setAlignment(Qt::AlignCenter);
    clockTimeLbl_->setStyleSheet(u"font-size: 14px; font-weight: 800; letter-spacing: 0.4px;"_s);
    clockCol->addWidget(clockDateLbl_);
    clockCol->addWidget(clockTimeLbl_);
    centerLayout->addWidget(clockBox);

    // Zona Kanan: Memory, Trafik, Tombol Tema F7, User Info & Avatar
    auto* rightWrap = new QWidget(headerBar_);
    rightWrap->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* rightLayout = new QHBoxLayout(rightWrap);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(12);

    auto makeMetricWidget = [&](QLabel*& iconLblOut, QLabel*& infoLblOut) {
        auto* wrap = new QWidget(rightWrap);
        auto* row = new QHBoxLayout(wrap);
        row->setContentsMargins(2, 0, 2, 0);
        row->setSpacing(5);
        iconLblOut = new QLabel(wrap);
        iconLblOut->setFixedSize(14, 14);
        infoLblOut = new QLabel(wrap);
        infoLblOut->setTextFormat(Qt::RichText);
        infoLblOut->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        infoLblOut->setMargin(0);
        infoLblOut->setIndent(0);
        row->addWidget(iconLblOut, 0, Qt::AlignVCenter);
        row->addWidget(infoLblOut, 0, Qt::AlignVCenter);
        return wrap;
    };

    auto* ramBox = makeMetricWidget(ramIconLbl_, ramInfoLbl_);
    auto* trafficBox = makeMetricWidget(trafficIconLbl_, trafficInfoLbl_);

    auto* themeBtn = new ModernIconButton(mode_ == ThemeMode::Dark ? IconKind::Sun : IconKind::Moon, u"F7"_s,
                                          u"Tema [F7]"_s, rightWrap);
    themeBtn->setObjectName(u"WsThemeBtn"_s);
    themeBtn->applyTheme(mode_);
    connect(themeBtn, &QPushButton::clicked, this, &SalaryWorkspacePage::themeToggleRequested);

    auto* userBox = new QWidget(rightWrap);
    auto* userCol = new QVBoxLayout(userBox);
    userCol->setContentsMargins(0, 0, 0, 0);
    userCol->setSpacing(0);
    userCol->addStretch(1);
    userNameLbl_ = new QLabel(u"-"_s, userBox);
    userNameLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    userNameLbl_->setStyleSheet(u"font-size: 12px; font-weight: 700;"_s);
    userRoleLbl_ = new QLabel(u"-"_s, userBox);
    userRoleLbl_->setObjectName(u"MutedLbl"_s);
    userRoleLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    userRoleLbl_->setStyleSheet(u"font-size: 10px;"_s);
    userCol->addWidget(userNameLbl_);
    userCol->addWidget(userRoleLbl_);
    userCol->addStretch(1);

    avatarBtn_ = new QPushButton(u"SR"_s, rightWrap);
    avatarBtn_->setFixedSize(36, 36);
    avatarBtn_->setFocusPolicy(Qt::NoFocus);
    avatarBtn_->setCursor(Qt::PointingHandCursor);
    avatarBtn_->setToolTip(u"Akun & Keluar"_s);

    connect(avatarBtn_, &QPushButton::clicked, this, [this]() {
        QMenu menu(avatarBtn_);
        const QColor fg = QGuiApplication::palette().color(QPalette::Text);
        auto* profileInfo = menu.addAction(u"%1 (%2)"_s.arg(session_.fullName, session_.employeeCode));
        profileInfo->setEnabled(false);
        menu.addSeparator();
        auto* myProfileAct = menu.addAction(ui_utils::makeMenuIcon(ui_utils::MenuIconKind::Users, fg), u"Profil Saya"_s);
        connect(myProfileAct, &QAction::triggered, this, &SalaryWorkspacePage::openMyProfileTab);
        if (modules::auth::AuthService::hasAnyPermission(
                {u"master.account.manage"_s, u"auth.session.view"_s, u"auth.session.revoke"_s})) {
            auto* sessionsAct = menu.addAction(ui_utils::makeMenuIcon(ui_utils::MenuIconKind::Clock, fg), u"Sesi Login"_s);
            connect(sessionsAct, &QAction::triggered, this, [this]() { openOrFocusModuleTab(3, u"Sesi Login"_s); });
        }
        auto* logoutAct = menu.addAction(makeVectorIcon(IconKind::Logout, QColor(u"#EF4444"_s), 16), u"Keluar"_s);
        connect(logoutAct, &QAction::triggered, this, [this]() {
            if (FramelessModalDialog::confirm(u"Keluar"_s, u"Keluar dari sesi saat ini?"_s, mode_, this, true)) {
                emit logoutRequested();
            }
        });
        menu.exec(avatarBtn_->mapToGlobal(QPoint(0, avatarBtn_->height() + 4)));
    });

    rightLayout->addStretch(1);
    rightLayout->addWidget(ramBox);
    rightLayout->addWidget(trafficBox);
    rightLayout->addWidget(themeBtn);
    rightLayout->addWidget(userBox);
    rightLayout->addWidget(avatarBtn_);

    hLayout->addWidget(leftWrap, 0, 0, Qt::AlignVCenter);
    hLayout->addWidget(centerWrap, 0, 1, Qt::AlignCenter);
    hLayout->addWidget(rightWrap, 0, 2, Qt::AlignVCenter);

    updateHeaderBrandAreaWidth();
    applyHeaderVisuals();
}

void SalaryWorkspacePage::setupSidebar() {
    sidebar_ = new QWidget(bodySplitter_);
    sidebar_->setObjectName(u"WorkspaceSidebar"_s);
    sidebar_->setAttribute(Qt::WA_StyledBackground, true);
    sidebar_->setFixedWidth(256);

    auto* outerSide = new QVBoxLayout(sidebar_);
    outerSide->setContentsMargins(0, 0, 0, 0);
    outerSide->setSpacing(0);

    auto* scroll = new QScrollArea(sidebar_);
    scroll->setObjectName(u"FormScroll"_s);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* inner = new QWidget(scroll);
    inner->setObjectName(u"FormBody"_s);
    auto* vl = new QVBoxLayout(inner);
    vl->setContentsMargins(8, 12, 8, 12);
    vl->setSpacing(4);

    int currentGroupIdx = -1;
    auto addGroup = [&](const QString& text) {
        ++currentGroupIdx;
        auto* lbl = new QLabel(text, inner);
        lbl->setObjectName(u"SectionTitle"_s);
        lbl->setProperty("groupIdx", currentGroupIdx);
        vl->addWidget(lbl);
    };

    auto addNav = [&](int idx, const QString& title, const QString& desc, ui_utils::MenuIconKind iconKind,
                      const QString& perm) {
        auto* btn = new QPushButton(inner);
        btn->setObjectName(u"SidebarNavBtn"_s);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setMinimumHeight(50);
        btn->setProperty("moduleIdx", idx);
        btn->setProperty("groupIdx", currentGroupIdx);
        btn->setProperty("reqPerm", perm);
        btn->setProperty("navTitle", title);

        auto* row = new QHBoxLayout(btn);
        row->setContentsMargins(10, 6, 10, 6);
        row->setSpacing(10);

        auto* iconLbl = new QLabel(btn);
        iconLbl->setObjectName(u"SidebarItemIcon"_s);
        iconLbl->setProperty("iconKind", static_cast<int>(iconKind));
        iconLbl->setFixedSize(18, 18);
        iconLbl->setAttribute(Qt::WA_TransparentForMouseEvents);

        auto* textWrap = new QWidget(btn);
        textWrap->setStyleSheet(u"background: transparent; border: none;"_s);
        auto* tCol = new QVBoxLayout(textWrap);
        tCol->setContentsMargins(0, 0, 0, 0);
        tCol->setSpacing(1);
        auto* tLbl = new QLabel(title, textWrap);
        tLbl->setObjectName(u"NavTitle"_s);
        tLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto* dLbl = new QLabel(desc, textWrap);
        dLbl->setObjectName(u"NavDesc"_s);
        dLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        tCol->addWidget(tLbl);
        tCol->addWidget(dLbl);

        row->addWidget(iconLbl, 0, Qt::AlignVCenter);
        row->addWidget(textWrap, 1);

        connect(btn, &QPushButton::clicked, this, [this, idx, title]() { openOrFocusModuleTab(idx, title); });
        vl->addWidget(btn);
        navButtons_.append(btn);
    };

    using MK = ui_utils::MenuIconKind;
    addGroup(u"PAYROLL"_s);
    addNav(0, u"Data Gaji"_s, u"Batch bulanan, CSV & slip PDF"_s, MK::UploadCsv, u"salary.view"_s);

    addGroup(u"AKUN & KEAMANAN"_s);
    addNav(1, u"Karyawan & Akun"_s, u"Email slip, tgl lahir & role"_s, MK::Users, u"master.account.manage"_s);
    addNav(2, u"Role & Permission"_s, u"Hak akses & daftar izin"_s, MK::Shield, u"master.account.manage"_s);
    addNav(3, u"Sesi Login"_s, u"Monitoring sesi aktif"_s, MK::Clock, u"master.account.manage"_s);

    addGroup(u"MASTER"_s);
    addNav(4, u"Master"_s, u"Organisasi, pajak & CSV"_s, MK::OrgTree, u"master.org.manage"_s);

    addGroup(u"PENGATURAN EMAIL"_s);
    addNav(5, u"Konfigurasi SMTP"_s, u"Server pengirim slip PDF"_s, MK::Mail, u"config.smtp.manage"_s);

    vl->addStretch(1);
    scroll->setWidget(inner);
    outerSide->addWidget(scroll);
    applySidebarVisuals();
}

void SalaryWorkspacePage::setupTabWorkspace() {
    rightPane_ = new QWidget(bodySplitter_);
    auto* rLayout = new QVBoxLayout(rightPane_);
    rLayout->setContentsMargins(0, 0, 0, 0);
    rLayout->setSpacing(0);

    tabWidget_ = new WorkspaceTabWidget(rightPane_);
    tabWidget_->setThemeMode(mode_);
    tabWidget_->setEmptyOverlay(
        new WorkspaceEmptyState([this](int idx, const QString& title) { openOrFocusModuleTab(idx, title); }, tabWidget_));
    tabWidget_->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tabWidget_->tabBar(), &QWidget::customContextMenuRequested, this, &SalaryWorkspacePage::showTabContextMenu);
    connect(tabWidget_, &WorkspaceTabWidget::currentChanged, this, [this](int idx) {
        tabWidget_->setEmptyState(idx < 0 || tabWidget_->count() == 0);
        int activeMod = -1;
        if (idx >= 0) {
            const QString k = tabWidget_->widget(idx)->property("tabKey").toString();
            if (k.startsWith(u"module:"_s)) {
                activeMod = k.section(':', 1, 1).toInt();
            }
        }
        activeNavIdx_ = activeMod;
        applySidebarVisuals();
    });

    rLayout->addWidget(tabWidget_, 1);
}

void SalaryWorkspacePage::setupFooterBar() {
    footerBar_ = new QWidget(rightPane_);
    footerBar_->setObjectName(u"WorkspaceFooter"_s);
    footerBar_->setAttribute(Qt::WA_StyledBackground, true);
    footerBar_->setFixedHeight(44);

    auto* fl = new QHBoxLayout(footerBar_);
    fl->setContentsMargins(20, 0, 20, 0);
    fl->setSpacing(12);
    auto* verLbl = new QLabel(QStringLiteral(SALARYREPORT_APP_NAME " v" SALARYREPORT_APP_VERSION), footerBar_);
    verLbl->setObjectName(u"MutedLbl"_s);
    verLbl->setStyleSheet(u"font-size: 11.5px; font-weight: 600;"_s);
    auto* hintLbl = new QLabel(
        u"F9: Perusahaan & Cabang  ·  2× Klik: Detail & Preview  ·  Ctrl+W: Tutup Tab  ·  F7: Tema"_s,
        footerBar_);
    hintLbl->setObjectName(u"MutedLbl"_s);
    hintLbl->setStyleSheet(u"font-size: 11.5px;"_s);
    auto* creditBtn = new QPushButton(u"Created By Yovangga Anandhika"_s, footerBar_);
    creditBtn->setObjectName(u"FooterCreditBtn"_s);
    creditBtn->setFlat(true);
    creditBtn->setCursor(Qt::PointingHandCursor);
    creditBtn->setToolTip(u"https://github.com/YovanggaAnandhika"_s);
    creditBtn->setStyleSheet(
        u"QPushButton#FooterCreditBtn { background: transparent; border: none; color: #64748B; "
        "font-size: 11.5px; font-weight: 600; padding: 0px; } "
        "QPushButton#FooterCreditBtn:hover { color: #2563EB; text-decoration: underline; }"_s);
    connect(creditBtn, &QPushButton::clicked, this,
            []() { QDesktopServices::openUrl(QUrl(u"https://github.com/YovanggaAnandhika"_s)); });

    fl->addWidget(verLbl);
    fl->addStretch(1);
    fl->addWidget(hintLbl);
    fl->addStretch(1);
    fl->addWidget(creditBtn);

    qobject_cast<QVBoxLayout*>(rightPane_->layout())->addWidget(footerBar_);
}

void SalaryWorkspacePage::setSidebarCollapsed(bool collapsed) {
    sidebarCollapsed_ = collapsed;
    if (sidebar_) {
        sidebar_->setFixedWidth(sidebarCollapsed_ ? 0 : 256);
        sidebar_->setVisible(!sidebarCollapsed_);
    }
    updateHeaderBrandAreaWidth();
    applyHeaderVisuals();
}

void SalaryWorkspacePage::updateHeaderBrandAreaWidth() {
    if (!headerBrandArea_) return;
    if (brandTextWrap_) brandTextWrap_->setVisible(!sidebarCollapsed_);
    if (brandLogoLbl_) {
        const int logoSz = sidebarCollapsed_ ? 28 : 34;
        brandLogoLbl_->setFixedSize(logoSz, logoSz);
    }
    if (sidebarToggleBtn_) {
        const int btnSz = sidebarCollapsed_ ? 28 : 30;
        sidebarToggleBtn_->setFixedSize(btnSz, btnSz);
    }
    if (headerBar_) {
        if (auto* gl = qobject_cast<QGridLayout*>(headerBar_->layout())) {
            gl->setContentsMargins(sidebarCollapsed_ ? 14 : 16, 8, 16, 8);
        }
    }
    headerBrandArea_->setFixedWidth(sidebarCollapsed_ ? 70 : (256 - 16));
}

void SalaryWorkspacePage::updateClock() {
    static const QStringList kHari = {u"Senin"_s, u"Selasa"_s, u"Rabu"_s,  u"Kamis"_s,
                                      u"Jumat"_s, u"Sabtu"_s,  u"Minggu"_s};
    static const QStringList kBulan = {u"Januari"_s,   u"Februari"_s, u"Maret"_s,    u"April"_s,
                                       u"Mei"_s,       u"Juni"_s,     u"Juli"_s,     u"Agustus"_s,
                                       u"September"_s, u"Oktober"_s,  u"November"_s, u"Desember"_s};
    const auto now = QDateTime::currentDateTime();
    const QDate d = now.date();
    const QString hari = (d.dayOfWeek() >= 1 && d.dayOfWeek() <= 7) ? kHari[d.dayOfWeek() - 1] : QString();
    const QString bulan = (d.month() >= 1 && d.month() <= 12) ? kBulan[d.month() - 1] : QString();
    if (clockDateLbl_) clockDateLbl_->setText(u"%1, %2 %3 %4"_s.arg(hari).arg(d.day()).arg(bulan).arg(d.year()));
    if (clockTimeLbl_) clockTimeLbl_->setText(now.toString(u"HH:mm:ss"_s));
}

void SalaryWorkspacePage::updateTelemetry() {
    if (!ramInfoLbl_ || !trafficInfoLbl_) return;

    const auto p = SalaryTheme::colors(mode_);
    const quint64 ramBytes = currentProcessMemoryBytes();
    const QString ramText = (ramBytes > 0) ? formatByteSize(ramBytes) : u"-"_s;

    ramInfoLbl_->setText(
        u"<div style=\"margin:0; padding:0; line-height:92%;\">"
        u"<span style=\"font-size:10px; font-weight:700; letter-spacing:0.4px; color:%1;\">MEMORY</span><br/>"
        u"<span style=\"font-size:12px; font-weight:700; color:%2;\">%3</span>"
        u"</div>"_s.arg(p.textSecondary.name(), p.textPrimary.name(), ramText));
    ramInfoLbl_->setToolTip(u"Total penggunaan memori aplikasi: %1"_s.arg(ramText));

    const auto& db = database::DatabaseManager::instance();
    const quint64 tx = db.txBytes();
    const quint64 rx = db.rxBytes();
    const quint64 total = tx + rx;
    const quint64 delta = (total >= lastTrafficBytes_) ? (total - lastTrafficBytes_) : 0;
    lastTrafficBytes_ = total;

    const QString rateText = formatByteSize(delta);
    const QString totalText = formatByteSize(total);
    const QString valueColor = (delta > 0) ? p.accent.name() : p.textPrimary.name();

    trafficInfoLbl_->setText(
        u"<div style=\"margin:0; padding:0; line-height:92%;\">"
        u"<span style=\"font-size:10px; font-weight:700; letter-spacing:0.4px; color:%1;\">TRAFIK</span><br/>"
        u"<span style=\"font-size:12px; font-weight:700; color:%2;\">%3</span>"
        u"</div>"_s.arg(p.textSecondary.name(), valueColor, rateText));
    trafficInfoLbl_->setToolTip(
        u"Trafik data SQLCipher / aplikasi\nLaju saat ini: %1/s\nTulis/Kirim (↑): %2\nBaca/Terima (↓): %3\nTotal Sesi: %4"_s
            .arg(rateText, formatByteSize(tx), formatByteSize(rx), totalText));
}

void SalaryWorkspacePage::applyHeaderVisuals() {
    const auto c = SalaryTheme::colors(mode_);
    const bool isDark = (mode_ == ThemeMode::Dark);
    const qreal dpr = qMax<qreal>(1.0, devicePixelRatioF());

    if (brandLogoLbl_) {
        const int sz = sidebarCollapsed_ ? 28 : 34;
        brandLogoLbl_->setPixmap(makeBrandLogoPixmap(isDark, sz, dpr));
    }
    if (sidebarToggleBtn_) {
        sidebarToggleBtn_->setIcon(makeSidebarToggleIcon(sidebarCollapsed_, c.textPrimary));
        sidebarToggleBtn_->setStyleSheet(
            u"QPushButton#SidebarToggleButton { background: transparent; border: none; border-radius: 8px; padding: 0px; }"
            "QPushButton#SidebarToggleButton:hover { background-color: %1; }"_s.arg(c.surfaceHover.name()));
    }
    if (ramIconLbl_) {
        ramIconLbl_->setPixmap(makeRamIconPixmap(c.textSecondary, dpr));
    }
    if (trafficIconLbl_) {
        trafficIconLbl_->setPixmap(makeTrafficIconPixmap(c.textSecondary, dpr));
    }
    if (auto* tb = qobject_cast<ModernIconButton*>(tenantSwitchBtn_)) {
        tb->applyTheme(mode_);
    }
    if (avatarBtn_) {
        avatarBtn_->setStyleSheet(
            u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-radius: 18px; "
            "font-size: 12px; font-weight: 800; padding: 0px; }"
            "QPushButton:hover { background-color: %2; }"_s.arg(c.accent.name(), c.accentHover.name()));
    }
    updateTelemetry();
}

void SalaryWorkspacePage::applySidebarVisuals() {
    const auto c = SalaryTheme::colors(mode_);
    const bool isDark = (mode_ == ThemeMode::Dark);
    const QColor activeBg = isDark ? QColor(u"#F5F5F5"_s) : QColor(u"#DBEAFE"_s);
    const QColor activeTitleFg = isDark ? QColor(u"#111318"_s) : QColor(u"#1D4ED8"_s);
    const QColor activeDescFg = isDark ? QColor(u"#3F3F46"_s) : QColor(u"#1E40AF"_s);

    for (auto* btn : navButtons_) {
        const bool isActive = (btn->property("moduleIdx").toInt() == activeNavIdx_);
        if (isActive) {
            btn->setStyleSheet(
                u"QPushButton#SidebarNavBtn { border: none; border-radius: 8px; padding: 0px; text-align: left; "
                "background-color: %1; }"_s.arg(activeBg.name()));
        } else {
            btn->setStyleSheet(
                u"QPushButton#SidebarNavBtn { border: none; border-radius: 8px; padding: 0px; text-align: left; "
                "background-color: transparent; }"
                "QPushButton#SidebarNavBtn:hover { background-color: %1; }"_s.arg(c.surfaceHover.name()));
        }
        if (auto* iconLbl = btn->findChild<QLabel*>(u"SidebarItemIcon"_s)) {
            const auto kind = static_cast<ui_utils::MenuIconKind>(iconLbl->property("iconKind").toInt());
            iconLbl->setPixmap(
                ui_utils::makeMenuIcon(kind, isActive ? activeTitleFg : c.textSecondary).pixmap(16, 16));
        }
        if (auto* tLbl = btn->findChild<QLabel*>(u"NavTitle"_s)) {
            tLbl->setStyleSheet(u"font-size: 13px; font-weight: %1; color: %2; background: transparent; border: none;"_s
                                    .arg(isActive ? 700 : 600)
                                    .arg((isActive ? activeTitleFg : c.textPrimary).name()));
        }
        if (auto* dLbl = btn->findChild<QLabel*>(u"NavDesc"_s)) {
            dLbl->setStyleSheet(
                u"font-size: 10.5px; font-weight: 500; color: %1; background: transparent; border: none;"_s
                    .arg((isActive ? activeDescFg : c.textSecondary).name()));
        }
    }
}

void SalaryWorkspacePage::setThemeMode(ThemeMode mode) {
    mode_ = mode;
    if (tabWidget_) tabWidget_->setThemeMode(mode_);
    if (auto* tb = findChild<ModernIconButton*>(u"WsThemeBtn"_s)) {
        tb->setIconKind(mode_ == ThemeMode::Dark ? IconKind::Sun : IconKind::Moon);
        tb->applyTheme(mode_);
    }
    applySidebarVisuals();
    applyHeaderVisuals();
    if (tabWidget_) {
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* slipTab = qobject_cast<SalarySlipDetailTab*>(tabWidget_->widget(i))) {
                slipTab->setThemeMode(mode_);
            }
        }
    }
}

void SalaryWorkspacePage::refreshContext(const modules::auth::SessionRecord& session) {
    session_ = session;
    activeCorpId_.clear();
    activeBranchId_.clear();
    activeCorpName_ = u"Semua Perusahaan"_s;
    activeBranchName_ = u"Semua Cabang"_s;

    userNameLbl_->setText(session.fullName);
    userRoleLbl_->setText(u"%1 · %2"_s.arg(session.employeeCode, session.username));
    const QStringList parts = session.fullName.trimmed().split(' ', Qt::SkipEmptyParts);
    QString initials;
    for (int i = 0; i < parts.size() && i < 2; ++i) {
        initials.append(parts[i].left(1).toUpper());
    }
    if (initials.isEmpty()) initials = u"MS"_s;
    avatarBtn_->setText(initials);
    modules::auth::AuthService::setCurrentSession(session);
    loadCorpBranchSelectors();
    updateSidebarPermissions();
    tabWidget_->setEmptyState(tabWidget_->count() == 0);
}

void SalaryWorkspacePage::loadCorpBranchSelectors() {
    if (activeCorpId_.isEmpty()) {
        activeCorpName_ = u"Semua Perusahaan"_s;
        activeBranchId_.clear();
        activeBranchName_ = u"Semua Cabang"_s;
    } else {
        modules::organization::OrganizationRepository orgRepo;
        const auto corps = orgRepo.listCorporations();
        for (const auto& c : corps) {
            if (c.id == activeCorpId_) {
                activeCorpName_ = c.name;
                break;
            }
        }
        if (activeBranchId_.isEmpty()) {
            activeBranchName_ = u"Semua Cabang"_s;
        } else {
            const auto branches = orgRepo.listBranches(activeCorpId_);
            bool foundBranch = false;
            for (const auto& b : branches) {
                if (b.id == activeBranchId_) {
                    activeBranchName_ = b.name;
                    foundBranch = true;
                    break;
                }
            }
            if (!foundBranch) {
                activeBranchId_.clear();
                activeBranchName_ = u"Semua Cabang"_s;
            }
        }
    }

    if (tenantCorpLbl_) tenantCorpLbl_->setText(activeCorpName_);
    if (tenantBranchLbl_) tenantBranchLbl_->setText(activeBranchName_);
}

void SalaryWorkspacePage::openTenantSwitcher() {
    modules::organization::OrganizationRepository orgRepo;
    const auto corps = orgRepo.listCorporations();
    if (corps.isEmpty()) {
        FramelessModalDialog::notice(u"Perusahaan Kosong"_s, u"Belum ada data perusahaan aktif."_s, mode_, this);
        return;
    }

    const bool isSwitched = (!activeCorpId_.isEmpty() || !activeBranchId_.isEmpty());

    QVector<OptionPickerDialog::Item> corpItems;
    corpItems.push_back({QString(), u"Semua Perusahaan"_s, u"Tampilkan semua perusahaan & cabang"_s});
    for (const auto& c : corps) {
        corpItems.push_back({c.id, c.name, c.code});
    }

    OptionPickerDialog corpDlg(
        u"Pilih Perusahaan"_s, u"Gunakan panah atas/bawah dan Enter untuk memilih filter perusahaan."_s, corpItems,
        activeCorpId_, isSwitched, mode_, this);
    if (corpDlg.exec() != QDialog::Accepted) return;

    if (corpDlg.resetRequested() || corpDlg.selectedId().isEmpty()) {
        applyTenantContext(QString(), u"Semua Perusahaan"_s, QString(), u"Semua Cabang"_s);
        return;
    }

    const QString targetCorpId = corpDlg.selectedId();
    const QString targetCorpName = corpDlg.selectedTitle();
    const auto branches = orgRepo.listBranches(targetCorpId);

    QVector<OptionPickerDialog::Item> branchItems;
    branchItems.push_back({QString(), u"Semua Cabang"_s, u"Tampilkan semua cabang pada perusahaan ini"_s});
    for (const auto& b : branches) {
        branchItems.push_back({b.id, b.name, b.isHeadOffice ? u"%1 · Pusat"_s.arg(b.code) : b.code});
    }

    OptionPickerDialog branchDlg(
        u"Pilih Cabang"_s,
        u"Perusahaan: %1  ·  Gunakan panah atas/bawah dan Enter."_s.arg(targetCorpName), branchItems,
        (activeCorpId_ == targetCorpId) ? activeBranchId_ : QString(), false, mode_, this);
    if (branchDlg.exec() != QDialog::Accepted) return;

    applyTenantContext(targetCorpId, targetCorpName, branchDlg.selectedId(), branchDlg.selectedTitle());
}

void SalaryWorkspacePage::applyTenantContext(const QString& corpId, const QString& corpName, const QString& branchId,
                                            const QString& branchName) {
    activeCorpId_ = corpId;
    activeCorpName_ = corpName.isEmpty() ? u"Semua Perusahaan"_s : corpName;
    activeBranchId_ = corpId.isEmpty() ? QString() : branchId;
    activeBranchName_ = (corpId.isEmpty() || branchId.isEmpty()) ? u"Semua Cabang"_s : branchName;

    if (tenantCorpLbl_) tenantCorpLbl_->setText(activeCorpName_);
    if (tenantBranchLbl_) tenantBranchLbl_->setText(activeBranchName_);

    if (!tabWidget_) return;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        QWidget* w = tabWidget_->widget(i);
        if (!w) continue;

        const QString oldKey = w->property("tabKey").toString();
        if (oldKey.startsWith(u"module:"_s)) {
            const int modIdx = oldKey.section(':', 1, 1).toInt();
            w->setProperty("tabKey", u"module:%1:%2:%3"_s.arg(modIdx).arg(activeCorpId_, activeBranchId_));
        }

        if (auto* batchPanel = qobject_cast<SalaryBatchListPanel*>(w)) {
            batchPanel->setTenantContext(activeCorpId_, activeBranchId_, activeCorpName_, activeBranchName_);
        } else if (auto* accPage = qobject_cast<auth::AccountListPage*>(w)) {
            accPage->setTenantContext(activeCorpId_, activeBranchId_);
        } else if (auto* rolePage = qobject_cast<auth::RoleListPage*>(w)) {
            rolePage->setTenantContext(activeCorpId_, activeBranchId_);
        } else if (auto* sessPage = qobject_cast<auth::SessionListPage*>(w)) {
            sessPage->setTenantContext(activeCorpId_, activeBranchId_);
        } else if (auto* masterPanel = qobject_cast<master::MasterPanel*>(w)) {
            masterPanel->setTenantContext(activeCorpId_, activeBranchId_);
        } else if (auto* smtpPanel = qobject_cast<SmtpConfigPanel*>(w)) {
            smtpPanel->setTenantContext(activeCorpId_, activeBranchId_);
        }
    }
}

static bool canAccessSidebarModule(int moduleIdx) {
    using modules::auth::AuthService;
    switch (moduleIdx) {
    case 0:
        return AuthService::hasAnyPermission({u"salary.view"_s, u"salary.import"_s, u"salary.delete"_s,
                                              u"salary.delete_all"_s, u"salary.pdf.download"_s, u"salary.pdf.preview"_s,
                                              u"salary.email.send"_s});
    case 1:
        return AuthService::hasAnyPermission({u"master.account.manage"_s, u"auth.account.view"_s,
                                              u"auth.account.create"_s, u"auth.account.edit"_s,
                                              u"auth.account.delete"_s});
    case 2:
        return AuthService::hasAnyPermission(
            {u"master.account.manage"_s, u"auth.role.view"_s, u"auth.role.manage"_s, u"auth.permission.manage"_s});
    case 3:
        return AuthService::hasAnyPermission(
            {u"master.account.manage"_s, u"auth.session.view"_s, u"auth.session.revoke"_s});
    case 4:
        return AuthService::hasAnyPermission({u"master.org.manage"_s, u"master.corp.manage"_s,
                                              u"master.branch.manage"_s, u"master.dept.manage"_s,
                                              u"master.division.manage"_s, u"master.job.manage"_s,
                                              u"master.component.manage"_s, u"master.tax.manage"_s,
                                              u"master.csv_mapping.manage"_s});
    case 5:
        return AuthService::hasAnyPermission({u"config.smtp.manage"_s, u"smtp.test.send"_s});
    default:
        return false;
    }
}

void SalaryWorkspacePage::updateSidebarPermissions() {
    QSet<int> visibleGroups;
    for (auto* btn : navButtons_) {
        const int moduleIdx = btn->property("moduleIdx").toInt();
        const bool allowed = canAccessSidebarModule(moduleIdx);
        btn->setVisible(allowed);
        if (allowed) {
            visibleGroups.insert(btn->property("groupIdx").toInt());
        }
    }
    if (sidebar_) {
        for (auto* lbl : sidebar_->findChildren<QLabel*>(u"SectionTitle"_s)) {
            const int g = lbl->property("groupIdx").toInt();
            lbl->setVisible(visibleGroups.contains(g));
        }
    }
}

bool SalaryWorkspacePage::focusExistingTab(const QString& tabKey) {
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (tabWidget_->widget(i)->property("tabKey").toString() == tabKey) {
            tabWidget_->setCurrentIndex(i);
            return true;
        }
    }
    return false;
}

void SalaryWorkspacePage::attachTabCloseButton(int tabIndex) {
    auto* closeBtn = new QPushButton(u"✕"_s, tabWidget_->tabBar());
    closeBtn->setFixedSize(18, 18);
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setStyleSheet(
        u"QPushButton { border: none; border-radius: 4px; background: transparent; font-size: 11px; padding: 0px; margin: 0px; } "
        u"QPushButton:hover { background-color: rgba(128, 128, 128, 0.18); }"_s);
    QWidget* w = tabWidget_->widget(tabIndex);
    connect(closeBtn, &QPushButton::clicked, this, [this, w]() {
        const int idx = tabWidget_->indexOf(w);
        if (idx >= 0) closeTabAt(idx);
    });
    tabWidget_->tabBar()->setTabButton(tabIndex, QTabBar::RightSide, closeBtn);
}

void SalaryWorkspacePage::closeTabAt(int index) {
    if (index < 0 || index >= tabWidget_->count()) return;
    QWidget* w = tabWidget_->widget(index);
    tabWidget_->removeTab(index);
    if (w) w->deleteLater();
}

void SalaryWorkspacePage::handleCloseActiveTab() {
    if (tabWidget_->currentIndex() >= 0) {
        closeTabAt(tabWidget_->currentIndex());
    }
}

void SalaryWorkspacePage::showTabContextMenu(const QPoint& pos) {
    const int tabIdx = tabWidget_->tabBar()->tabAt(pos);
    if (tabIdx < 0) return;

    QMenu menu(this);
    auto* closeAct = menu.addAction(u"Tutup Tab Ini"_s);
    auto* closeOthersAct = menu.addAction(u"Tutup Tab Lainnya"_s);
    auto* closeAllAct = menu.addAction(u"Tutup Semua Tab"_s);

    QAction* chosen = menu.exec(tabWidget_->tabBar()->mapToGlobal(pos));
    if (chosen == closeAct) {
        closeTabAt(tabIdx);
    } else if (chosen == closeOthersAct) {
        QWidget* keep = tabWidget_->widget(tabIdx);
        for (int i = tabWidget_->count() - 1; i >= 0; --i) {
            if (tabWidget_->widget(i) != keep) closeTabAt(i);
        }
    } else if (chosen == closeAllAct) {
        while (tabWidget_->count() > 0) closeTabAt(0);
    }
}

QWidget* SalaryWorkspacePage::createModuleWidget(int moduleIdx) {
    auto bindFormSignals = [this](auto* page) {
        connect(page, &std::remove_pointer_t<decltype(page)>::openFormTabRequested, this,
                &SalaryWorkspacePage::openFormTab);
        connect(page, &std::remove_pointer_t<decltype(page)>::closeFormTabRequested, this,
                &SalaryWorkspacePage::closeTabByKey);
    };

    switch (moduleIdx) {
    case 0: {
        auto* p = new SalaryBatchListPanel(activeCorpId_, activeBranchId_, activeCorpName_, activeBranchName_,
                                           session_.accountId, mode_, tabWidget_);
        connect(p, &SalaryBatchListPanel::openBatchRequested, this,
                [this](const QString& batchId, const QString& label) { openBatchDetailTab(batchId, label); });
        connect(p, &SalaryBatchListPanel::openBlankSlipPreviewRequested, this,
                &SalaryWorkspacePage::openBlankSlipPreviewTab);
        bindFormSignals(p);
        return p;
    }
    case 1: {
        auto* p = new auth::AccountListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 2: {
        auto* p = new auth::RoleListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 3: {
        auto* p = new auth::SessionListPage(activeCorpId_, activeBranchId_, tabWidget_);
        connect(p, &auth::SessionListPage::openFormTabRequested, this, &SalaryWorkspacePage::openFormTab);
        return p;
    }
    case 4: {
        auto* p = new master::MasterPanel(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 5: {
        auto* p = new SmtpConfigPanel(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    default:
        return new QWidget(tabWidget_);
    }
}

void SalaryWorkspacePage::openMyProfileTab() {
    const QString tabKey = u"profile:self"_s;
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (tabWidget_->widget(i)->property("tabKey").toString() == tabKey) {
            tabWidget_->setCurrentIndex(i);
            return;
        }
    }

    auto* host = new QWidget(tabWidget_);
    host->setProperty("tabKey", tabKey);
    auto f = ui_utils::createFormTabScaffold(host, u"Profil Saya"_s,
                                             u"Ubah nama, username, dan password akun Anda"_s, u"SIMPAN PROFIL"_s);

    auto* codeE = new QLineEdit(session_.employeeCode, f.body);
    codeE->setReadOnly(true);
    auto* nameE = new QLineEdit(session_.fullName, f.body);
    nameE->setPlaceholderText(u"Nama lengkap"_s);
    auto* userE = new QLineEdit(session_.username, f.body);
    userE->setPlaceholderText(u"Username"_s);
    auto* oldPassE = new QLineEdit(f.body);
    oldPassE->setPlaceholderText(u"Password saat ini"_s);
    attachPasswordToggle(oldPassE);
    auto* newPassE = new QLineEdit(f.body);
    newPassE->setPlaceholderText(u"Password baru"_s);
    attachPasswordToggle(newPassE);
    auto* confirmPassE = new QLineEdit(f.body);
    confirmPassE->setPlaceholderText(u"Konfirmasi password baru"_s);
    attachPasswordToggle(confirmPassE);

    f.grid->addWidget(ui_utils::makeFieldBlock(u"Kode Karyawan"_s, codeE, f.body), 0, 0);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Nama Lengkap"_s, nameE, f.body, true), 0, 1);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Username"_s, userE, f.body, true), 1, 0);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Password Lama"_s, oldPassE, f.body), 1, 1);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Password Baru"_s, newPassE, f.body), 2, 0);
    f.grid->addWidget(ui_utils::makeFieldBlock(u"Konfirmasi Password Baru"_s, confirmPassE, f.body), 2, 1);

    connect(f.submitButton, &QPushButton::clicked, host,
            [this, host, nameE, userE, oldPassE, newPassE, confirmPassE]() {
                const QString newName = nameE->text().trimmed();
                const QString newUser = userE->text().trimmed();
                const QString oldPass = oldPassE->text();
                const QString newPass = newPassE->text();
                const QString confirmPass = confirmPassE->text();

                if (newName.isEmpty() || newUser.isEmpty()) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Nama lengkap dan username wajib diisi."_s,
                                                 mode_, host);
                    return;
                }
                if (!newPass.isEmpty() && newPass != confirmPass) {
                    FramelessModalDialog::notice(u"Validasi"_s, u"Konfirmasi password baru tidak sama."_s,
                                                 mode_, host);
                    return;
                }

                const QString accountId = session_.accountId;
                core::AsyncTaskRunner::run(
                    host,
                    [accountId, newName, newUser, oldPass, newPass]() {
                        return modules::auth::AuthRepository().updateSelfProfile(accountId, newName, newUser,
                                                                                 oldPass, newPass);
                    },
                    [this, host, newName, newUser, oldPassE, newPassE, confirmPassE](const database::DbResult& res) {
                        if (!res.ok) {
                            FramelessModalDialog::notice(u"Gagal Menyimpan"_s, res.error, mode_, host);
                            return;
                        }
                        session_.fullName = newName;
                        session_.username = newUser;
                        userNameLbl_->setText(newName);
                        userRoleLbl_->setText(u"%1 · %2"_s.arg(session_.employeeCode, newUser));
                        const QStringList parts = newName.split(' ', Qt::SkipEmptyParts);
                        QString initials;
                        for (int i = 0; i < parts.size() && i < 2; ++i) initials.append(parts[i].left(1).toUpper());
                        if (initials.isEmpty()) initials = u"MS"_s;
                        avatarBtn_->setText(initials);
                        oldPassE->clear();
                        newPassE->clear();
                        confirmPassE->clear();
                        FramelessModalDialog::notice(u"Profil Diperbarui"_s,
                                                     u"Profil akun Anda berhasil disimpan."_s, mode_, host);
                    });
            });

    const int idx = tabWidget_->addTab(host, u"Profil Saya"_s);
    attachTabCloseButton(idx);
    tabWidget_->setCurrentIndex(idx);
}

void SalaryWorkspacePage::openOrFocusModuleTab(int moduleIdx, const QString& title) {
    if (!canAccessSidebarModule(moduleIdx)) {
        FramelessModalDialog::notice(u"Akses Ditolak"_s, u"Anda tidak memiliki izin untuk membuka modul ini."_s,
                                     mode_, this);
        return;
    }
    const QString key = u"module:%1:%2:%3"_s.arg(moduleIdx).arg(activeCorpId_, activeBranchId_);
    if (focusExistingTab(key)) return;

    QWidget* page = createModuleWidget(moduleIdx);
    page->setProperty("tabKey", key);
    QString tabTitle = title;
    tabTitle.replace(u"&"_s, u"&&"_s);
    const int idx = tabWidget_->addTab(page, tabTitle);
    attachTabCloseButton(idx);
    tabWidget_->setCurrentIndex(idx);
}

void SalaryWorkspacePage::openBatchDetailTab(const QString& batchId, const QString& batchTitle) {
    const QString key = u"salary:batch:%1"_s.arg(batchId);
    if (focusExistingTab(key)) return;

    auto* tab = new SalaryBatchDetailTab(batchId, activeCorpName_, activeBranchName_, mode_, tabWidget_);
    connect(tab, &SalaryBatchDetailTab::openSlipDetailRequested, this, &SalaryWorkspacePage::openSlipDetailTab);
    connect(tab, &SalaryBatchDetailTab::openBlankSlipPreviewRequested, this,
            &SalaryWorkspacePage::openBlankSlipPreviewTab);
    tab->setProperty("tabKey", key);
    const int idx = tabWidget_->addTab(tab, u"Slip: %1"_s.arg(batchTitle));
    attachTabCloseButton(idx);
    tabWidget_->setCurrentIndex(idx);
}

void SalaryWorkspacePage::openSlipDetailTab(const QString& itemId, const QString& slipTitle) {
    const QString key = u"salary:slip:%1"_s.arg(itemId);
    if (focusExistingTab(key)) return;

    auto* tab = new SalarySlipDetailTab(itemId, activeCorpName_, activeBranchName_, mode_, tabWidget_);
    connect(tab, &SalarySlipDetailTab::itemUpdated, this, [this](const QString& updatedBatchId) {
        for (int i = 0; i < tabWidget_->count(); ++i) {
            if (auto* batchTab = qobject_cast<SalaryBatchDetailTab*>(tabWidget_->widget(i))) {
                if (batchTab->batchId() == updatedBatchId) {
                    batchTab->refresh();
                }
            }
        }
    });
    tab->setProperty("tabKey", key);
    QString tabTitle = u"Detail: %1"_s.arg(slipTitle);
    if (tabTitle.size() > 28) tabTitle = tabTitle.left(25) + u"..."_s;
    tabTitle.replace(u"&"_s, u"&&"_s);
    const int idx = tabWidget_->addTab(tab, tabTitle);
    attachTabCloseButton(idx);
    tabWidget_->setCurrentIndex(idx);
}

void SalaryWorkspacePage::openBlankSlipPreviewTab() {
    const QString key = u"salary:slip:blank:%1:%2"_s.arg(activeCorpId_, activeBranchId_);
    if (focusExistingTab(key)) return;

    auto* tab =
        SalarySlipDetailTab::createBlankTemplatePreview(activeCorpName_, activeBranchName_, mode_, tabWidget_);
    tab->setProperty("tabKey", key);
    const int idx = tabWidget_->addTab(tab, u"Preview: Template Slip"_s);
    attachTabCloseButton(idx);
    tabWidget_->setCurrentIndex(idx);
}

void SalaryWorkspacePage::openFormTab(const QString& tabKey, const QString& title, QWidget* formWidget) {
    if (!formWidget) return;
    if (focusExistingTab(tabKey)) {
        formWidget->deleteLater();
        return;
    }
    formWidget->setParent(tabWidget_);
    formWidget->setProperty("tabKey", tabKey);
    QString tabTitle = title;
    tabTitle.replace(u"&"_s, u"&&"_s);
    const int idx = tabWidget_->addTab(formWidget, tabTitle);
    attachTabCloseButton(idx);
    tabWidget_->setCurrentIndex(idx);
}

void SalaryWorkspacePage::closeTabByKey(const QString& tabKey) {
    for (int i = 0; i < tabWidget_->count(); ++i) {
        if (tabWidget_->widget(i)->property("tabKey").toString() == tabKey) {
            closeTabAt(i);
            return;
        }
    }
}

} // namespace salaryreport::views
