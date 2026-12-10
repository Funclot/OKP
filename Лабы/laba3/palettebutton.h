#pragma once
#include <QColor>
#include <QPushButton>

// Кнопка хранит один цвет, выбранный для палитры холста.
class PaletteButton : public QPushButton {
    Q_OBJECT
public:
    explicit PaletteButton(const QColor &color, QWidget *parent = nullptr);
    ~PaletteButton() override;
    QColor color() const { return m_value; }

private:
    QColor m_value;
};

