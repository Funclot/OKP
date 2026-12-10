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
private:
    QString m_code;
    QList<Rate> m_rates;
};
