#include "colorwidget.h"
#include <QDebug>
#include <QMouseEvent>
#include <QPainter>
#include <QRandomGenerator>

ColorWidget::ColorWidget(QWidget *parent) : QWidget(parent), m_colors(defaultPalette())
{
    setMinimumSize(320, 220);
    qDebug().noquote() << "[CREATE] ColorWidget, палитра:" << m_colors.size();
}

ColorWidget::~ColorWidget()
{
    qDebug() << "[DESTROY] ColorWidget";
}

QVector<QColor> ColorWidget::defaultPalette()
{
    return {QColor("#e74c3c"), QColor("#e67e22"), QColor("#f1c40f"),
            QColor("#2ecc71"), QColor("#3498db"), QColor("#9b59b6")};
}

QColor ColorWidget::currentColor() const
{
    return m_black ? QColor(Qt::black) : m_colors.at(m_index);
}

void ColorWidget::showColor()
{
    update();
    emit colorChanged(currentColor());
}

void ColorWidget::stepForward()
{
    m_index = (m_index + 1) % m_colors.size();
    m_black = false;
    showColor();
}

void ColorWidget::stepBackward()
{
    m_index = (m_index + m_colors.size() - 1) % m_colors.size();
    m_black = false;
    showColor();
}

void ColorWidget::setRandomColor()
{
    // Выбор отличается от предыдущего, чтобы смена была заметна.
    const int shift = 1 + QRandomGenerator::global()->bounded(int(m_colors.size()) - 1);
    m_index = (m_index + shift) % m_colors.size();
    m_black = false;
    showColor();
}

void ColorWidget::toggleBlink()
{
    m_black = !m_black;
    showColor();
}

void ColorWidget::addColor(const QColor &color)
{
    m_colors.append(color);
    qDebug().noquote() << "[PALETTE] Добавлен" << color.name() << "всего:" << m_colors.size();
}

void ColorWidget::resetPalette()
{
    m_colors = defaultPalette();
    m_index = 0;
    m_black = false;
    showColor();
}

void ColorWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const QColor fill = currentColor();
    painter.fillRect(rect(), fill);
    painter.setPen(fill.lightness() > 140 ? Qt::black : Qt::white);
    painter.drawText(rect(), Qt::AlignCenter, fill.name());
}

void ColorWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        qDebug().noquote() << "[MOUSE] ЛКМ";
        stepForward();
    } else if (event->button() == Qt::RightButton) {
        qDebug().noquote() << "[MOUSE] ПКМ";
        stepBackward();
    } else {
        QWidget::mousePressEvent(event);
        return;
    }
    event->accept();
}

