#include "palettebutton.h"
#include <QDebug>

PaletteButton::PaletteButton(const QColor &color, QWidget *parent)
    : QPushButton(color.name(), parent), m_value(color)
{
    setStyleSheet(QStringLiteral("QPushButton { background: %1; color: %2; padding: 5px; }")
                      .arg(color.name(), color.lightness() > 140 ? "black" : "white"));
    qDebug().noquote() << "[CREATE] PaletteButton" << m_value.name();
}

PaletteButton::~PaletteButton()
{
    qDebug().noquote() << "[DESTROY] PaletteButton" << m_value.name();
}

