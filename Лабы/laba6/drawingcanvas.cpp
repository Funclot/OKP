#include "drawingcanvas.h"
#include <QDebug>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>

namespace {
constexpr int FILL_ALPHA = 60;
}

DrawingCanvas::DrawingCanvas(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(480, 360);
    QPalette colors = palette();
    colors.setColor(QPalette::Window, Qt::white);
    setPalette(colors);
    setAutoFillBackground(true);
    qDebug() << "[CREATE] DrawingCanvas";
}

void DrawingCanvas::setTool(Tool tool)
{
    m_tool = tool;
    qDebug() << "[TOOL]" << static_cast<int>(tool);
}

void DrawingCanvas::setColor(const QColor &color)
{
    m_color = color;
    qDebug() << "[COLOR]" << color.name();
}

void DrawingCanvas::setAntialiasing(bool on)
{
    m_antialiasing = on;
    qDebug() << "[AA]" << on;
    update();
}

void DrawingCanvas::clear()
{
    m_shapes.clear();
    m_drawing = false;
    qDebug() << "[CLEAR]";
    emit shapesChanged(0);
    update();
}

void DrawingCanvas::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, m_antialiasing);
    for (const Shape &shape : m_shapes)
        drawShape(painter, shape);
    if (m_drawing)
        drawShape(painter, m_current);

    qDebug() << "[PAINT] shapes:" << shapeCount()
             << (m_drawing ? "+ preview" : "") << "| AA:" << m_antialiasing;
}

// Отдельно задаём перо и кисть для каждой фигуры.
void DrawingCanvas::drawShape(QPainter &painter, const Shape &shape) const
{
    painter.setPen(QPen(shape.penColor, shape.penWidth));
    const QRect rect = QRect(shape.start, shape.end).normalized();
    switch (shape.tool) {
    case Tool::Line:
        painter.setBrush(Qt::NoBrush);
        painter.drawLine(shape.start, shape.end);
        break;
    case Tool::Rect:
        painter.setBrush(QBrush(shape.fillColor));
        painter.drawRect(rect);
        break;
    case Tool::Ellipse:
        painter.setBrush(QBrush(shape.fillColor));
        painter.drawEllipse(rect);
        break;
    }
}

// При нажатии запоминаем свойства новой фигуры.
void DrawingCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    m_drawing = true;
    m_current = Shape{};
    m_current.tool = m_tool;
    m_current.penColor = m_color;
    m_current.fillColor = m_color;
    m_current.fillColor.setAlpha(FILL_ALPHA);
    m_current.start = event->position().toPoint();
    m_current.end = m_current.start;
    qDebug() << "[MOUSE] press" << m_current.start;
    update();
}

// Пока мышь движется, изменяется конец только временной фигуры.
void DrawingCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_drawing || !event->buttons().testFlag(Qt::LeftButton)) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    m_current.end = event->position().toPoint();
    update();
}

// Добавляем фигуру в постоянный список только при отпускании ЛКМ.
void DrawingCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !m_drawing) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    m_current.end = event->position().toPoint();
    m_shapes.append(m_current);
    m_drawing = false;
    qDebug() << "[MOUSE] release" << m_current.end << "| shapes:" << shapeCount();
    emit shapesChanged(shapeCount());
    update();
}

