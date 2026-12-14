#pragma once
#include <QObject>

class DigitFilter : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
signals:
    void blocked(const QString &reason);
    void clicked(const QString &message);
};
