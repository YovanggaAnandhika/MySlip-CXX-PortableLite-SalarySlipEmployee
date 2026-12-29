#include "views/components/layout/controls/ToggleSwitch.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>

using namespace Qt::StringLiterals;

namespace salaryreport::views {

ToggleSwitch::ToggleSwitch(QWidget* parent) : QWidget(parent) {
    setFixedSize(40, 22);
    setCursor(Qt::PointingHandCursor);
}

void ToggleSwitch::setChecked(bool checked, bool animate) {
    if (checked_ == checked) {
        return;
    }
    checked_ = checked;
    const qreal target = checked_ ? 1.0 : 0.0;
    if (animate) {
        auto* anim = new QPropertyAnimation(this, "knobPos", this);
        anim->setDuration(150);
        anim->setStartValue(knobPos_);
        anim->setEndValue(target);
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    } else {
        setKnobPos(target);
    }
    emit toggled(checked_);
}

void ToggleSwitch::setKnobPos(qreal pos) {
    knobPos_ = pos;
    update();
}

void ToggleSwitch::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QColor trackColor = checked_ ? QColor(u"#2563EB"_s) : QColor(u"#64748B"_s);
    p.setPen(Qt::NoPen);
    p.setBrush(trackColor);
    p.drawRoundedRect(rect(), 11, 11);

    const qreal x = 3.0 + knobPos_ * (width() - 22.0);
    p.setBrush(Qt::white);
    p.drawEllipse(QRectF(x, 3.0, 16.0, 16.0));
}

void ToggleSwitch::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        setChecked(!checked_, true);
    }
    QWidget::mouseReleaseEvent(event);
}

} // namespace salaryreport::views
