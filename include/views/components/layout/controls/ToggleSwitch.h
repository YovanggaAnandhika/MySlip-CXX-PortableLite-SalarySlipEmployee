#pragma once

#include <QWidget>

namespace salaryreport::views {

class ToggleSwitch : public QWidget {
    Q_OBJECT
    Q_PROPERTY(qreal knobPos READ knobPos WRITE setKnobPos)
public:
    explicit ToggleSwitch(QWidget* parent = nullptr);

    bool isChecked() const { return checked_; }
    void setChecked(bool checked, bool animate = true);
    qreal knobPos() const { return knobPos_; }
    void setKnobPos(qreal pos);

signals:
    void toggled(bool checked);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    bool checked_{false};
    qreal knobPos_{0.0};
};

} // namespace salaryreport::views
