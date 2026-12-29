#include "views/pages/workspace/SalaryWorkspacePage.h"

#include "database/DatabaseManager.h"
#include "modules/auth/AuthService.h"
#include "modules/organization/OrganizationRepository.h"
#include "views/components/auth/AccountPages.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/components/master/PayrollConfigPages.h"
#include "views/components/organization/OrganizationPages.h"
#include "views/components/salary/SalaryBatchListPanel.h"
#include "views/components/salary/detail/SalaryBatchDetailTab.h"
#include "views/components/salary/detail/SalarySlipDetailTab.h"
#include "views/components/settings/SmtpConfigPanel.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/pages/workspace/WorkspaceTabWidgets.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStyle>
#include <QTabBar>
#include <QTimer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

SalaryWorkspacePage::SalaryWorkspacePage(ThemeMode mode, QWidget* parent) : QWidget(parent), mode_(mode) {
    setObjectName(u"WorkspacePage"_s);
    setupUi();

    auto* timer = new QTimer(this);
    auto updateClock = [this]() {
        const auto now = QDateTime::currentDateTime();
        clockTimeLbl_->setText(now.toString(u"HH:mm:ss"_s));
        clockDateLbl_->setText(now.toString(u"dd MMM yyyy"_s));
    };
    connect(timer, &QTimer::timeout, this, updateClock);
    timer->start(1000);
    updateClock();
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
    headerBar_->setFixedHeight(56);

    auto* hl = new QHBoxLayout(headerBar_);
    hl->setContentsMargins(14, 0, 16, 0);
    hl->setSpacing(10);

    auto* toggleBtn = new ModernIconButton(IconKind::Sidebar, QString(), u"Sidebar"_s, headerBar_);
    toggleBtn->setObjectName(u"WsSidebarBtn"_s);
    toggleBtn->applyTheme(mode_);
    connect(toggleBtn, &QPushButton::clicked, this, [this]() {
        sidebarCollapsed_ = !sidebarCollapsed_;
        sidebar_->setFixedWidth(sidebarCollapsed_ ? 0 : 246);
        sidebar_->setVisible(!sidebarCollapsed_);
    });

    auto* brandBox = new QWidget(headerBar_);
    auto* brandCol = new QVBoxLayout(brandBox);
    brandCol->setContentsMargins(0, 0, 0, 0);
    brandCol->setSpacing(0);
    auto* brandLbl = new QLabel(QStringLiteral(SALARYREPORT_BRAND_UPPER), brandBox);
    brandLbl->setStyleSheet(u"font-size: 15px; font-weight: 800; letter-spacing: 1.2px;"_s);
    auto* brandSub = new QLabel(u"Payroll & Slip Terminal"_s, brandBox);
    brandSub->setObjectName(u"MutedLbl"_s);
    brandSub->setStyleSheet(u"font-size: 10px; font-weight: 600;"_s);
    brandCol->addWidget(brandLbl);
    brandCol->addWidget(brandSub);

    corpCombo_ = new QComboBox(headerBar_);
    corpCombo_->setMinimumWidth(150);
    corpCombo_->setFixedHeight(30);
    branchCombo_ = new QComboBox(headerBar_);
    branchCombo_->setMinimumWidth(135);
    branchCombo_->setFixedHeight(30);

    connect(corpCombo_, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx < 0) return;
        activeCorpId_ = corpCombo_->currentData().toString();
        activeCorpName_ = corpCombo_->currentText();
        modules::organization::OrganizationRepository orgRepo;
        branchCombo_->blockSignals(true);
        branchCombo_->clear();
        for (const auto& b : orgRepo.listBranches(activeCorpId_)) {
            branchCombo_->addItem(b.name, b.id);
        }
        branchCombo_->blockSignals(false);
        if (branchCombo_->count() > 0) {
            activeBranchId_ = branchCombo_->currentData().toString();
            activeBranchName_ = branchCombo_->currentText();
        }
    });

    connect(branchCombo_, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx < 0) return;
        activeBranchId_ = branchCombo_->currentData().toString();
        activeBranchName_ = branchCombo_->currentText();
    });

    auto* clockBox = new QWidget(headerBar_);
    auto* clockCol = new QVBoxLayout(clockBox);
    clockCol->setContentsMargins(0, 0, 0, 0);
    clockCol->setSpacing(0);
    clockTimeLbl_ = new QLabel(u"00:00:00"_s, clockBox);
    clockTimeLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    clockTimeLbl_->setStyleSheet(u"font-size: 13.5px; font-weight: 700;"_s);
    clockDateLbl_ = new QLabel(u"-"_s, clockBox);
    clockDateLbl_->setObjectName(u"MutedLbl"_s);
    clockDateLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    clockDateLbl_->setStyleSheet(u"font-size: 10.5px; font-weight: 600;"_s);
    clockCol->addStretch(1);
    clockCol->addWidget(clockTimeLbl_);
    clockCol->addWidget(clockDateLbl_);
    clockCol->addStretch(1);

    auto* themeBtn = new ModernIconButton(mode_ == ThemeMode::Dark ? IconKind::Sun : IconKind::Moon, u"F7"_s,
                                          u"Tema [F7]"_s, headerBar_);
    themeBtn->setObjectName(u"WsThemeBtn"_s);
    themeBtn->applyTheme(mode_);
    connect(themeBtn, &QPushButton::clicked, this, &SalaryWorkspacePage::themeToggleRequested);

    auto* userBox = new QWidget(headerBar_);
    auto* userCol = new QVBoxLayout(userBox);
    userCol->setContentsMargins(0, 0, 0, 0);
    userCol->setSpacing(0);
    userNameLbl_ = new QLabel(u"-"_s, userBox);
    userNameLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    userNameLbl_->setStyleSheet(u"font-size: 12px; font-weight: 700;"_s);
    userRoleLbl_ = new QLabel(u"-"_s, userBox);
    userRoleLbl_->setObjectName(u"MutedLbl"_s);
    userRoleLbl_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    userRoleLbl_->setStyleSheet(u"font-size: 10px;"_s);
    userCol->addStretch(1);
    userCol->addWidget(userNameLbl_);
    userCol->addWidget(userRoleLbl_);
    userCol->addStretch(1);

    avatarBtn_ = new QPushButton(u"SR"_s, headerBar_);
    avatarBtn_->setFixedSize(36, 36);
    avatarBtn_->setFocusPolicy(Qt::NoFocus);
    avatarBtn_->setCursor(Qt::PointingHandCursor);
    avatarBtn_->setToolTip(u"Akun & Keluar"_s);
    const auto c = SalaryTheme::colors(mode_);
    avatarBtn_->setStyleSheet(
        u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-radius: 18px; "
        "font-size: 12px; font-weight: 800; padding: 0px; }"
        "QPushButton:hover { background-color: %2; }"_s.arg(c.accent.name(), c.accentHover.name()));

    connect(avatarBtn_, &QPushButton::clicked, this, [this]() {
        QMenu menu(avatarBtn_);
        const QColor fg = QGuiApplication::palette().color(QPalette::Text);
        auto* profileInfo = menu.addAction(u"%1 (%2)"_s.arg(session_.fullName, session_.employeeCode));
        profileInfo->setEnabled(false);
        menu.addSeparator();
        auto* sessionsAct = menu.addAction(ui_utils::makeMenuIcon(ui_utils::MenuIconKind::Clock, fg), u"Sesi Login"_s);
        auto* logoutAct = menu.addAction(makeVectorIcon(IconKind::Logout, QColor(u"#EF4444"_s), 16), u"Keluar"_s);
        connect(sessionsAct, &QAction::triggered, this, [this]() { openOrFocusModuleTab(11, u"Sesi Login"_s); });
        connect(logoutAct, &QAction::triggered, this, [this]() {
            if (FramelessModalDialog::confirm(u"Keluar"_s, u"Keluar dari sesi saat ini?"_s, mode_, this, true)) {
                emit logoutRequested();
            }
        });
        menu.exec(avatarBtn_->mapToGlobal(QPoint(0, avatarBtn_->height() + 4)));
    });

    hl->addWidget(toggleBtn);
    hl->addWidget(brandBox);
    hl->addSpacing(8);
    hl->addWidget(corpCombo_);
    hl->addWidget(branchCombo_);
    hl->addStretch(1);
    hl->addWidget(clockBox);
    hl->addSpacing(6);
    hl->addWidget(themeBtn);
    hl->addSpacing(6);
    hl->addWidget(userBox);
    hl->addWidget(avatarBtn_);
}

