#pragma once
#include "rates.h"
#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QWidget>

// Рисует исторические котировки и пользовательские линии поверх графика.
class Chart : public QWidget {
public:
    enum class Mode { Select, TrendLine, Pencil };
    explicit Chart(QWidget *parent);
    void setRates(const QString &code, QList<Rate> rates);
    void setMode(Mode mode);
    void undoDrawing();
    void clearDrawings();
    int drawingCount() const;
    QDate selectedDate() const;
protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
private:
    // Преобразует курс и дату в координаты виджета и обратно.
    struct Scale {
        QRectF box;
        qreal firstDay = 0;
        qreal lastDay = 0;
        qreal low = 0;
        qreal high = 0;
        QPointF toPixel(const QPointF &anchor) const;
        QPointF toAnchor(const QPointF &pixel) const;
        bool canDraw() const { return !box.isEmpty() && lastDay > firstDay; }
    };
    using Stroke = QList<QPointF>;
    Scale scale() const;
    void selectPoint(int x);
    void updateDrawing(const QPointF &position, const Scale &plot);

    int m_point = -1;
    bool m_drag = false;
    Mode m_mode = Mode::Select;
    QString m_code;
    QList<Rate> m_rates;
    Stroke m_preview;
    QHash<QString, QList<Stroke>> m_drawings;
};
