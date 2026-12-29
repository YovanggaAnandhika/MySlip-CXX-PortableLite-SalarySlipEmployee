#include "views/components/common/WorkspaceUiUtils.h"

#include "modules/auth/AuthService.h"
#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/PaginationBar.h"
#include "views/dialogs/common/FramelessModalDialog.h"
#include "views/dialogs/common/OptionPickerDialog.h"
#include "views/theme/HiDpiIconFactory.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFontInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views::ui_utils {

QIcon makeMenuIcon(MenuIconKind kind, const QColor& color) {
    return renderHiDpiIcon(16, [kind, color](QPainter& p, int sz) {
        QPen pen(color, 1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const qreal c = sz / 2.0;

        switch (kind) {
        case MenuIconKind::Add:
            p.drawLine(QPointF(c, 3.0), QPointF(c, sz - 3.0));
            p.drawLine(QPointF(3.0, c), QPointF(sz - 3.0, c));
            break;
        case MenuIconKind::Edit:
            p.drawLine(QPointF(3.5, sz - 3.5), QPointF(11.5, 4.5));
            p.drawLine(QPointF(10.0, 3.0), QPointF(13.0, 6.0));
            p.drawLine(QPointF(3.0, sz - 3.0), QPointF(6.5, sz - 3.0));
            break;
        case MenuIconKind::Delete:
            p.drawLine(QPointF(3.5, 4.5), QPointF(sz - 3.5, 4.5));
            p.drawRect(QRectF(4.5, 4.5, sz - 9.0, sz - 7.5));
            p.drawLine(QPointF(6.5, 2.5), QPointF(9.5, 2.5));
            break;
        case MenuIconKind::Refresh:
            p.drawArc(QRectF(3.0, 3.0, sz - 6.0, sz - 6.0), 35 * 16, 285 * 16);
            p.drawLine(QPointF(12.0, 3.0), QPointF(13.2, 6.2));
            p.drawLine(QPointF(10.0, 6.0), QPointF(13.2, 6.2));
            break;
        case MenuIconKind::UploadCsv:
            p.drawLine(QPointF(c, 11.0), QPointF(c, 3.0));
            p.drawLine(QPointF(c - 3.0, 6.0), QPointF(c, 3.0));
            p.drawLine(QPointF(c + 3.0, 6.0), QPointF(c, 3.0));
            p.drawLine(QPointF(3.5, 13.0), QPointF(sz - 3.5, 13.0));
            break;
        case MenuIconKind::DownloadPdf:
            p.drawLine(QPointF(c, 3.0), QPointF(c, 10.5));
            p.drawLine(QPointF(c - 3.0, 7.5), QPointF(c, 10.5));
            p.drawLine(QPointF(c + 3.0, 7.5), QPointF(c, 10.5));
            p.drawLine(QPointF(3.5, 13.0), QPointF(sz - 3.5, 13.0));
            break;
        case MenuIconKind::SendEmail:
        case MenuIconKind::Mail:
            p.drawRoundedRect(QRectF(2.5, 4.0, sz - 5.0, sz - 8.0), 1.5, 1.5);
            p.drawLine(QPointF(2.8, 4.5), QPointF(c, 9.0));
            p.drawLine(QPointF(sz - 2.8, 4.5), QPointF(c, 9.0));
            break;
        case MenuIconKind::OpenTab:
            p.drawRoundedRect(QRectF(2.5, 3.5, sz - 5.0, sz - 7.0), 1.5, 1.5);
            p.drawLine(QPointF(c - 1.0, 8.0), QPointF(12.5, 4.5));
            p.drawLine(QPointF(9.5, 4.5), QPointF(12.5, 4.5));
            p.drawLine(QPointF(12.5, 4.5), QPointF(12.5, 7.5));
            break;
        case MenuIconKind::Preview: {
            QPainterPath eyePath;
            eyePath.moveTo(2.0, c);
            eyePath.quadTo(c, 2.8, sz - 2.0, c);
            eyePath.quadTo(c, sz - 2.8, 2.0, c);
            p.drawPath(eyePath);
            p.drawEllipse(QPointF(c, c), 2.1, 2.1);
            break;
        }
        case MenuIconKind::Copy:
            p.drawRoundedRect(QRectF(5.5, 5.0, 7.5, 8.5), 1.2, 1.2);
            p.drawLine(QPointF(3.5, 11.0), QPointF(3.5, 3.0));
            p.drawLine(QPointF(3.5, 3.0), QPointF(10.5, 3.0));
            break;
        case MenuIconKind::ZoomIn:
            p.drawEllipse(QRectF(2.8, 2.8, 8.2, 8.2));
            p.drawLine(QPointF(9.8, 9.8), QPointF(13.2, 13.2));
            p.drawLine(QPointF(6.9, 4.8), QPointF(6.9, 9.0));
            p.drawLine(QPointF(4.8, 6.9), QPointF(9.0, 6.9));
            break;
        case MenuIconKind::ZoomOut:
            p.drawEllipse(QRectF(2.8, 2.8, 8.2, 8.2));
            p.drawLine(QPointF(9.8, 9.8), QPointF(13.2, 13.2));
            p.drawLine(QPointF(4.8, 6.9), QPointF(9.0, 6.9));
            break;
        case MenuIconKind::Building:
            p.drawRect(QRectF(3.5, 2.5, 9.0, 11.0));
            p.drawPoint(QPointF(6.0, 5.5));
            p.drawPoint(QPointF(10.0, 5.5));
            p.drawPoint(QPointF(6.0, 8.5));
            p.drawPoint(QPointF(10.0, 8.5));
            break;
        case MenuIconKind::Branch:
            p.drawEllipse(QPointF(4.5, 4.5), 1.5, 1.5);
            p.drawEllipse(QPointF(11.5, 4.5), 1.5, 1.5);
            p.drawEllipse(QPointF(4.5, 11.5), 1.5, 1.5);
            p.drawLine(QPointF(4.5, 6.0), QPointF(4.5, 10.0));
            p.drawLine(QPointF(4.5, 8.0), QPointF(11.5, 6.0));
            break;
        case MenuIconKind::OrgTree:
            p.drawRect(QRectF(6.0, 2.5, 4.0, 3.0));
            p.drawRect(QRectF(2.5, 10.5, 4.0, 3.0));
            p.drawRect(QRectF(9.5, 10.5, 4.0, 3.0));
            p.drawLine(QPointF(8.0, 5.5), QPointF(8.0, 8.0));
            p.drawLine(QPointF(4.5, 8.0), QPointF(11.5, 8.0));
            p.drawLine(QPointF(4.5, 8.0), QPointF(4.5, 10.5));
            p.drawLine(QPointF(11.5, 8.0), QPointF(11.5, 10.5));
            break;
        case MenuIconKind::Users:
            p.drawEllipse(QPointF(c, 5.5), 2.5, 2.5);
            p.drawArc(QRectF(3.5, 9.0, 9.0, 6.0), 0, 180 * 16);
            break;
        case MenuIconKind::Shield:
            p.drawLine(QPointF(c, 2.5), QPointF(13.0, 4.5));
            p.drawLine(QPointF(13.0, 4.5), QPointF(12.0, 10.5));
            p.drawLine(QPointF(12.0, 10.5), QPointF(c, 13.5));
            p.drawLine(QPointF(c, 13.5), QPointF(4.0, 10.5));
            p.drawLine(QPointF(4.0, 10.5), QPointF(3.0, 4.5));
            p.drawLine(QPointF(3.0, 4.5), QPointF(c, 2.5));
            break;
        case MenuIconKind::Clock:
            p.drawEllipse(QPointF(c, c), 5.5, 5.5);
            p.drawLine(QPointF(c, c), QPointF(c, 4.8));
            p.drawLine(QPointF(c, c), QPointF(10.5, c));
            break;
        case MenuIconKind::Tax:
            p.drawEllipse(QPointF(5.5, 5.5), 1.3, 1.3);
            p.drawEllipse(QPointF(10.5, 10.5), 1.3, 1.3);
            p.drawLine(QPointF(4.0, 12.0), QPointF(12.0, 4.0));
            break;
        case MenuIconKind::TableMap:
            p.drawRoundedRect(QRectF(2.5, 3.0, sz - 5.0, sz - 6.0), 1.5, 1.5);
            p.drawLine(QPointF(2.5, 7.0), QPointF(sz - 2.5, 7.0));
            p.drawLine(QPointF(c, 7.0), QPointF(c, sz - 3.0));
            break;
        }
    });
}

QPushButton* createIconActionBtn(MenuIconKind kind, const QString& tooltip, QWidget* parent, bool isPrimary,
                                 bool isDanger) {
    auto* btn = new QPushButton(parent);
    if (isPrimary) {
        btn->setObjectName(u"PrimaryIconBtn"_s);
    } else if (isDanger) {
        btn->setObjectName(u"DangerIconBtn"_s);
    } else {
        btn->setObjectName(u"ToolbarIconBtn"_s);
    }
    btn->setFixedSize(32, 32);
    btn->setIconSize(QSize(16, 16));
    const QColor iconColor =
        isPrimary ? QColor(255, 255, 255) : (isDanger ? QColor(239, 68, 68) : QColor(124, 135, 152));
    btn->setIcon(makeMenuIcon(kind, iconColor));
    btn->setToolTip(tooltip);
    btn->setCursor(Qt::PointingHandCursor);
    return btn;
}

QWidget* createPanelTitleBlock(const QString& title, const QString& subtitle, QWidget* parent) {
    auto* box = new QWidget(parent);
    auto* col = new QVBoxLayout(box);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(2);

    auto* titleLbl = new QLabel(title, box);
    titleLbl->setStyleSheet(u"font-size: 16px; font-weight: 700;"_s);
    col->addWidget(titleLbl);

    if (!subtitle.trimmed().isEmpty()) {
        auto* subLbl = new QLabel(subtitle, box);
        subLbl->setStyleSheet(u"font-size: 12px; color: #64748B;"_s);
        col->addWidget(subLbl);
    }
    return box;
}

QTabBar* createSubTabBar(const QStringList& labels, QWidget* parent, QWidget** outWrapper) {
    auto* wrap = new QWidget(parent);
    wrap->setObjectName(u"SubTabWrap"_s);
    wrap->setAttribute(Qt::WA_StyledBackground, true);
    wrap->setMinimumHeight(44);
    auto* row = new QHBoxLayout(wrap);
    row->setContentsMargins(20, 0, 20, 0);
    row->setSpacing(8);

    auto* bar = new QTabBar(wrap);
    bar->setObjectName(u"SubTabBar"_s);
    bar->setExpanding(false);
    bar->setElideMode(Qt::ElideNone);
    bar->setDrawBase(false);
    bar->setUsesScrollButtons(true);
    bar->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    for (const auto& lbl : labels) {
        bar->addTab(lbl);
    }
    row->addWidget(bar, 0, Qt::AlignLeft);
    row->addStretch(1);
    if (outWrapper) *outWrapper = wrap;
    return bar;
}

namespace {
class EdgeCardItemDelegate : public QStyledItemDelegate {
public:
    explicit EdgeCardItemDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        const int lastCol = index.model() ? (index.model()->columnCount() - 1) : 0;
        const int leftPad = (index.column() == 0) ? 20 : 12;
        const int rightPad = (index.column() == lastCol) ? 20 : 12;
        const QString text = index.data(Qt::DisplayRole).toString();
        const int w = option.fontMetrics.horizontalAdvance(text) + leftPad + rightPad + 8;
        return QSize(qMax(56, w), 44);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        painter->save();
        const QPalette pal = QGuiApplication::palette();
        const bool isDark = pal.color(QPalette::Window).lightness() < 128;
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;

        const QRect r = option.rect;
        const QColor baseBg = pal.color(QPalette::Base);
        const QColor accent = pal.color(QPalette::Highlight);
        painter->fillRect(r, baseBg);
        if (selected) {
            painter->fillRect(r, QColor(accent.red(), accent.green(), accent.blue(), isDark ? 48 : 28));
        } else if (hovered) {
            painter->fillRect(r, pal.color(QPalette::AlternateBase));
        }

        const QColor midCol = pal.color(QPalette::Mid);
        painter->setPen(QColor(midCol.red(), midCol.green(), midCol.blue(), isDark ? 95 : 130));
        painter->drawLine(r.bottomLeft(), r.bottomRight());
        painter->setPen(QColor(midCol.red(), midCol.green(), midCol.blue(), isDark ? 45 : 55));
        painter->drawLine(r.topRight(), r.bottomRight());

        if (selected && index.column() == 0) {
            painter->fillRect(QRect(r.left(), r.top(), 3, r.height()), accent);
        }

        const int lastCol = index.model() ? (index.model()->columnCount() - 1) : 0;
        const QString text = index.data(Qt::DisplayRole).toString();
        const int leftPad = (index.column() == 0) ? 20 : 12;
        const int rightPad = (index.column() == lastCol) ? 20 : 12;
        const QRect textRect = r.adjusted(leftPad, 0, -rightPad, 0);
        painter->setPen(pal.color(QPalette::Text));
        painter->setFont(option.font);
        const QString drawn = (option.fontMetrics.horizontalAdvance(text) <= textRect.width())
                                  ? text
                                  : option.fontMetrics.elidedText(text, Qt::ElideRight, textRect.width());
        painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, drawn);
        painter->restore();
    }
};

