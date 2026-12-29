#pragma once

#include "views/theme/SalaryTheme.h"

#include <QAction>
#include <QColor>
#include <QGuiApplication>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QtMath>
#include <functional>

namespace salaryreport::views {

enum class IconKind { Sun, Moon, Database, Logout, Sidebar, Eye, EyeOff, Building };

inline QPixmap renderHiDpiPixmap(int logicalSize, qreal dpr, const std::function<void(QPainter&, int)>& drawFn) {
    const qreal scale = dpr > 0.0 ? dpr : qApp->devicePixelRatio();
    const int px = qRound(logicalSize * scale);
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(scale);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    drawFn(p, logicalSize);
    return pm;
}

inline QIcon renderHiDpiIcon(int logicalSize, const std::function<void(QPainter&, int)>& drawFn) {
    QIcon icon;
    for (const qreal dpr : {1.0, 2.0}) {
        icon.addPixmap(renderHiDpiPixmap(logicalSize, dpr, drawFn));
    }
    return icon;
}

inline QIcon makeVectorIcon(IconKind kind, const QColor& color, int size = 18) {
    return renderHiDpiIcon(size, [kind, color](QPainter& p, int sz) {
        QPen pen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const qreal c = sz / 2.0;

        switch (kind) {
        case IconKind::Sun: {
            p.drawEllipse(QPointF(c, c), 3.6, 3.6);
            for (int i = 0; i < 8; ++i) {
                const qreal a = i * 0.785398;
                p.drawLine(QPointF(c + 5.6 * qCos(a), c + 5.6 * qSin(a)),
                           QPointF(c + 7.4 * qCos(a), c + 7.4 * qSin(a)));
            }
            break;
        }
        case IconKind::Moon: {
            QPainterPath path;
            path.addEllipse(QPointF(c, c), 6.5, 6.5);
            QPainterPath cut;
            cut.addEllipse(QPointF(c + 3.2, c - 2.2), 5.5, 5.5);
            p.setBrush(color);
            p.setPen(Qt::NoPen);
            p.drawPath(path.subtracted(cut));
            break;
        }
        case IconKind::Database: {
            p.drawEllipse(QRectF(3.5, 2.5, sz - 7.0, 4.2));
            p.drawLine(QPointF(3.5, 4.6), QPointF(3.5, sz - 4.6));
            p.drawLine(QPointF(sz - 3.5, 4.6), QPointF(sz - 3.5, sz - 4.6));
            p.drawArc(QRectF(3.5, sz - 6.7, sz - 7.0, 4.2), 180 * 16, 180 * 16);
            p.drawArc(QRectF(3.5, c - 2.1, sz - 7.0, 4.2), 180 * 16, 180 * 16);
            break;
        }
        case IconKind::Logout: {
            p.drawLine(QPointF(7.5, 3.5), QPointF(3.5, 3.5));
            p.drawLine(QPointF(3.5, 3.5), QPointF(3.5, sz - 3.5));
            p.drawLine(QPointF(3.5, sz - 3.5), QPointF(7.5, sz - 3.5));
            p.drawLine(QPointF(7.0, c), QPointF(sz - 3.5, c));
            p.drawLine(QPointF(sz - 6.5, c - 3.0), QPointF(sz - 3.5, c));
            p.drawLine(QPointF(sz - 6.5, c + 3.0), QPointF(sz - 3.5, c));
            break;
        }
        case IconKind::Sidebar: {
            p.drawRoundedRect(QRectF(2.5, 3.5, sz - 5.0, sz - 7.0), 2.0, 2.0);
            p.drawLine(QPointF(7.0, 3.5), QPointF(7.0, sz - 3.5));
            break;
        }
        case IconKind::Eye:
        case IconKind::EyeOff: {
            QPainterPath eyePath;
            eyePath.moveTo(2.0, c);
            eyePath.quadTo(c, 3.0, sz - 2.0, c);
            eyePath.quadTo(c, sz - 3.0, 2.0, c);
            p.drawPath(eyePath);
            p.drawEllipse(QPointF(c, c), 2.2, 2.2);
            if (kind == IconKind::EyeOff) {
                p.drawLine(QPointF(3.0, sz - 3.0), QPointF(sz - 3.0, 3.0));
            }
            break;
        }
        case IconKind::Building: {
            p.drawRoundedRect(QRectF(3.5, 2.5, sz - 7.0, sz - 5.0), 1.5, 1.5);
            p.drawLine(QPointF(6.5, 6.0), QPointF(7.5, 6.0));
            p.drawLine(QPointF(10.5, 6.0), QPointF(11.5, 6.0));
            p.drawLine(QPointF(6.5, 9.2), QPointF(7.5, 9.2));
            p.drawLine(QPointF(10.5, 9.2), QPointF(11.5, 9.2));
            p.drawLine(QPointF(8.0, sz - 2.5), QPointF(8.0, sz - 5.5));
            p.drawLine(QPointF(10.0, sz - 2.5), QPointF(10.0, sz - 5.5));
            break;
        }
        }
    });
}

inline QAction* attachPasswordToggle(QLineEdit* edit, const QColor& color = QColor(0x94, 0xA3, 0xB8)) {
    if (!edit) return nullptr;
    edit->setEchoMode(QLineEdit::Password);
    auto* action = edit->addAction(makeVectorIcon(IconKind::Eye, color, 16), QLineEdit::TrailingPosition);
    action->setToolTip(QStringLiteral("Lihat kata sandi"));
    action->setProperty("eyeColor", color);
    QObject::connect(action, &QAction::triggered, edit, [edit, action]() {
        const bool hidden = (edit->echoMode() == QLineEdit::Password);
        edit->setEchoMode(hidden ? QLineEdit::Normal : QLineEdit::Password);
        const QColor c = action->property("eyeColor").value<QColor>();
        action->setIcon(makeVectorIcon(hidden ? IconKind::EyeOff : IconKind::Eye, c, 16));
        action->setToolTip(hidden ? QStringLiteral("Sembunyikan kata sandi") : QStringLiteral("Lihat kata sandi"));
    });
    return action;
}

class ModernIconButton : public QPushButton {
    Q_OBJECT
public:
    ModernIconButton(IconKind kind, const QString& badgeText, const QString& tooltip, QWidget* parent = nullptr)
        : QPushButton(parent), kind_(kind), badgeText_(badgeText) {
        setObjectName(QStringLiteral("ModernIconBtn"));
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::PointingHandCursor);
        setToolTip(tooltip);
        setFixedSize(badgeText.isEmpty() ? 36 : 42, 36);
        setStyleSheet(QStringLiteral(
            "QPushButton#ModernIconBtn { background: transparent; border: none; outline: none; padding: 0px; }"
            "QPushButton#ModernIconBtn:hover { background: rgba(148, 163, 184, 0.16); border-radius: 8px; }"));

