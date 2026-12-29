#include "views/pages/workspace/WorkspaceTabWidgets.h"

#include <QCursor>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyleOptionTab>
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

void WorkspaceTabBar::tabLayoutChange() {
    QTabBar::tabLayoutChange();
    const int targetW = qMax(1, sizeHint().width());
    if (width() != targetW) {
        setFixedWidth(targetW);
    }
}

QSize WorkspaceTabBar::tabSizeHint(int index) const {
    if (index < 0 || index >= count()) return QTabBar::tabSizeHint(index);
    QFont tabFont = font();
    tabFont.setPointSizeF(12.5);
    tabFont.setWeight(QFont::Bold);
    const QFontMetrics fm(tabFont);
    const QString text = tabText(index).replace(u"&&"_s, u"&"_s);
    const int textW = qMin(220, fm.horizontalAdvance(text));
    const bool hasClose = (tabButton(index, QTabBar::RightSide) != nullptr);
    const int rightSpace = hasClose ? (8 + 18 + 10) : 14;
    const int w = 14 + textW + rightSpace;
    return QSize(qMax(84, w), 37);
}

QSize WorkspaceTabBar::minimumTabSizeHint(int index) const {
    return tabSizeHint(index);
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
    if (!selected) {
        painter.drawLine(tabRect.bottomLeft(), tabRect.bottomRight());
    }

    QRect labelRect = tabRect.adjusted(14, 0, -10, 0);
    if (QWidget* rb = tabButton(index, QTabBar::RightSide); rb && !rb->isHidden()) {
        labelRect.setRight(qMin(labelRect.right(), rb->geometry().left() - 8));
    }

    const QColor fg = selected ? colors_.textPrimary : colors_.textSecondary;
    QFont tabFont = font();
    tabFont.setPointSizeF(12.5);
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

    auto* title = new QLabel(u"Selamat Datang di %1"_s.arg(QStringLiteral(SALARYREPORT_APP_NAME)), this);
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

WorkspaceTabWidget::WorkspaceTabWidget(QWidget* parent) : QWidget(parent) {
    setObjectName(u"WorkspaceTabs"_s);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    tabScroll_ = new QScrollArea(this);
    tabScroll_->setFrameShape(QFrame::NoFrame);
    tabScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tabScroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tabScroll_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    tabScroll_->setWidgetResizable(false);
    tabScroll_->setFixedHeight(37);
    tabScroll_->setStyleSheet(u"QScrollArea { background: transparent; border: none; }"_s);

    bar_ = new WorkspaceTabBar(tabScroll_);
    bar_->setObjectName(u"WorkspaceTabBar"_s);
    bar_->setDrawBase(false);
    bar_->setMovable(true);
    bar_->setExpanding(false);
    bar_->setElideMode(Qt::ElideNone);
    bar_->setUsesScrollButtons(false);
    bar_->setFixedHeight(37);
    bar_->setStyleSheet(
        u"QTabBar::tab { padding: 0px 10px 0px 14px; border: none; margin: 0px; }"_s);

    tabScroll_->setWidget(bar_);
    tabScroll_->viewport()->installEventFilter(new TabWheelScrollFilter(tabScroll_));
    bar_->installEventFilter(new TabWheelScrollFilter(tabScroll_));

    stack_ = new QStackedWidget(this);

    root->addWidget(tabScroll_);
    root->addWidget(stack_, 1);

    connect(bar_, &QTabBar::currentChanged, this, [this](int idx) {
        if (idx >= 0 && idx < stack_->count()) {
            stack_->setCurrentIndex(idx);
            const QRect tr = bar_->tabRect(idx);
            if (tr.isValid()) {
                tabScroll_->ensureVisible(tr.center().x(), tr.center().y(), 48, 0);
            }
        }
        emit currentChanged(idx);
    });

    connect(bar_, &QTabBar::tabMoved, this, [this](int from, int to) {
        if (from == to || from < 0 || to < 0 || from >= stack_->count() || to >= stack_->count()) return;
        const QSignalBlocker blocker(stack_);
        QWidget* w = stack_->widget(from);
        stack_->removeWidget(w);
        stack_->insertWidget(to, w);
        stack_->setCurrentIndex(bar_->currentIndex());
    });
}

int WorkspaceTabWidget::addTab(QWidget* page, const QString& label) {
    if (!page) return -1;
    const int idx = stack_->addWidget(page);
    {
        const QSignalBlocker blocker(bar_);
        bar_->insertTab(idx, label);
    }
    setEmptyState(false);
    syncTabBarWidth();
    return idx;
}

void WorkspaceTabWidget::removeTab(int index) {
    if (index < 0 || index >= stack_->count()) return;
    QWidget* w = stack_->widget(index);
    stack_->removeWidget(w);
    bar_->removeTab(index);
    syncTabBarWidth();
    setEmptyState(stack_->count() == 0);
    if (bar_->count() > 0 && bar_->currentIndex() >= 0) {
        stack_->setCurrentIndex(bar_->currentIndex());
    }
    emit currentChanged(bar_->currentIndex());
}

int WorkspaceTabWidget::count() const {
    return stack_->count();
}

int WorkspaceTabWidget::currentIndex() const {
    return bar_->currentIndex();
}

void WorkspaceTabWidget::setCurrentIndex(int index) {
    if (index < 0 || index >= stack_->count()) return;
    bar_->setCurrentIndex(index);
    stack_->setCurrentIndex(index);
    const QRect tr = bar_->tabRect(index);
    if (tr.isValid()) {
        tabScroll_->ensureVisible(tr.center().x(), tr.center().y(), 48, 0);
    }
}

QWidget* WorkspaceTabWidget::widget(int index) const {
    return stack_->widget(index);
}

int WorkspaceTabWidget::indexOf(QWidget* page) const {
    return stack_->indexOf(page);
}

void WorkspaceTabWidget::setThemeMode(ThemeMode mode) {
    colors_ = SalaryTheme::colors(mode);
    if (bar_) bar_->setThemeColors(colors_);
    if (tabScroll_) {
        tabScroll_->setStyleSheet(
            u"QScrollArea { background-color: %1; border: none; } "
            u"QScrollArea > QWidget#qt_scrollarea_viewport { background-color: %1; border: none; border-bottom: 1px solid %2; }"_s
                .arg(colors_.bgSecondary.name(), colors_.border.name()));
    }
}

void WorkspaceTabWidget::setEmptyOverlay(QWidget* overlay) {
    emptyOverlay_ = overlay;
    if (emptyOverlay_) {
        emptyOverlay_->setParent(this);
        emptyOverlay_->setGeometry(rect());
        setEmptyState(stack_->count() == 0);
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
    QWidget::resizeEvent(event);
    syncTabBarWidth();
    if (emptyOverlay_) {
        emptyOverlay_->setGeometry(rect());
        if (emptyOverlay_->isVisible()) emptyOverlay_->raise();
    }
}

void WorkspaceTabWidget::syncTabBarWidth() {
    if (!bar_) return;
    const int targetW = qMax(1, bar_->sizeHint().width());
    if (bar_->width() != targetW) {
        bar_->setFixedWidth(targetW);
    }
}

TabWheelScrollFilter::TabWheelScrollFilter(QScrollArea* scrollArea)
    : QObject(scrollArea), scrollArea_(scrollArea) {}

bool TabWheelScrollFilter::eventFilter(QObject* watched, QEvent* event) {
    if (watched == scrollArea_->viewport() && (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        if (auto* bar = qobject_cast<QTabBar*>(scrollArea_->widget())) {
            const int targetW = qMax(1, bar->sizeHint().width());
            if (bar->width() != targetW) bar->setFixedWidth(targetW);
        }
    }
    if (event->type() == QEvent::Wheel && scrollArea_) {
        auto* we = static_cast<QWheelEvent*>(event);
        QScrollBar* hBar = scrollArea_->horizontalScrollBar();
        if (!hBar) return false;

        const QPoint pix = we->pixelDelta();
        int step = 0;
        if (!pix.isNull()) {
            step = (qAbs(pix.x()) >= qAbs(pix.y())) ? pix.x() : pix.y();
        } else {
            const QPoint ang = we->angleDelta();
            const int raw = (qAbs(ang.x()) >= qAbs(ang.y())) ? ang.x() : ang.y();
            step = qRound(raw * 0.4);
        }
        if (step != 0) {
            hBar->setValue(hBar->value() - step);
        }
        return true;
    }
    return false;
}

} // namespace salaryreport::views
