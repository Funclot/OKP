#pragma once
#include "animation.h"

class FadeDialog : public QDialog
{
public:
    explicit FadeDialog(QWidget *parent) : QDialog(parent)
    {
        setWindowTitle("Диалог");
        auto *layout = new QVBoxLayout(this);
        layout->addWidget(new QLabel("Плавное появление и закрытие окна", this));
        auto *button = new QPushButton("Закрыть", this);
        layout->addWidget(button);
        connect(button, &QPushButton::clicked, this, &FadeDialog::reject);
        resize(340, 110);
    }
    void showAnimated()
    {
        if (isVisible()) { raise(); return; }
        setWindowOpacity(0);
        show();
        animate(this, "windowOpacity", 0.0, 1.0, 300)->start(QAbstractAnimation::DeleteWhenStopped);
    }
    void reject() override { closeAnimated(); }
protected:
    void closeEvent(QCloseEvent *event) override
    {
        event->ignore();
        closeAnimated();
    }
private:
    void closeAnimated()
    {
        if (closing) return;
        closing = true;
        auto *fade = animate(this, "windowOpacity", windowOpacity(), 0.0, 260);
        connect(fade, &QPropertyAnimation::finished, this, [this] {
            hide();
            closing = false;
        });
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    }
    bool closing = false;
};

