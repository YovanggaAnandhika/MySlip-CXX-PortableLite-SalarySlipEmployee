#include "views/pages/workspace/WorkspaceTabWidgets.h"

#include <QCursor>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QStyleOptionTab>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

WorkspaceTabBar::WorkspaceTabBar(QWidget* parent) : QTabBar(parent) {
    setMouseTracking(true);
}

void WorkspaceTabBar::setThemeColors(const ThemeColors& colors) {
    colors_ = colors;
    update();
}

void WorkspaceTabBar::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), colors_.bgSecondary);
    painter.setPen(colors_.border);
    painter.drawLine(rect().bottomLeft(), rect().bottomRight());

    for (int i = 0; i < count(); ++i) {
        if (i != currentIndex()) paintTab(painter, i);
    }
    if (currentIndex() >= 0) paintTab(painter, currentIndex());
}

void WorkspaceTabBar::paintTab(QPainter& painter, int index) {
    const QRect tabRect = this->tabRect(index);
    if (!tabRect.isValid()) return;

    const bool selected = (index == currentIndex());
    const bool hovered = underMouse() && tabRect.contains(mapFromGlobal(QCursor::pos()));

    QColor bg = colors_.bgSecondary;
    if (selected) bg = colors_.surface;
    else if (hovered) bg = colors_.surfaceHover;
    painter.fillRect(tabRect, bg);

    painter.setPen(colors_.border);
    painter.drawLine(tabRect.topRight(), tabRect.bottomRight());

    QRect labelRect = tabRect.adjusted(14, 0, -10, 0);
    if (QWidget* rb = tabButton(index, QTabBar::RightSide); rb && !rb->isHidden()) {
        labelRect.setRight(qMin(labelRect.right(), rb->geometry().left() - 6));
    }

    QStyleOptionTab option;
    initStyleOption(&option, index);
    const QColor fg = selected ? colors_.textPrimary : colors_.textSecondary;
    QFont tabFont = font();
    tabFont.setWeight(selected ? QFont::Bold : QFont::DemiBold);
    painter.setFont(tabFont);
    painter.setPen(fg);
    const QString text = tabText(index).replace(u"&&"_s, u"&"_s);
    const QString drawn = (painter.fontMetrics().horizontalAdvance(text) <= labelRect.width())
                              ? text
                              : painter.fontMetrics().elidedText(text, Qt::ElideRight, labelRect.width());
    painter.drawText(labelRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, drawn);

    if (selected) {
        painter.fillRect(QRect(tabRect.left(), tabRect.top(), tabRect.width(), 2), colors_.accent);
    }
}

WorkspaceEmptyState::WorkspaceEmptyState(const std::function<void(int, const QString&)>& openFn, QWidget* parent)
    : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setAlignment(Qt::AlignCenter);
    layout->setSpacing(10);

    auto* title = new QLabel(u"Selamat Datang di SALARYREPORT"_s, this);
    title->setStyleSheet(u"font-size: 20px; font-weight: 800;"_s);
    title->setAlignment(Qt::AlignCenter);

    auto* sub = new QLabel(u"Pilih modul di sidebar kiri atau buka cepat dari pintasan di bawah:"_s, this);
    sub->setObjectName(u"MutedLbl"_s);
    sub->setAlignment(Qt::AlignCenter);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(10);
    auto* btnSalary = new QPushButton(u"Data Gaji"_s, this);
    btnSalary->setObjectName(u"PrimaryBtn"_s);
    auto* btnAccounts = new QPushButton(u"Karyawan && Akun"_s, this);
    auto* btnMaster = new QPushButton(u"Master Data"_s, this);
    auto* btnSmtp = new QPushButton(u"Konfigurasi SMTP"_s, this);

    connect(btnSalary, &QPushButton::clicked, this, [openFn]() { openFn(0, u"Data Gaji"_s); });
    connect(btnAccounts, &QPushButton::clicked, this, [openFn]() { openFn(1, u"Karyawan && Akun"_s); });
    connect(btnMaster, &QPushButton::clicked, this, [openFn]() { openFn(4, u"Master"_s); });
    connect(btnSmtp, &QPushButton::clicked, this, [openFn]() { openFn(5, u"Konfigurasi SMTP"_s); });

    btnRow->addWidget(btnSalary);
    btnRow->addWidget(btnAccounts);
    btnRow->addWidget(btnMaster);
    btnRow->addWidget(btnSmtp);

    layout->addWidget(title);
    layout->addWidget(sub);
    layout->addLayout(btnRow);
}

WorkspaceTabWidget::WorkspaceTabWidget(QWidget* parent) : QTabWidget(parent) {
    setObjectName(u"WorkspaceTabs"_s);
    bar_ = new WorkspaceTabBar(this);
    setTabBar(bar_);
    setTabsClosable(false);
    setMovable(true);
    setDocumentMode(true);
    bar_->setElideMode(Qt::ElideNone);
    bar_->setExpanding(false);
    bar_->setUsesScrollButtons(true);
    bar_->installEventFilter(new TabWheelScrollFilter(bar_));
}

TabWheelScrollFilter::TabWheelScrollFilter(QTabBar* bar) : QObject(bar), bar_(bar) {}

bool TabWheelScrollFilter::eventFilter(QObject*, QEvent* event) {
    if (event->type() == QEvent::Wheel && bar_) {
        auto* we = static_cast<QWheelEvent*>(event);
        const int dx = we->angleDelta().x();
        const int dy = we->angleDelta().y();
        const int delta = (qAbs(dx) > qAbs(dy)) ? dx : dy;
        if (delta != 0) {
            const auto btns = bar_->findChildren<QToolButton*>();
            if (btns.size() >= 2) {
                QToolButton* target = (delta > 0) ? btns[0] : btns[1];
                if (target && target->isEnabled()) {
                    target->click();
                }
            }
        }
        return true;
    }
    return false;
}

void WorkspaceTabWidget::setThemeMode(ThemeMode mode) {
    if (bar_) bar_->setThemeColors(SalaryTheme::colors(mode));
}

void WorkspaceTabWidget::setEmptyOverlay(QWidget* overlay) {
    emptyOverlay_ = overlay;
    if (emptyOverlay_) {
        emptyOverlay_->setGeometry(rect());
        emptyOverlay_->setVisible(isEmpty_);
    }
}

void WorkspaceTabWidget::setEmptyState(bool empty) {
    isEmpty_ = empty;
    if (emptyOverlay_) {
        emptyOverlay_->setVisible(empty);
        if (empty) emptyOverlay_->raise();
    }
}

void WorkspaceTabWidget::resizeEvent(QResizeEvent* event) {
    QTabWidget::resizeEvent(event);
    if (emptyOverlay_) {
        emptyOverlay_->setGeometry(rect());
    }
}

} // namespace salaryreport::views