class TableColumnFitter : public QObject {
public:
    explicit TableColumnFitter(QTableWidget* table) : QObject(table), table_(table) {
        table_->viewport()->installEventFilter(this);
        if (auto* m = table_->model()) {
            connect(m, &QAbstractItemModel::rowsInserted, this, &TableColumnFitter::scheduleFit);
            connect(m, &QAbstractItemModel::rowsRemoved, this, &TableColumnFitter::scheduleFit);
            connect(m, &QAbstractItemModel::modelReset, this, &TableColumnFitter::scheduleFit);
        }
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (table_ && watched == table_->viewport() &&
            (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
            scheduleFit();
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void scheduleFit() {
        if (pending_ || !table_) return;
        pending_ = true;
        QTimer::singleShot(0, this, [this]() {
            pending_ = false;
            fitTableColumnsToContent(table_);
        });
    }

    QTableWidget* table_{nullptr};
    bool pending_{false};
};

class EmptyOverlay : public QWidget {
public:
    explicit EmptyOverlay(QTableWidget* table) : QWidget(table->viewport()), table_(table) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        auto* col = new QVBoxLayout(this);
        col->setAlignment(Qt::AlignCenter);
        col->setSpacing(4);
        auto* t = new QLabel(u"Tidak Ada Data"_s, this);
        t->setAlignment(Qt::AlignCenter);
        t->setStyleSheet(u"font-size: 14px; font-weight: 700;"_s);
        auto* s = new QLabel(u"Belum ada data tersimpan. Klik + di kanan atas atau klik kanan tabel untuk menambah."_s,
                             this);
        s->setAlignment(Qt::AlignCenter);
        s->setObjectName(u"MutedLbl"_s);
        col->addWidget(t);
        col->addWidget(s);

        table_->viewport()->installEventFilter(this);
        if (auto* m = table_->model()) {
            connect(m, &QAbstractItemModel::rowsInserted, this, [this]() { sync(); });
            connect(m, &QAbstractItemModel::rowsRemoved, this, [this]() { sync(); });
            connect(m, &QAbstractItemModel::modelReset, this, [this]() { sync(); });
        }
        sync();
    }

    void sync() {
        setGeometry(table_->viewport()->rect());
        const bool empty = (table_->rowCount() == 0);
        setVisible(empty);
        if (empty) raise();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == table_->viewport() && event->type() == QEvent::Resize) {
            setGeometry(table_->viewport()->rect());
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    QTableWidget* table_{nullptr};
};
} // namespace

void enableTableAutoFit(QTableWidget* table, int stretchCol) {
    if (!table) return;
    table->setProperty("preferredStretchCol", stretchCol);
    new TableColumnFitter(table);
    fitTableColumnsToContent(table);
}

QTableWidget* createCleanTable(const QStringList& headers, int stretchCol, QWidget* parent) {
    auto* t = new QTableWidget(0, headers.size(), parent);
    t->setObjectName(u"EdgeTable"_s);
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->setVisible(false);
    t->setAlternatingRowColors(false);
    t->setShowGrid(false);
    t->setWordWrap(false);
    t->setTextElideMode(Qt::ElideNone);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    t->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    t->setMouseTracking(true);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->verticalHeader()->setDefaultSectionSize(44);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setMinimumSectionSize(56);
    t->horizontalHeader()->setStretchLastSection(false);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    t->setProperty("preferredStretchCol", stretchCol);
    t->setItemDelegate(new EdgeCardItemDelegate(t));
    new EmptyOverlay(t);
    new TableColumnFitter(t);
    return t;
}

void fitTableColumnsToContent(QTableWidget* table) {
    if (!table || table->columnCount() <= 0) return;
    QHeaderView* hdr = table->horizontalHeader();
    const int colCount = table->columnCount();
    const int rowCount = table->rowCount();

    const QFont cellFont = table->font();
    const QFontMetrics fm(cellFont);

    QFont hdrFont = hdr->font();
    hdrFont.setBold(true);
    if (hdrFont.pixelSize() < 12) {
        hdrFont.setPixelSize(qMax(12, QFontInfo(cellFont).pixelSize()));
    }
    const QFontMetrics hdrFm(hdrFont);

    QVector<int> idealW(colCount, 56);
    QVector<bool> hasWidget(colCount, false);
    int sumIdeal = 0;
    const int sampleRows = qMin(rowCount, 500);

    for (int c = 0; c < colCount; ++c) {
        if (hdr->isSectionHidden(c)) {
            idealW[c] = 0;
            continue;
        }
        const QString hdrText =
            table->horizontalHeaderItem(c) ? table->horizontalHeaderItem(c)->text() : QString();
        const int hdrPad = (c == 0 || c == colCount - 1) ? 40 : 32;
        int w = qMax(56, hdrFm.horizontalAdvance(hdrText) + hdrPad);

        const int cellPad = (c == 0 || c == colCount - 1) ? 42 : 34;
        for (int r = 0; r < sampleRows; ++r) {
            if (auto* it = table->item(r, c)) {
                const QString txt = it->text();
                if (!txt.isEmpty()) {
                    const int cw = fm.horizontalAdvance(txt) + cellPad;
                    if (cw > w) w = cw;
                }
            }
            if (auto* wgt = table->cellWidget(r, c)) {
                hasWidget[c] = true;
                const int ww = wgt->sizeHint().width() + 12;
                if (ww > w) w = ww;
            }
        }
        idealW[c] = w;
        sumIdeal += w;
    }

    const int avail = table->viewport()->width();
    QVector<int> finalW = idealW;
    if (avail > 0 && sumIdeal > 0 && sumIdeal < avail) {
        const int extra = avail - sumIdeal;
        const int pref = table->property("preferredStretchCol").isValid()
                             ? table->property("preferredStretchCol").toInt()
                             : -1;
        int weightSum = 0;
        for (int c = 0; c < colCount; ++c) {
            if (idealW[c] > 0 && !hasWidget[c] && (c == pref || idealW[c] >= 110)) {
                weightSum += idealW[c];
            }
        }
        if (weightSum > 0) {
            int given = 0;
            int lastTarget = -1;
            for (int c = 0; c < colCount; ++c) {
                if (idealW[c] > 0 && !hasWidget[c] && (c == pref || idealW[c] >= 110)) {
                    const int add = (extra * idealW[c]) / weightSum;
                    finalW[c] += add;
                    given += add;
                    lastTarget = c;
                }
            }
            if (lastTarget >= 0) finalW[lastTarget] += (extra - given);
        } else {
            int fallback = (pref >= 0 && pref < colCount && !hasWidget[pref]) ? pref : 0;
            for (int c = 0; c < colCount; ++c) {
                if (!hasWidget[c] && idealW[c] > idealW[fallback]) fallback = c;
            }
            finalW[fallback] += extra;
        }
    }

    for (int c = 0; c < colCount; ++c) {
        if (!hdr->isSectionHidden(c) && hdr->sectionSize(c) != finalW[c]) {
            hdr->resizeSection(c, finalW[c]);
        }
    }
}

void attachTableContextMenu(QTableWidget* table, const TableContextCallbacks& cb) {
    if (!table) return;
    table->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(table, &QWidget::customContextMenuRequested, table, [table, cb](const QPoint& pos) {
        const QModelIndex idx = table->indexAt(pos);
        if (idx.isValid()) {
            table->selectRow(idx.row());
        }
        const int row = idx.isValid() ? idx.row() : -1;
        const QColor normalCol = QGuiApplication::palette().color(QPalette::Text);
        const QColor dangerCol(u"#EF4444"_s);

        auto hasPerms = [](const QStringList& list) {
            return list.isEmpty() || modules::auth::AuthService::hasAnyPermission(list);
        };

        QMenu menu(table);
        if (cb.onOpen && row >= 0 && hasPerms(cb.openPermissions)) {
            auto* openAct = menu.addAction(makeMenuIcon(MenuIconKind::OpenTab, normalCol),
                                           cb.openLabel.isEmpty() ? u"Buka Detail"_s : cb.openLabel);
            QObject::connect(openAct, &QAction::triggered, table, [cb, row]() { cb.onOpen(row); });
        }
        if (cb.onDetail && row >= 0 && hasPerms(cb.detailPermissions)) {
            auto* detailAct = menu.addAction(makeMenuIcon(MenuIconKind::Preview, normalCol),
                                             cb.detailLabel.isEmpty() ? u"Lihat Detail"_s : cb.detailLabel);
            QObject::connect(detailAct, &QAction::triggered, table, [cb, row]() { cb.onDetail(row); });
        }
        if (cb.onAdd && hasPerms(cb.addPermissions)) {
            auto* addAct = menu.addAction(makeMenuIcon(MenuIconKind::Add, normalCol), u"Tambah Baru"_s);
            QObject::connect(addAct, &QAction::triggered, table, [cb]() { cb.onAdd(); });
        }
        if (cb.onEdit && row >= 0 && hasPerms(cb.editPermissions)) {
            auto* editAct = menu.addAction(makeMenuIcon(MenuIconKind::Edit, normalCol), u"Ubah / Edit"_s);
            QObject::connect(editAct, &QAction::triggered, table, [cb, row]() { cb.onEdit(row); });
        }
        if (cb.onDelete && row >= 0 && hasPerms(cb.deletePermissions)) {
            menu.addSeparator();
            auto* delAct = menu.addAction(makeMenuIcon(MenuIconKind::Delete, dangerCol), u"Hapus"_s);
            QObject::connect(delAct, &QAction::triggered, table, [cb, row]() { cb.onDelete(row); });
        }
        if (cb.onDeleteAll && table->rowCount() > 0 &&
            modules::auth::AuthService::hasPermission(cb.deleteAllPermission)) {
            if (!cb.onDelete || row < 0) menu.addSeparator();
            auto* delAllAct = menu.addAction(makeMenuIcon(MenuIconKind::Delete, dangerCol), u"Hapus Semua Data"_s);
            QObject::connect(delAllAct, &QAction::triggered, table, [cb]() { cb.onDeleteAll(); });
        }
        if (cb.onRefresh) {
            menu.addSeparator();
            auto* refAct = menu.addAction(makeMenuIcon(MenuIconKind::Refresh, normalCol), u"Muat Ulang"_s);
            QObject::connect(refAct, &QAction::triggered, table, [cb]() { cb.onRefresh(); });
        }
        if (!menu.actions().isEmpty()) {
            menu.exec(table->viewport()->mapToGlobal(pos));
        }
    });
}

QWidget* makeFieldBlock(const QString& labelText, QWidget* inputWidget, QWidget* parent, bool required) {
    auto* box = new QWidget(parent);
    auto* col = new QVBoxLayout(box);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(5);

    auto* lbl = new QLabel(box);
    lbl->setObjectName(u"FormFieldLabel"_s);
    if (required) {
        lbl->setTextFormat(Qt::RichText);
        lbl->setText(u"%1 <span style='color:#EF4444; font-weight: bold;'>*</span>"_s.arg(labelText.toHtmlEscaped()));
    } else {
        lbl->setText(labelText);
    }

    if (qobject_cast<QLineEdit*>(inputWidget) || qobject_cast<QComboBox*>(inputWidget) ||
        qobject_cast<QSpinBox*>(inputWidget) || qobject_cast<QDoubleSpinBox*>(inputWidget)) {
        inputWidget->setFixedHeight(38);
    }
    col->addWidget(lbl);
    col->addWidget(inputWidget);
    col->addStretch(1);
    return box;
}

QWidget* makeToggleBlock(const QString& labelText, QWidget* toggleWidget, QWidget* parent) {
    auto* box = new QWidget(parent);
    auto* col = new QVBoxLayout(box);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(5);

    auto* lbl = new QLabel(labelText, box);
    lbl->setObjectName(u"FormFieldLabel"_s);

    auto* row = new QWidget(box);
    row->setFixedHeight(38);
    auto* rl = new QHBoxLayout(row);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(8);
    rl->addWidget(toggleWidget, 0, Qt::AlignLeft | Qt::AlignVCenter);
    rl->addStretch(1);

    col->addWidget(lbl);
    col->addWidget(row);
    col->addStretch(1);
    return box;
}

FormTabScaffold createFormTabScaffold(QWidget* host, const QString& title, const QString& subtitle,
                                      const QString& submitText) {
    FormTabScaffold res;
    res.rootLayout = new QVBoxLayout(host);
    res.rootLayout->setContentsMargins(0, 0, 0, 0);
    res.rootLayout->setSpacing(0);

    res.headerBar = new QWidget(host);
    res.headerBar->setObjectName(u"PanelHeaderBar"_s);
    res.headerBar->setAttribute(Qt::WA_StyledBackground, true);
    res.headerRow = new QHBoxLayout(res.headerBar);
    res.headerRow->setContentsMargins(20, 12, 20, 12);
    res.headerRow->setSpacing(12);
    res.headerRow->addWidget(createPanelTitleBlock(title, subtitle, res.headerBar), 1);
    res.rootLayout->addWidget(res.headerBar);

    auto* scroll = new QScrollArea(host);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setObjectName(u"FormScroll"_s);
    scroll->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    auto* scrollContent = new QWidget(scroll);
    auto* scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->setContentsMargins(0, 0, 0, 0);
    scrollLayout->setSpacing(0);

    res.body = new QWidget(scrollContent);
    res.body->setObjectName(u"FormBody"_s);
    res.bodyLayout = new QVBoxLayout(res.body);
    res.bodyLayout->setContentsMargins(20, 16, 20, 16);
    res.bodyLayout->setSpacing(12);

    res.grid = new QGridLayout();
    res.grid->setHorizontalSpacing(16);
    res.grid->setVerticalSpacing(12);
    res.grid->setColumnStretch(0, 1);
    res.grid->setColumnStretch(1, 1);
    res.bodyLayout->addLayout(res.grid);

    scrollLayout->addWidget(res.body);
    scrollLayout->addStretch(1);
    scroll->setWidget(scrollContent);
    res.rootLayout->addWidget(scroll, 1);

    res.submitButton = new QPushButton(submitText, host);
    res.submitButton->setObjectName(u"PayButton"_s);
    res.submitButton->setCursor(Qt::PointingHandCursor);
    res.rootLayout->addWidget(res.submitButton);

    return res;
}

QString defaultSaveFilePath(const QString& defaultFileName) {
    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (baseDir.isEmpty()) {
        baseDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    }
    if (baseDir.isEmpty()) {
        baseDir = QDir::homePath();
    }
    QDir().mkpath(baseDir);
    return QDir(baseDir).filePath(defaultFileName);
}

QWidget* createRecordDetailTab(const QString& title, const QString& subtitle,
                               const QList<QPair<QString, QString>>& fields, QWidget* parent,
                               const QStringList& tableHeaders, const QList<QStringList>& tableRows,
                               bool showSignatures, const QList<RecordDetailAction>& headerActions) {
    auto* root = new QWidget(parent);
    auto* layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    QString docNo;
    QString statusText;
    QList<QPair<QString, QString>> metaFields;
    QList<QPair<QString, QString>> amountFields;

    for (int i = 0; i < fields.size(); ++i) {
        const QString k = fields[i].first.trimmed();
        const QString v = fields[i].second.trimmed();
        if (i == 0) docNo = v;
        if (k.compare(u"Status"_s, Qt::CaseInsensitive) == 0) {
            statusText = v;
        } else if (k.contains(u"Total"_s, Qt::CaseInsensitive) || k.contains(u"Tarif"_s, Qt::CaseInsensitive) ||
                   k.contains(u"Take Home"_s, Qt::CaseInsensitive) || k.contains(u"Potongan"_s, Qt::CaseInsensitive) ||
                   k.contains(u"Bruto"_s, Qt::CaseInsensitive) || k.contains(u"Nilai"_s, Qt::CaseInsensitive)) {
            amountFields.append(fields[i]);
        } else {
            metaFields.append(fields[i]);
        }
    }

    auto* headerBar = new QWidget(root);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* hLayout = new QHBoxLayout(headerBar);
    hLayout->setContentsMargins(20, 12, 20, 12);
    hLayout->setSpacing(8);
    hLayout->addWidget(createPanelTitleBlock(title, subtitle, headerBar), 1);

    for (const auto& act : headerActions) {
        auto* btn = createIconActionBtn(act.kind, act.tooltip, headerBar, act.isPrimary, act.isDanger);
        if (act.onTriggered) {
            QObject::connect(btn, &QPushButton::clicked, root, act.onTriggered);
        }
        hLayout->addWidget(btn);
    }

    auto* copyBtn = createIconActionBtn(MenuIconKind::Copy, u"Salin Ringkasan Data"_s, headerBar);
    QObject::connect(copyBtn, &QPushButton::clicked, root, [title, fields]() {
        QStringList lines{title};
        for (const auto& f : fields) {
            lines << u"%1: %2"_s.arg(f.first, f.second);
        }
        QGuiApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
    });
    hLayout->addWidget(copyBtn);
    layout->addWidget(headerBar);

    auto* scroll = new QScrollArea(root);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setObjectName(u"FormScroll"_s);

    auto* canvas = new QWidget(scroll);
    canvas->setObjectName(u"FormBody"_s);
    auto* sheetLayout = new QVBoxLayout(canvas);
    sheetLayout->setContentsMargins(24, 18, 24, 24);
    sheetLayout->setSpacing(16);

    auto* kopRow = new QHBoxLayout();
    kopRow->setSpacing(16);
    auto* kopLeft = new QVBoxLayout();
    kopLeft->setSpacing(3);
    auto* brandLbl = new QLabel(u"SALARYREPORT · DETAIL RECORD SISTEM"_s, canvas);
    brandLbl->setStyleSheet(u"font-size: 10.5px; font-weight: 700; letter-spacing: 0.8px; color: #64748B;"_s);
    auto* docNoLbl = new QLabel(docNo.isEmpty() ? title : docNo, canvas);
    docNoLbl->setStyleSheet(u"font-size: 20px; font-weight: 700;"_s);
    docNoLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* partyLbl = new QLabel(subtitle, canvas);
    partyLbl->setStyleSheet(u"font-size: 12.5px; font-weight: 600; color: #64748B;"_s);
    kopLeft->addWidget(brandLbl);
    kopLeft->addWidget(docNoLbl);
    kopLeft->addWidget(partyLbl);
    kopRow->addLayout(kopLeft, 1);

    if (!statusText.isEmpty()) {
        auto* badge = new QLabel(statusText, canvas);
        badge->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        badge->setStyleSheet(
            u"color: #2563EB; background: transparent; border: none; font-size: 11px; font-weight: 700; "
            "letter-spacing: 0.5px;"_s);
        kopRow->addWidget(badge, 0, Qt::AlignTop | Qt::AlignRight);
    }
    sheetLayout->addLayout(kopRow);

    auto* sep1 = new QFrame(canvas);
    sep1->setFrameShape(QFrame::HLine);
    sep1->setStyleSheet(u"background: rgba(139,148,158,0.22); max-height: 1px; border: none;"_s);
    sheetLayout->addWidget(sep1);

    if (!metaFields.isEmpty()) {
        auto* infoRow = new QHBoxLayout();
        infoRow->setSpacing(28);
        auto* leftGrid = new QGridLayout();
        leftGrid->setHorizontalSpacing(14);
        leftGrid->setVerticalSpacing(8);
        leftGrid->setColumnStretch(1, 1);

        auto* rightGrid = new QGridLayout();
        rightGrid->setHorizontalSpacing(14);
        rightGrid->setVerticalSpacing(8);
        rightGrid->setColumnStretch(1, 1);

        const int splitIdx = (metaFields.size() + 1) / 2;
        for (int i = 0; i < metaFields.size(); ++i) {
            QGridLayout* target = (i < splitIdx) ? leftGrid : rightGrid;
            const int row = (i < splitIdx) ? i : (i - splitIdx);
            auto* kLbl = new QLabel(metaFields[i].first, canvas);
            kLbl->setStyleSheet(u"font-size: 11.5px; font-weight: 600; color: #64748B;"_s);
            auto* vLbl = new QLabel(metaFields[i].second.isEmpty() ? u"-"_s : metaFields[i].second, canvas);
            vLbl->setWordWrap(true);
            vLbl->setStyleSheet(u"font-size: 12px; font-weight: 700;"_s);
            vLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
            target->addWidget(kLbl, row, 0, Qt::AlignTop | Qt::AlignLeft);
            target->addWidget(vLbl, row, 1, Qt::AlignTop | Qt::AlignLeft);
        }

        infoRow->addLayout(leftGrid, 1);
        infoRow->addLayout(rightGrid, 1);
        sheetLayout->addLayout(infoRow);
    }

    auto* sectionLbl = new QLabel(u"RINCIAN KOMPONEN & INFORMASI"_s, canvas);
    sectionLbl->setStyleSheet(u"font-size: 10.5px; font-weight: 700; letter-spacing: 0.7px; color: #64748B;"_s);
    sheetLayout->addWidget(sectionLbl);

    const bool useCustomTable = !tableHeaders.isEmpty() && !tableRows.isEmpty();
    const auto& lineSource = !amountFields.isEmpty() ? amountFields : fields;
    const int rowCount = useCustomTable ? tableRows.size() : lineSource.size();
    const int colCount = useCustomTable ? tableHeaders.size() : 3;
    auto* lineTable = new QTableWidget(rowCount, colCount, canvas);
    lineTable->setHorizontalHeaderLabels(
        useCustomTable ? tableHeaders : QStringList{u"No."_s, u"Field / Komponen"_s, u"Nilai / Keterangan"_s});
    lineTable->verticalHeader()->setVisible(false);
    lineTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lineTable->setSelectionMode(QAbstractItemView::NoSelection);
    lineTable->setFocusPolicy(Qt::NoFocus);
    lineTable->setShowGrid(true);
    lineTable->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    lineTable->setWordWrap(false);
    lineTable->setTextElideMode(Qt::ElideNone);
    lineTable->verticalHeader()->setDefaultSectionSize(34);
    lineTable->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lineTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    lineTable->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    lineTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    lineTable->setStyleSheet(
        u"QTableWidget { border: 1px solid rgba(139,148,158,0.22); gridline-color: rgba(139,148,158,0.16); font-size: 12px; }"
        "QHeaderView::section { padding: 6px 10px; font-size: 11px; font-weight: 700; border: none; "
        "border-bottom: 1px solid rgba(139,148,158,0.22); }"_s);

    if (useCustomTable) {
        for (int r = 0; r < tableRows.size(); ++r) {
            const auto& rowCells = tableRows[r];
            for (int c = 0; c < colCount; ++c) {
                const QString val = (c < rowCells.size()) ? rowCells[c] : QString();
                auto* it = new QTableWidgetItem(val.isEmpty() ? u"-"_s : val);
                const bool isMoney = val.startsWith(QLatin1String("Rp")) || val.startsWith(QLatin1String("(Rp"));
                if (c == 0) {
                    it->setTextAlignment(Qt::AlignCenter);
                } else {
                    it->setTextAlignment((isMoney ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
                }
                if (isMoney) {
                    QFont bf = it->font();
                    bf.setBold(true);
                    it->setFont(bf);
                }
                lineTable->setItem(r, c, it);
            }
        }
    } else {
        for (int r = 0; r < lineSource.size(); ++r) {
            auto* noIt = new QTableWidgetItem(QString::number(r + 1));
            noIt->setTextAlignment(Qt::AlignCenter);
            auto* descIt = new QTableWidgetItem(lineSource[r].first);
            auto* valIt = new QTableWidgetItem(lineSource[r].second.isEmpty() ? u"-"_s : lineSource[r].second);
            const bool isMoney = lineSource[r].second.startsWith(QLatin1String("Rp")) ||
                                 lineSource[r].second.startsWith(QLatin1String("(Rp"));
            valIt->setTextAlignment((isMoney ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
            if (isMoney) {
                QFont bf = valIt->font();
                bf.setBold(true);
                valIt->setFont(bf);
            }
            lineTable->setItem(r, 0, noIt);
            lineTable->setItem(r, 1, descIt);
            lineTable->setItem(r, 2, valIt);
        }
    }
    lineTable->setFixedHeight(34 + rowCount * 34 + 2);
    lineTable->setProperty("preferredStretchCol", useCustomTable ? ((colCount > 2) ? 2 : 1) : 2);
    new TableColumnFitter(lineTable);
    fitTableColumnsToContent(lineTable);
    sheetLayout->addWidget(lineTable);

    if (showSignatures) {
        auto* sep2 = new QFrame(canvas);
        sep2->setFrameShape(QFrame::HLine);
        sep2->setStyleSheet(u"background: rgba(139,148,158,0.18); max-height: 1px; border: none; margin-top: 8px;"_s);
        sheetLayout->addWidget(sep2);

        auto* sigRow = new QHBoxLayout();
        sigRow->setSpacing(24);
        for (const QString& roleTitle : {u"Disiapkan Oleh"_s, u"Diperiksa Oleh"_s, u"Disetujui Oleh"_s}) {
            auto* sigCol = new QVBoxLayout();
            sigCol->setSpacing(28);
            auto* rLbl = new QLabel(roleTitle, canvas);
            rLbl->setAlignment(Qt::AlignCenter);
            rLbl->setStyleSheet(u"font-size: 11px; font-weight: 600; color: #64748B;"_s);
            auto* lineLbl = new QLabel(u"( ____________________ )"_s, canvas);
            lineLbl->setAlignment(Qt::AlignCenter);
            lineLbl->setStyleSheet(u"font-size: 11px; color: #64748B;"_s);
            sigCol->addWidget(rLbl);
            sigCol->addWidget(lineLbl);
            sigRow->addLayout(sigCol, 1);
        }
        sheetLayout->addLayout(sigRow);
    }
    sheetLayout->addStretch(1);

    scroll->setWidget(canvas);
    layout->addWidget(scroll, 1);
    return root;
}

PageRange computePageRange(PaginationBar* bar, int totalItems) {
    if (!bar) return {0, totalItems};
    bar->setTotalItems(totalItems);
    const int start = qBound(0, bar->offset(), totalItems);
    const int end = qMin(totalItems, start + bar->pageSize());
    return {start, end};
}

QTableWidget* createStandardListScaffold(QWidget* host, const QString& title, const QString& subtitle,
                                         const QStringList& headers, int stretchCol, const QString& addTip,
                                         const std::function<void()>& onRefresh, const std::function<void()>& onAdd,
                                         const std::function<void(int)>& onEdit,
                                         const std::function<void(int)>& onDelete,
                                         const std::function<void(int)>& onDetail,
                                         PaginationBar** outPagination,
                                         const std::function<void()>& onDeleteAll,
                                         const ScaffoldPermissions& perms) {
    auto* root = new QVBoxLayout(host);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* headerBar = new QWidget(host);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* bar = new QHBoxLayout(headerBar);
    bar->setContentsMargins(20, 12, 20, 12);
    bar->setSpacing(8);
    bar->addWidget(createPanelTitleBlock(title, subtitle, headerBar), 1);

    auto* refBtn = createIconActionBtn(MenuIconKind::Refresh, u"Muat Ulang"_s, headerBar);
    auto* delBtn = createIconActionBtn(MenuIconKind::Delete, u"Hapus Terpilih"_s, headerBar, false, true);
    auto* addBtn = createIconActionBtn(MenuIconKind::Add, addTip, headerBar, true);
    const bool canAdd = perms.addPerms.isEmpty() || modules::auth::AuthService::hasAnyPermission(perms.addPerms);
    const bool canEdit = perms.editPerms.isEmpty() || modules::auth::AuthService::hasAnyPermission(perms.editPerms);
    const bool canDelete =
        perms.deletePerms.isEmpty() || modules::auth::AuthService::hasAnyPermission(perms.deletePerms);
    addBtn->setVisible(canAdd);
    delBtn->setVisible(canDelete);
    bar->addWidget(refBtn);
    bar->addWidget(delBtn);
    bar->addWidget(addBtn);
    root->addWidget(headerBar);

    auto* table = createCleanTable(headers, stretchCol, host);
    root->addWidget(createTableSearchBar(table, host));
    root->addWidget(table, 1);

    auto* pg = new PaginationBar(host);
    root->addWidget(pg);
    if (outPagination) *outPagination = pg;

    auto mapRow = [](int r) { return r; };
    auto mappedEdit = onEdit ? std::function<void(int)>([onEdit, mapRow](int r) { onEdit(mapRow(r)); })
                             : std::function<void(int)>();
    auto mappedDelete = onDelete ? std::function<void(int)>([onDelete, mapRow](int r) { onDelete(mapRow(r)); })
                                 : std::function<void(int)>();
    auto mappedDetail = onDetail ? std::function<void(int)>([onDetail, mapRow](int r) { onDetail(mapRow(r)); })
                                 : std::function<void(int)>();

    QObject::connect(pg, &PaginationBar::pageChanged, host, [onRefresh](int, int) {
        if (onRefresh) onRefresh();
    });
    QObject::connect(refBtn, &QPushButton::clicked, host, onRefresh);
    QObject::connect(addBtn, &QPushButton::clicked, host, onAdd);
    QObject::connect(delBtn, &QPushButton::clicked, host, [table, mappedDelete]() {
        if (table->currentRow() >= 0 && mappedDelete) mappedDelete(table->currentRow());
    });
    QObject::connect(table, &QTableWidget::cellDoubleClicked, host, [mappedEdit, mappedDetail, canEdit](int r, int) {
        if (r < 0) return;
        if (mappedDetail) {
            mappedDetail(r);
        } else if (mappedEdit && canEdit) {
            mappedEdit(r);
        }
    });
    attachTableContextMenu(table, {.onAdd = onAdd,
                                     .onEdit = mappedEdit,
                                     .onDelete = mappedDelete,
                                     .onRefresh = onRefresh,
                                     .detailLabel = u"Lihat Detail & Preview"_s,
                                     .onDetail = mappedDetail,
                                     .onDeleteAll = onDeleteAll,
                                     .addPermissions = perms.addPerms,
                                     .editPermissions = perms.editPerms,
                                     .deletePermissions = perms.deletePerms});
    return table;
}

QTableWidget* createSubTabTable(QWidget* host, const QStringList& headers, int stretchCol,
                                const std::function<void()>& onRefresh, const std::function<void()>& onAdd,
                                const std::function<void(int)>& onEdit, const std::function<void(int)>& onDelete,
                                PaginationBar** outPagination,
                                const std::function<void()>& onDeleteAll,
                                const ScaffoldPermissions& perms) {
    auto* root = new QVBoxLayout(host);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto* table = createCleanTable(headers, stretchCol, host);
    root->addWidget(createTableSearchBar(table, host));
    root->addWidget(table, 1);

    auto* pg = new PaginationBar(host);
    root->addWidget(pg);
    if (outPagination) *outPagination = pg;

    auto mapRow = [](int r) { return r; };
    auto mappedEdit = onEdit ? std::function<void(int)>([onEdit, mapRow](int r) { onEdit(mapRow(r)); })
                             : std::function<void(int)>();
    auto mappedDelete = onDelete ? std::function<void(int)>([onDelete, mapRow](int r) { onDelete(mapRow(r)); })
                                 : std::function<void(int)>();

    QObject::connect(pg, &PaginationBar::pageChanged, host, [onRefresh](int, int) {
        if (onRefresh) onRefresh();
    });
    const bool canEdit = perms.editPerms.isEmpty() || modules::auth::AuthService::hasAnyPermission(perms.editPerms);
    QObject::connect(table, &QTableWidget::cellDoubleClicked, host, [mappedEdit, canEdit](int r, int) {
        if (r >= 0 && mappedEdit && canEdit) mappedEdit(r);
    });
    attachTableContextMenu(table, {.onAdd = onAdd,
                                     .onEdit = mappedEdit,
                                     .onDelete = mappedDelete,
                                     .onRefresh = onRefresh,
                                     .onDeleteAll = onDeleteAll,
                                     .addPermissions = perms.addPerms,
                                     .editPermissions = perms.editPerms,
                                     .deletePermissions = perms.deletePerms});
    return table;
}

QWidget* createTableSearchBar(QTableWidget* table, QWidget* parent) {
    auto* bar = new QWidget(parent);
    bar->setObjectName(u"TableSearchBar"_s);
    bar->setAttribute(Qt::WA_StyledBackground, true);
    auto* lay = new QHBoxLayout(bar);
    lay->setContentsMargins(20, 8, 20, 8);
    lay->setSpacing(8);

    auto* edit = new QLineEdit(bar);
    edit->setObjectName(u"TableSearchInput"_s);
    edit->setPlaceholderText(u"Cari data..."_s);
    edit->setClearButtonEnabled(true);
    edit->setFixedHeight(32);

    QPixmap pm(28, 28);
    pm.fill(Qt::transparent);
    {
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor(0x94, 0xA3, 0xB8), 2.0, Qt::SolidLine, Qt::RoundCap));
        p.drawEllipse(QRectF(5, 5, 12, 12));
        p.drawLine(QPointF(15.5, 15.5), QPointF(22, 22));
    }
    pm.setDevicePixelRatio(2.0);
    edit->addAction(QIcon(pm), QLineEdit::LeadingPosition);

    auto applyFilter = [table, edit]() {
        if (!table) return;
        const QString q = edit->text().trimmed();
        const int rows = table->rowCount();
        const int cols = table->columnCount();
        for (int r = 0; r < rows; ++r) {
            if (q.isEmpty()) {
                table->setRowHidden(r, false);
                continue;
            }
            bool matched = false;
            for (int c = 0; c < cols; ++c) {
                if (auto* it = table->item(r, c)) {
                    if (it->text().contains(q, Qt::CaseInsensitive)) {
                        matched = true;
                        break;
                    }
                }
            }
            table->setRowHidden(r, !matched);
        }
    };

    QObject::connect(edit, &QLineEdit::textChanged, bar, [applyFilter](const QString&) { applyFilter(); });
    if (table && table->model()) {
        QObject::connect(table->model(), &QAbstractItemModel::rowsInserted, bar, [edit, applyFilter]() {
            if (!edit->text().trimmed().isEmpty()) {
                QTimer::singleShot(0, edit, applyFilter);
            }
        });
    }

    lay->addWidget(edit, 1);
    return bar;
}

bool ensureTenantForAction(const QString& currentCorpId, const QString& currentBranchId, QString& outCorpId,
                           QString& outBranchId, ThemeMode mode, QWidget* parent, bool needBranch) {
    outCorpId = currentCorpId.trimmed();
    outBranchId = needBranch ? currentBranchId.trimmed() : QString();
    if (!outCorpId.isEmpty() && (!needBranch || !outBranchId.isEmpty())) {
        return true;
    }

    modules::organization::OrganizationRepository orgRepo;
    QString corpName;
    if (outCorpId.isEmpty()) {
        const auto corps = orgRepo.listCorporations();
        if (corps.isEmpty()) {
            FramelessModalDialog::notice(u"Perusahaan Kosong"_s, u"Belum ada data perusahaan."_s, mode, parent);
            return false;
        }
        QVector<OptionPickerDialog::Item> items;
        for (const auto& c : corps) items.push_back({c.id, c.name, c.code});
        OptionPickerDialog dlg(u"Pilih Perusahaan Tujuan"_s,
                               u"Filter header masih Semua Perusahaan. Pilih perusahaan untuk data baru:"_s, items,
                               QString(), false, mode, parent);
        if (dlg.exec() != QDialog::Accepted || dlg.selectedId().isEmpty()) return false;
        outCorpId = dlg.selectedId();
        corpName = dlg.selectedTitle();
    }

    if (needBranch && outBranchId.isEmpty()) {
        const auto branches = orgRepo.listBranches(outCorpId);
        if (branches.isEmpty()) {
            FramelessModalDialog::notice(u"Cabang Kosong"_s, u"Perusahaan terpilih belum memiliki cabang."_s, mode,
                                         parent);
            return false;
        }
        QVector<OptionPickerDialog::Item> items;
        for (const auto& b : branches) {
            items.push_back({b.id, b.name, b.isHeadOffice ? u"%1 · Pusat"_s.arg(b.code) : b.code});
        }
        OptionPickerDialog dlg(u"Pilih Cabang Tujuan"_s,
                               corpName.isEmpty() ? u"Pilih cabang untuk data baru:"_s
                                                  : u"Perusahaan: %1 · Pilih cabang:"_s.arg(corpName),
                               items, QString(), false, mode, parent);
        if (dlg.exec() != QDialog::Accepted || dlg.selectedId().isEmpty()) return false;
        outBranchId = dlg.selectedId();
    }
    return true;
}

QString formatGroupedNumber(qint64 amount) {
    const QLocale idLocale(QLocale::Indonesian, QLocale::Indonesia);
    return idLocale.toString(amount);
}

double parseGroupedCurrency(const QString& text) {
    QString digits;
    digits.reserve(text.size());
    for (const QChar ch : text) {
        if (ch.isDigit()) digits.append(ch);
    }
    return digits.isEmpty() ? 0.0 : digits.toDouble();
}

void attachCurrencyGrouping(QLineEdit* edit) {
    if (!edit) return;
    edit->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QObject::connect(edit, &QLineEdit::textEdited, edit, [edit](const QString& raw) {
        const int cursorPos = edit->cursorPosition();
        int digitsRightOfCursor = 0;
        for (int i = cursorPos; i < raw.size(); ++i) {
            if (raw[i].isDigit()) ++digitsRightOfCursor;
        }

        QString digits;
        digits.reserve(raw.size());
        for (const QChar ch : raw) {
            if (ch.isDigit()) digits.append(ch);
        }

        QString formatted;
        if (!digits.isEmpty()) {
            const qint64 val = digits.toLongLong();
            formatted = formatGroupedNumber(val);
        }

        if (formatted != raw) {
            edit->blockSignals(true);
            edit->setText(formatted);
            edit->blockSignals(false);
        }

        int newPos = formatted.size();
        int seenRight = 0;
        for (int i = formatted.size() - 1; i >= 0; --i) {
            if (seenRight == digitsRightOfCursor) {
                newPos = i + 1;
                break;
            }
            if (formatted[i].isDigit()) ++seenRight;
            if (i == 0 && seenRight == digitsRightOfCursor) newPos = 0;
        }
        edit->setCursorPosition(qBound(0, newPos, formatted.size()));
    });
}

} // namespace salaryreport::views::ui_utils
