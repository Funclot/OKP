#pragma once
#include <QObject>

class HotkeyFilter : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
signals:
    void findRequested();
};
