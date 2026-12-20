#include "chart.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <algorithm>
#include <cmath>

Chart::Chart(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(174);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

// Перестраивает график для валюты, не удаляя её рисунки.
void Chart::setRates(const QString &code, QList<Rate> rates)
{
    m_point = -1;
    m_drag = false;
    m_preview.clear();
    m_code = code;
    m_rates = std::move(rates);
    std::sort(m_rates.begin(), m_rates.end(), [](const Rate &a, const Rate &b) { return a.date < b.date; });
    update();
}

void Chart::setMode(Mode mode)
{
    m_mode = mode;
    m_preview.clear();
    m_drag = false;
    if (mode == Mode::Select) unsetCursor();
    else setCursor(Qt::CrossCursor);
    update();
}

int Chart::drawingCount() const
{
    const auto it = m_drawings.constFind(m_code);
    return it == m_drawings.cend() ? 0 : it->size();
}

QDate Chart::selectedDate() const
{
    return m_point >= 0 && m_point < m_rates.size() ? m_rates.at(m_point).date : QDate{};
}

void Chart::undoDrawing()
{
    auto it = m_drawings.find(m_code);
    if (it != m_drawings.end() && !it->isEmpty()) {
        it->removeLast();
        if (it->isEmpty()) m_drawings.erase(it);
    }
    update();
}

void Chart::clearDrawings()
{
    m_drawings.remove(m_code);
    update();
}

// Разворачивает диапазон дат/курсов и оставляет место для подписей.
Chart::Scale Chart::scale() const
{
    const QRectF box = QRectF(rect()).adjusted(68, 34, -22, -32);
    if (m_rates.isEmpty() || box.isEmpty()) return {};
    double low = m_rates.first().value, high = low;
    for (const Rate &rate : m_rates) {
        low = std::min(low, rate.value);
        high = std::max(high, rate.value);
    }
    const double gap = high > low ? (high-low)*0.10 : std::max(0.000001, std::abs(high)*0.02);
    return {box, qreal(m_rates.first().date.toJulianDay()), qreal(m_rates.last().date.toJulianDay()),
        std::max(0.0, low-gap), high+gap};
}

// X is a fractional Julian day; Y is the rate in rubles, not a screen pixel.
QPointF Chart::Scale::toPixel(const QPointF &anchor) const
{
    const qreal x = lastDay > firstDay ? box.left() + box.width()*(anchor.x()-firstDay)/(lastDay-firstDay)
        : box.center().x();
    const qreal y = box.bottom()-box.height()*(anchor.y()-low)/(high-low);
    return {x, y};
}

QPointF Chart::Scale::toAnchor(const QPointF &pixel) const
{
    const qreal x = std::clamp(pixel.x(), box.left(), box.right());
    const qreal y = std::clamp(pixel.y(), box.top(), box.bottom());
    return { firstDay + (x-box.left())/box.width()*(lastDay-firstDay),
        low + (box.bottom()-y)/box.height()*(high-low) };
}

// Рисует сетку, котировки и разметку разными цветами.
void Chart::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor text = palette().color(QPalette::Text);
    const QColor accent(QStringLiteral("#2982cc"));
    const QColor drawing(QStringLiteral("#e19218"));
    painter.fillRect(rect(), palette().base());
    painter.setPen(text);
    painter.drawText(QRect(10, 4, width()-20, 22), Qt::AlignCenter,
                     QStringLiteral("%1 · руб. за 1 единицу").arg(m_code));
    if (m_rates.isEmpty()) {
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("Нет записей для графика"));
        return;
    }
    const Scale plot = scale();
    const QRectF box = plot.box;
    if (box.isEmpty()) return;
    bool demo = std::any_of(m_rates.cbegin(), m_rates.cend(), [](const Rate &rate) {
        return rate.source == QStringLiteral("Демо");
    });
    for (int i = 0; i <= 4; ++i) {
        const double y = box.top() + i*box.height()/4;
        painter.setPen(palette().color(QPalette::Mid));
        painter.drawLine(QPointF(box.left(),y), QPointF(box.right(),y));
        painter.setPen(text);
        painter.drawText(QRectF(2,y-9,62,18),Qt::AlignVCenter|Qt::AlignRight,
                         QString::number(plot.high - i*(plot.high-plot.low)/4,'g',6));
    }
    painter.drawText(QRectF(box.left(), box.bottom()+6, 90, 20),
                     Qt::AlignLeft, m_rates.first().date.toString(QStringLiteral("dd.MM.yyyy")));
    if (plot.lastDay > plot.firstDay)
        painter.drawText(QRectF(box.right()-90, box.bottom()+6,90,20),
                     Qt::AlignRight, m_rates.last().date.toString(QStringLiteral("dd.MM.yyyy")));
    if (demo) painter.drawText(QRectF(box.left(),box.bottom()+6,box.width(),20),
                               Qt::AlignCenter, QStringLiteral("Есть демоданные"));
    QPolygonF points;
    for (const Rate &rate : m_rates) points << plot.toPixel({qreal(rate.date.toJulianDay()), rate.value});
    painter.setPen(QPen(accent, 2));
    painter.drawPolyline(points);
    painter.setBrush(accent);
    for (const QPointF &point : points) painter.drawEllipse(point,3,3);
    if (m_point >= 0 && m_point < points.size()) {
        const QPointF point = points.at(m_point);
        painter.setPen(QPen(accent, 1, Qt::DashLine));
        painter.drawLine(QPointF(point.x(), box.top()), QPointF(point.x(), box.bottom()));
        painter.setPen(text);
        painter.drawText(QRectF(box.left(), 4, box.width()-5, 22), Qt::AlignRight,
            QStringLiteral("%1: %2").arg(m_rates.at(m_point).date.toString(Qt::ISODate))
                .arg(m_rates.at(m_point).value, 0, 'g', 6));
    }

    if (!plot.canDraw()) {
        if (m_mode != Mode::Select)
            painter.drawText(QRectF(box.left(),box.bottom()+6,box.width(),20), Qt::AlignCenter,
                             QStringLiteral("Для рисования нужны курсы на две разные даты"));
        return;
    }
    painter.save();
    painter.setClipRect(box.adjusted(-1, -1, 1, 1));
    painter.setBrush(Qt::NoBrush);
    auto draw = [&](const Stroke &anchors, Qt::PenStyle style) {
        if (anchors.size() < 2) return;
        QPolygonF vertices;
        for (const QPointF &anchor : anchors) vertices << plot.toPixel(anchor);
        painter.setPen(QPen(drawing, 2, style, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPolyline(vertices);
    };
    auto saved = m_drawings.constFind(m_code);
    if (saved != m_drawings.cend()) for (const Stroke &line : *saved) draw(line, Qt::SolidLine);
    draw(m_preview, Qt::DashLine);
    painter.restore();
}

void Chart::selectPoint(int x)
{
    const Scale plot = scale();
    if (plot.box.isEmpty()) return;
    const qreal day = plot.toAnchor({qreal(x), plot.box.center().y()}).x();
    m_point = 0;
    for (int i = 1; i < m_rates.size(); ++i)
        if (std::abs(qreal(m_rates.at(i).date.toJulianDay()) - day) <
            std::abs(qreal(m_rates.at(m_point).date.toJulianDay()) - day)) m_point = i;
    update();
}

// Хранит отметки в координатах данных, а не зависимых от размера пикселях.
void Chart::updateDrawing(const QPointF &position, const Scale &plot)
{
    if (!plot.canDraw() || m_preview.isEmpty()) return;
    const QPointF anchor = plot.toAnchor(position);
    if (m_mode == Mode::TrendLine) {
        if (m_preview.size() == 1) m_preview.append(anchor);
        else m_preview.last() = anchor;
    } else {
        const QPointF delta = plot.toPixel(anchor) - plot.toPixel(m_preview.last());
        if (delta.manhattanLength() >= 1.0) m_preview.append(anchor);
    }
    update();
}

// Начинает выбор точки либо штрих выбранным инструментом.
void Chart::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) return;
    if (m_mode == Mode::Select) {
        m_drag = true;
        selectPoint(int(event->position().x()));
    } else {
        const Scale plot = scale();
        if (!plot.canDraw() || !plot.box.contains(event->position())) return;
        m_point = -1;
        m_drag = true;
        m_preview = {plot.toAnchor(event->position())};
        update();
    }
}

void Chart::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_drag) return;
    if (m_mode == Mode::Select) selectPoint(int(event->position().x()));
    else updateDrawing(event->position(), scale());
}

void Chart::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !m_drag) return;
    m_drag = false;
    if (m_mode == Mode::Select) selectPoint(int(event->position().x()));
    else {
        const Scale plot = scale();
        updateDrawing(event->position(), plot);
        if (m_preview.size() >= 2 && plot.canDraw()) {
            const QPointF first = plot.toPixel(m_preview.first());
            const bool moved = std::any_of(m_preview.cbegin()+1, m_preview.cend(), [&](const QPointF &anchor) {
                return (plot.toPixel(anchor)-first).manhattanLength() >= 3;
            });
            if (moved) m_drawings[m_code].append(m_preview);
        }
        m_preview.clear();
        update();
    }
}
