#include "views/components/common/WorkspaceUiUtils.h"

#include <QClipboard>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace salaryreport::views::ui_utils {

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
    enableTableAutoFit(lineTable);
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

} // namespace salaryreport::views::ui_utils
