#pragma once
#include <QtWidgets>
#include <QPropertyAnimation>

inline QPropertyAnimation *animate(QObject *item, const char *property,
                                   const QVariant &from, const QVariant &to,
                                   int ms, QEasingCurve curve = QEasingCurve::InOutQuad)
{
    auto *animation = new QPropertyAnimation(item, property);
    animation->setDuration(ms);
    animation->setStartValue(from);
    animation->setEndValue(to);
    animation->setEasingCurve(curve);
    return animation;
}