        iconLbl_ = new QLabel(this);
        iconLbl_->setFixedSize(20, 20);
        iconLbl_->setAttribute(Qt::WA_TransparentForMouseEvents);
        iconLbl_->move((width() - 20) / 2, (height() - 20) / 2);

        if (!badgeText_.isEmpty()) {
            badgeLbl_ = new QLabel(badgeText_, this);
            badgeLbl_->setAlignment(Qt::AlignCenter);
            badgeLbl_->setFixedSize(20, 13);
            badgeLbl_->setAttribute(Qt::WA_TransparentForMouseEvents);
            badgeLbl_->move(width() - 21, height() - 14);
        }
    }

    void setIconKind(IconKind kind) { kind_ = kind; }

    void applyTheme(ThemeMode mode) {
        const auto c = SalaryTheme::colors(mode);
        const QString hoverBg = (mode == ThemeMode::Dark) ? QStringLiteral("rgba(255,255,255,0.08)")
                                                          : QStringLiteral("rgba(15,23,42,0.06)");
        setStyleSheet(QStringLiteral("QPushButton { background: transparent; border: none; border-radius: 6px; padding: 0px; } "
                                     "QPushButton:hover { background-color: %1; }")
                          .arg(hoverBg));
        iconLbl_->setPixmap(makeVectorIcon(kind_, c.textPrimary, 18).pixmap(18, 18));
        if (badgeLbl_) {
            const QString border = (mode == ThemeMode::Dark) ? QStringLiteral("rgba(255,255,255,0.28)")
                                                             : QStringLiteral("rgba(15,23,42,0.25)");
            badgeLbl_->setStyleSheet(
                QStringLiteral("QLabel { background-color: #09090B; color: #FFFFFF; border: 1px solid %1; "
                               "border-radius: 4px; font-size: 8px; font-weight: 800; padding: 0px; }")
                    .arg(border));
        }
    }

private:
    IconKind kind_;
    QString badgeText_;
    QLabel* iconLbl_{nullptr};
    QLabel* badgeLbl_{nullptr};
};

} // namespace salaryreport::views