void SalaryWorkspacePage::setupSidebar() {
    sidebar_ = new QWidget(bodySplitter_);
    sidebar_->setObjectName(u"WorkspaceSidebar"_s);
    sidebar_->setAttribute(Qt::WA_StyledBackground, true);
    sidebar_->setFixedWidth(246);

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
    vl->setContentsMargins(10, 12, 10, 12);
    vl->setSpacing(3);

    auto addGroup = [&](const QString& text) {
        auto* lbl = new QLabel(text, inner);
        lbl->setObjectName(u"SectionTitle"_s);
        vl->addWidget(lbl);
    };

    auto addNav = [&](int idx, const QString& title, const QString& desc, ui_utils::MenuIconKind iconKind,
                      const QString& perm) {
        auto* btn = new QPushButton(inner);
        btn->setObjectName(u"SidebarNavBtn"_s);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setMinimumHeight(48);
        btn->setProperty("moduleIdx", idx);
        btn->setProperty("reqPerm", perm);
        btn->setProperty("navTitle", title);

        auto* row = new QHBoxLayout(btn);
        row->setContentsMargins(10, 5, 10, 5);
        row->setSpacing(10);

        auto* iconLbl = new QLabel(btn);
        iconLbl->setObjectName(u"SidebarItemIcon"_s);
        iconLbl->setProperty("iconKind", static_cast<int>(iconKind));
        iconLbl->setFixedSize(18, 18);
        iconLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        const auto c = SalaryTheme::colors(mode_);
        iconLbl->setPixmap(ui_utils::makeMenuIcon(iconKind, c.textPrimary).pixmap(16, 16));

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

    addGroup(u"MASTER ORGANISASI"_s);
    addNav(1, u"Perusahaan"_s, u"Data entitas corporations"_s, MK::Building, u"master.org.manage"_s);
    addNav(2, u"Cabang"_s, u"Kantor cabang perusahaan"_s, MK::Branch, u"master.org.manage"_s);
    addNav(3, u"Departemen"_s, u"Master departemen karyawan"_s, MK::OrgTree, u"master.org.manage"_s);
    addNav(4, u"Divisi"_s, u"Master divisi per departemen"_s, MK::OrgTree, u"master.org.manage"_s);
    addNav(5, u"Jabatan"_s, u"Master job title & level"_s, MK::OrgTree, u"master.org.manage"_s);

    addGroup(u"PAJAK & PENGATURAN"_s);
    addNav(6, u"Komponen Gaji"_s, u"Pendapatan & potongan gaji"_s, MK::Add, u"master.org.manage"_s);
    addNav(7, u"Pengaturan Pajak"_s, u"Tarif PPh 21, PPN & BPJS"_s, MK::Tax, u"master.org.manage"_s);
    addNav(8, u"Kolom Excel / CSV"_s, u"Mapping header file payroll"_s, MK::TableMap, u"master.org.manage"_s);

    addGroup(u"AKUN & KEAMANAN"_s);
    addNav(9, u"Karyawan & Akun"_s, u"Email slip, tgl lahir & role"_s, MK::Users, u"master.account.manage"_s);
    addNav(10, u"Role & Permission"_s, u"Hak akses & daftar izin"_s, MK::Shield, u"master.account.manage"_s);
    addNav(11, u"Sesi Login"_s, u"Monitoring sesi aktif"_s, MK::Clock, u"master.account.manage"_s);

    addGroup(u"PENGATURAN EMAIL"_s);
    addNav(12, u"Konfigurasi SMTP"_s, u"Server pengirim slip PDF"_s, MK::Mail, u"config.smtp.manage"_s);

    vl->addStretch(1);
    scroll->setWidget(inner);
    outerSide->addWidget(scroll);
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
    connect(tabWidget_, &QTabWidget::currentChanged, this, [this](int idx) {
        tabWidget_->setEmptyState(idx < 0 || tabWidget_->count() == 0);
        int activeMod = -1;
        if (idx >= 0) {
            const QString k = tabWidget_->widget(idx)->property("tabKey").toString();
            if (k.startsWith(u"module:"_s)) {
                activeMod = k.section(':', 1, 1).toInt();
            }
        }
        for (auto* btn : navButtons_) {
            btn->setProperty("active", btn->property("moduleIdx").toInt() == activeMod);
            btn->style()->unpolish(btn);
            btn->style()->polish(btn);
        }
    });

    rLayout->addWidget(tabWidget_, 1);
}

void SalaryWorkspacePage::setupFooterBar() {
    footerBar_ = new QWidget(rightPane_);
    footerBar_->setObjectName(u"WorkspaceFooter"_s);
    footerBar_->setFixedHeight(32);

    auto* fl = new QHBoxLayout(footerBar_);
    fl->setContentsMargins(16, 0, 16, 0);
    auto* verLbl = new QLabel(QStringLiteral("SALARYREPORT v" SALARYREPORT_APP_VERSION), footerBar_);
    auto* hintLbl = new QLabel(u"2× Klik Baris: Buka Detail & Preview  ·  Ctrl+W: Tutup Tab"_s, footerBar_);
    hintLbl->setObjectName(u"MutedLbl"_s);
    footerStatusLbl_ = new QLabel(u"SQLCipher AES-256 Aktif"_s, footerBar_);
    footerStatusLbl_->setObjectName(u"MutedLbl"_s);

    fl->addWidget(verLbl);
    fl->addStretch(1);
    fl->addWidget(hintLbl);
    fl->addStretch(1);
    fl->addWidget(footerStatusLbl_);

    qobject_cast<QVBoxLayout*>(rightPane_->layout())->addWidget(footerBar_);
}

void SalaryWorkspacePage::setThemeMode(ThemeMode mode) {
    mode_ = mode;
    if (tabWidget_) tabWidget_->setThemeMode(mode_);
    if (auto* sb = findChild<ModernIconButton*>(u"WsSidebarBtn"_s)) sb->applyTheme(mode_);
    if (auto* tb = findChild<ModernIconButton*>(u"WsThemeBtn"_s)) {
        tb->setIconKind(mode_ == ThemeMode::Dark ? IconKind::Sun : IconKind::Moon);
        tb->applyTheme(mode_);
    }
    if (auto* lb = findChild<ModernIconButton*>(u"WsLogoutBtn"_s)) lb->applyTheme(mode_);
    const auto c = SalaryTheme::colors(mode_);
    for (auto* btn : navButtons_) {
        if (auto* iconLbl = btn->findChild<QLabel*>(u"SidebarItemIcon"_s)) {
            const auto kind = static_cast<ui_utils::MenuIconKind>(iconLbl->property("iconKind").toInt());
            iconLbl->setPixmap(ui_utils::makeMenuIcon(kind, c.textPrimary).pixmap(16, 16));
        }
    }
    if (avatarBtn_) {
        avatarBtn_->setStyleSheet(
            u"QPushButton { background-color: %1; color: #FFFFFF; border: none; border-radius: 18px; "
            "font-size: 12px; font-weight: 800; padding: 0px; }"
            "QPushButton:hover { background-color: %2; }"_s.arg(c.accent.name(), c.accentHover.name()));
    }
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
    activeCorpId_ = session.corporationId;
    activeBranchId_ = session.branchId;
    activeCorpName_ = session.corpName;
    activeBranchName_ = session.branchName;

    userNameLbl_->setText(session.fullName);
    userRoleLbl_->setText(u"%1 · %2"_s.arg(session.employeeCode, session.username));
    const QStringList parts = session.fullName.trimmed().split(' ', Qt::SkipEmptyParts);
    QString initials;
    for (int i = 0; i < parts.size() && i < 2; ++i) {
        initials.append(parts[i].left(1).toUpper());
    }
    if (initials.isEmpty()) initials = u"SR"_s;
    avatarBtn_->setText(initials);
    loadCorpBranchSelectors();
    updateSidebarPermissions();
    if (tabWidget_->count() == 0) {
        openOrFocusModuleTab(0, u"Data Gaji"_s);
    }
}

void SalaryWorkspacePage::loadCorpBranchSelectors() {
    modules::organization::OrganizationRepository orgRepo;
    corpCombo_->blockSignals(true);
    corpCombo_->clear();
    int corpIdx = 0;
    const auto corps = orgRepo.listCorporations();
    for (int i = 0; i < corps.size(); ++i) {
        corpCombo_->addItem(corps[i].name, corps[i].id);
        if (corps[i].id == activeCorpId_) corpIdx = i;
    }
    corpCombo_->setCurrentIndex(corpIdx);
    corpCombo_->blockSignals(false);
    if (corpCombo_->count() > 0) {
        activeCorpId_ = corpCombo_->currentData().toString();
        activeCorpName_ = corpCombo_->currentText();
    }

    branchCombo_->blockSignals(true);
    branchCombo_->clear();
    int brIdx = 0;
    const auto branches = orgRepo.listBranches(activeCorpId_);
    for (int i = 0; i < branches.size(); ++i) {
        branchCombo_->addItem(branches[i].name, branches[i].id);
        if (branches[i].id == activeBranchId_) brIdx = i;
    }
    branchCombo_->setCurrentIndex(brIdx);
    branchCombo_->blockSignals(false);
    if (branchCombo_->count() > 0) {
        activeBranchId_ = branchCombo_->currentData().toString();
        activeBranchName_ = branchCombo_->currentText();
    }
}

void SalaryWorkspacePage::updateSidebarPermissions() {
    for (auto* btn : navButtons_) {
        const QString req = btn->property("reqPerm").toString();
        const bool allowed = req.isEmpty() || session_.permissions.isEmpty() || session_.permissions.contains(req);
        btn->setVisible(allowed);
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
    closeBtn->setStyleSheet(u"QPushButton { border: none; background: transparent; font-size: 11px; padding: 0; }"_s);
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
        return p;
    }
    case 1: {
        auto* p = new organization::CorporationListPage(mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 2: {
        auto* p = new organization::BranchListPage(activeCorpId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 3: {
        auto* p = new organization::DepartmentListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 4: {
        auto* p = new organization::DivisionListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 5: {
        auto* p = new organization::JobTitleListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 6: {
        auto* p = new master::SalaryComponentListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 7: {
        auto* p = new master::TaxConfigListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 8: {
        auto* p = new master::CsvMappingListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 9: {
        auto* p = new auth::AccountListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 10: {
        auto* p = new auth::RoleListPage(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    case 11: {
        auto* p = new auth::SessionListPage(activeCorpId_, activeBranchId_, tabWidget_);
        connect(p, &auth::SessionListPage::openFormTabRequested, this, &SalaryWorkspacePage::openFormTab);
        return p;
    }
    case 12: {
        auto* p = new SmtpConfigPanel(activeCorpId_, activeBranchId_, mode_, tabWidget_);
        bindFormSignals(p);
        return p;
    }
    default:
        return new QWidget(tabWidget_);
    }
}

void SalaryWorkspacePage::openOrFocusModuleTab(int moduleIdx, const QString& title) {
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
