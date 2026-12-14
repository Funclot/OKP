#pragma once
#include "animation.h"

class Spinner : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int angle READ angle WRITE setAngle NOTIFY angleChanged)
    Q_PROPERTY(QColor spinColor READ spinColor WRITE setSpinColor NOTIFY spinColorChanged)
public:
    Spinner(QWidget *parent) : QWidget(parent)
    {
        setFixedSize(96, 96);
        opacity = new QGraphicsOpacityEffect(this);
        opacity->setOpacity(0);
        setGraphicsEffect(opacity);
        spin = animate(this, "angle", 0, 360, 1200, QEasingCurve::Linear);
        spin->setParent(this);
        spin->setLoopCount(-1);
    }
    bool running() const { return spin->state() == QAbstractAnimation::Running; }
    void toggle()
    {
        const bool start = !running();
        if (start) spin->start(); else spin->stop();
        animate(opacity, "opacity", opacity->opacity(), start ? 1.0 : 0.0, 220)
            ->start(QAbstractAnimation::DeleteWhenStopped);
    }
    int angle() const { return degrees; }
    QColor spinColor() const { return color; }
    void setAngle(int value)
    {
        degrees = value;
        update();
        emit angleChanged();
    }
    void setSpinColor(const QColor &value)
    {
        color = value;
        update();
        emit spinColorChanged();
    }
signals:
    void angleChanged();
    void spinColorChanged();
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(48, 48);
        painter.rotate(degrees);
        painter.setPen(Qt::NoPen);
        for (int i = 0; i < 12; ++i) {
            QColor shade = color;
            shade.setAlpha(40 + i * 19);
            painter.setBrush(shade);
            painter.drawEllipse(QPoint(0, -34), 4, 4);
            painter.rotate(30);
        }
    }
private:
    int degrees = 0;
    QColor color = QColor("#3498db");
    QPropertyAnimation *spin;
    QGraphicsOpacityEffect *opacity;
};

