#pragma once
#include "rates.h"
#include <QWidget>

// Рисует историю одного курса по списку записей.
class Chart : public QWidget {
public:
    explicit Chart(QWidget *parent);
    void setRates(const QString &code, QList<Rate> rates);
protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
private:
    void selectPoint(int x);
    int m_point = -1;
    bool m_drag = false;
    QString m_code;
    QList<Rate> m_rates;
};
