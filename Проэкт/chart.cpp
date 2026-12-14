#include "chart.h"
#include <QPainter>
#include <QMouseEvent>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

Chart::Chart(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(174);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void Chart::setRates(const QString &code, QList<Rate> rates)
{
    m_point = -1; m_code = code;
    m_rates = rates;
    std::reverse(m_rates.begin(), m_rates.end());
    update();
}

void Chart::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor text = palette().color(QPalette::Text);
    const QColor accent(QStringLiteral("#2982cc"));
    painter.fillRect(rect(), palette().base());
    painter.setPen(text);
    painter.drawText(QRect(10, 4, width()-20, 22), Qt::AlignCenter,
                     QStringLiteral("%1 · руб. за 1 единицу").arg(m_code));
    if (m_rates.isEmpty()) {
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("Нет записей для графика"));
        return;
    }
    const QRectF box = QRectF(rect()).adjusted(68, 34, -22, -32);
    if (box.width() <= 0 || box.height() <= 0) return;
    double low = m_rates.first().value, high = low;
    bool demo = false;
    for (const Rate &rate : m_rates) {
        low = std::min(low, rate.value);
        high = std::max(high, rate.value);
        demo = demo || rate.source == QStringLiteral("Демо");
    }
    const double gap = high > low ? (high-low)*0.10 : std::max(0.000001, std::abs(high)*0.02);
    low -= gap;
    high += gap;
    const QDate first = m_rates.first().date;
    const qint64 days = first.daysTo(m_rates.last().date);
    for (int i = 0; i <= 4; ++i) {
        const double y = box.top() + i*box.height()/4;
        painter.setPen(palette().color(QPalette::Mid));
        painter.drawLine(QPointF(box.left(),y), QPointF(box.right(),y));
        painter.setPen(text);
        painter.drawText(QRectF(2,y-9,62,18),Qt::AlignVCenter|Qt::AlignRight,
                         QString::number(high - i*(high-low)/4,'g',6));
    }
    painter.drawText(QRectF(box.left(), box.bottom()+6, 90, 20),
                     Qt::AlignLeft, first.toString(QStringLiteral("dd.MM.yyyy")));
    if (days > 0) painter.drawText(QRectF(box.right()-90, box.bottom()+6,90,20),
                     Qt::AlignRight, m_rates.last().date.toString(QStringLiteral("dd.MM.yyyy")));
    if (demo) painter.drawText(QRectF(box.left(),box.bottom()+6,box.width(),20),
                               Qt::AlignCenter, QStringLiteral("Есть демоданные"));
    QPolygonF points;
    for (const Rate &rate : m_rates) {
        const double x = days > 0 ? box.left()+box.width()*first.daysTo(rate.date)/days : box.center().x();
        const double y = box.bottom()-box.height()*(rate.value-low)/(high-low);
        points << QPointF(x,y);
    }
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
            QStringLiteral("%1: %2").arg(dateText(m_rates.at(m_point).date))
                .arg(m_rates.at(m_point).value, 0, 'g', 6));
    }
}

void Chart::selectPoint(int x)
{
    if (m_rates.isEmpty() || width() <= 90) return;
    const auto first = m_rates.first().date;
    const auto days = first.daysTo(m_rates.last().date);
    const double day = double(x - 68) * days / (width() - 90);
    m_point = 0;
    for (int i = 1; i < m_rates.size(); ++i)
        if (std::abs(first.daysTo(m_rates.at(i).date) - day) <
            std::abs(first.daysTo(m_rates.at(m_point).date) - day)) m_point = i;
    update();
}

void Chart::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) { m_drag = true; selectPoint(int(event->position().x())); }
}
void Chart::mouseMoveEvent(QMouseEvent *event)
{
    if (m_drag) selectPoint(int(event->position().x()));
}
void Chart::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) { selectPoint(int(event->position().x())); m_drag = false; }
}