#pragma once
#include <QColor>
#include <QVector>
#include <QWidget>

// Холст хранит палитру и отправляет сигнал о видимом цвете.
class ColorWidget : public QWidget {
    Q_OBJECT
public:
    explicit ColorWidget(QWidget *parent = nullptr);
    ~ColorWidget() override;
    QColor currentColor() const;
    void stepForward();
    void stepBackward();
    void setRandomColor();
    void toggleBlink();
    void addColor(const QColor &color);
    void resetPalette();
    int colorCount() const { return m_colors.size(); }

signals:
    void colorChanged(const QColor &color);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    QVector<QColor> m_colors;
    int m_index = 0;
    bool m_black = false;
    static QVector<QColor> defaultPalette();
    void showColor();
};

