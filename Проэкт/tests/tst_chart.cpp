#include "chart.h"

#include <QApplication>
#include <QImage>
#include <QMouseEvent>
#include <QtTest>

namespace {
QList<Rate> history(const QString &code)
{
    return {{QDate(2025, 1, 21), code, 101.45, {}},
            {QDate(2025, 1, 11), code, 104.12, {}},
            {QDate(2025, 1, 1), code, 99.87, {}}};
}

void pointer(Chart &chart, QEvent::Type type, QPointF pos)
{
    const auto button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    const auto buttons = type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent event(type, pos, chart.mapToGlobal(pos.toPoint()), button, buttons, Qt::NoModifier);
    QCoreApplication::sendEvent(&chart, &event);
}

void stroke(Chart &chart, std::initializer_list<QPointF> points)
{
    auto point = points.begin();
    pointer(chart, QEvent::MouseButtonPress, *point++);
    while (point + 1 < points.end()) pointer(chart, QEvent::MouseMove, *point++);
    pointer(chart, QEvent::MouseButtonRelease, *point);
}

QImage shot(Chart &chart)
{
    chart.ensurePolished();
    QImage image(chart.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    chart.render(&image);
    return image;
}

bool orange(QRgb pixel)
{
    return qRed(pixel) > 180 && qGreen(pixel) > 105 && qGreen(pixel) < 172 && qBlue(pixel) < 85;
}

bool orangeNear(const QImage &image, int x, int y, int radius = 4)
{
    for (int j = qMax(0,y-radius); j < qMin(image.height(),y+radius+1); ++j)
        for (int i = qMax(0,x-radius); i < qMin(image.width(),x+radius+1); ++i)
            if (orange(image.pixel(i,j))) return true;
    return false;
}
}

// Exercises real pointer input and rendering without accessing user data.
class ChartTest : public QObject {
    Q_OBJECT
private slots:
    void normalModeSelectsPoint()
    {
        Chart chart(nullptr);
        chart.resize(400, 235);
        chart.setRates(QStringLiteral("USD"), history(QStringLiteral("USD")));
        stroke(chart, {{69, 100}, {377, 100}});
        QCOMPARE(chart.selectedDate(), QDate(2025, 1, 21));
        QCOMPARE(chart.drawingCount(), 0);
    }

    void trendLinePreviewAndResize()
    {
        Chart chart(nullptr);
        chart.resize(400, 232);
        chart.setRates(QStringLiteral("USD"), history(QStringLiteral("USD")));
        chart.setMode(Chart::Mode::TrendLine);
        pointer(chart, QEvent::MouseButtonPress, {99, 67});
        pointer(chart, QEvent::MouseMove, {347, 167});
        QVERIFY(orangeNear(shot(chart), 223, 117, 10));
        QCOMPARE(chart.drawingCount(), 0);
        pointer(chart, QEvent::MouseButtonRelease, {347, 167});
        QCOMPARE(chart.drawingCount(), 1);
        QVERIFY(orangeNear(shot(chart), 223, 117));
        chart.resize(660, 332);
        QVERIFY(orangeNear(shot(chart), 353, 167));
        chart.undoDrawing();
        QCOMPARE(chart.drawingCount(), 0);
        QVERIFY(!orangeNear(shot(chart), 353, 167));
    }

    void pencilAndLineHaveSharedHistoryPerCurrency()
    {
        const QString usd = QStringLiteral("USD"), eur = QStringLiteral("EUR");
        Chart chart(nullptr);
        chart.resize(700, 420);
        chart.setRates(usd, history(usd));
        chart.setMode(Chart::Mode::TrendLine);
        stroke(chart, {{120, 310}, {625, 196}});
        chart.setMode(Chart::Mode::Pencil);
        stroke(chart, {{108, 167}, {190, 122}, {289, 185}, {388, 95}, {470, 120}, {535, 75}});
        QCOMPARE(chart.drawingCount(), 2);
        QVERIFY(orangeNear(shot(chart), 289, 185));
        const QString capture = qEnvironmentVariable("CURRENCY_CHART_CAPTURE");
        if (!capture.isEmpty()) QVERIFY2(shot(chart).save(capture), qPrintable(capture));

        chart.setRates(eur, history(eur));
        QCOMPARE(chart.drawingCount(), 0);
        stroke(chart, {{84, 125}, {130, 100}, {179, 122}});
        QCOMPARE(chart.drawingCount(), 1);
        chart.clearDrawings();
        QCOMPARE(chart.drawingCount(), 0);
        chart.setRates(usd, history(usd));
        QCOMPARE(chart.drawingCount(), 2);
        chart.undoDrawing();
        QCOMPARE(chart.drawingCount(), 1);
        QVERIFY(!orangeNear(shot(chart), 289, 185));
        chart.clearDrawings();
        QCOMPARE(chart.drawingCount(), 0);
    }

    void noDrawingWithoutTwoDates()
    {
        Chart chart(nullptr);
        chart.resize(400, 232);
        auto rates = history(QStringLiteral("USD"));
        rates.resize(1);
        chart.setRates(QStringLiteral("USD"), rates);
        chart.setMode(Chart::Mode::Pencil);
        stroke(chart, {{98, 65}, {129, 83}, {230, 115}});
        QCOMPARE(chart.drawingCount(), 0);
        chart.setRates(QStringLiteral("USD"), history(QStringLiteral("USD")));
        stroke(chart, {{5, 5}, {129, 83}, {230, 115}});
        QCOMPARE(chart.drawingCount(), 0);
        stroke(chart, {{129, 83}, {129, 83}});
        QCOMPARE(chart.drawingCount(), 0);
    }
};

QTEST_MAIN(ChartTest)
#include "tst_chart.moc"
