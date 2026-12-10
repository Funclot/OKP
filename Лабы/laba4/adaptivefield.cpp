#include "adaptivefield.h"

#include <QDebug>
#include <QResizeEvent>

AdaptiveLineEdit::AdaptiveLineEdit(const QString &label, QWidget *parent)
    : QLineEdit(parent), m_label(label)
{
    qDebug().noquote() << "[CREATE]" << m_label;
}

// Меняем только горизонтальную ось, не затрагивая вертикальную.
void AdaptiveLineEdit::setHorizontalPolicy(QSizePolicy::Policy policy)
{
    auto size = sizePolicy();
    size.setHorizontalPolicy(policy);
    setSizePolicy(size);
    updateGeometry();
}

void AdaptiveLineEdit::resizeEvent(QResizeEvent *event)
{
    QLineEdit::resizeEvent(event);
    qDebug().noquote() << "[RESIZE]" << m_label << "->" << event->size();
}

AdaptiveTextEdit::AdaptiveTextEdit(const QString &label, QWidget *parent)
    : QPlainTextEdit(parent), m_label(label)
{
    qDebug().noquote() << "[CREATE]" << m_label;
}

// После изменения политики просим layout пересчитать размеры.
void AdaptiveTextEdit::setVerticalPolicy(QSizePolicy::Policy policy)
{
    auto size = sizePolicy();
    size.setVerticalPolicy(policy);
    setSizePolicy(size);
    updateGeometry();
}

void AdaptiveTextEdit::resizeEvent(QResizeEvent *event)
{
    QPlainTextEdit::resizeEvent(event);
    qDebug().noquote() << "[RESIZE]" << m_label << "->" << event->size();
}
