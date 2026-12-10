#ifndef DRAWINGCANVAS_H
#define DRAWINGCANVAS_H

#include <QList>
#include <QWidget>
#include "shape.h"

class QMouseEvent;
class QPainter;

// Холст хранит фигуры, обрабатывает мышь и рисует в paintEvent.
class DrawingCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit DrawingCanvas(QWidget *parent = nullptr);
    void setTool(Tool tool);
    void setColor(const QColor &color);
    void setAntialiasing(bool on);
    void clear();
    int shapeCount() const { return static_cast<int>(m_shapes.size()); }
    bool antialiasing() const { return m_antialiasing; }

signals:
    void shapesChanged(int count);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void drawShape(QPainter &painter, const Shape &shape) const;

    QList<Shape> m_shapes;
    Shape m_current;
    bool m_drawing = false;
    bool m_antialiasing = true;
    Tool m_tool = Tool::Line;
    QColor m_color = Qt::black;
};

#endif

