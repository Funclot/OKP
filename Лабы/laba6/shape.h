#ifndef SHAPE_H
#define SHAPE_H

#include <QColor>
#include <QPoint>

enum class Tool { Line, Rect, Ellipse };

// Данные одной фигуры. Цвет сохраняется вместе с координатами.
struct Shape
{
    Tool tool = Tool::Line;
    QPoint start;
    QPoint end;
    QColor penColor = Qt::black;
    QColor fillColor = Qt::transparent;
    int penWidth = 2;
};

#endif

