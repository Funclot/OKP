#pragma once
#include <QMetaObject>
#include <QPointer>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include "palettebutton.h"

class ColorWidget;
class QGridLayout;
class QLabel;
class QHBoxLayout;
class QPushButton;

// Окно управляет таймером, холстом и динамической палитрой.
class MainWindow : public QWidget {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    enum class Mode { Cycle, Random, Blink };
    Mode m_mode = Mode::Cycle;
    bool m_alt = false;
    QTimer m_timer;
    ColorWidget *m_canvas;
    QLabel *m_status;
    QLabel *m_info;
    QGridLayout *m_grid;
    QMetaObject::Connection m_timeoutConn;
    QMetaObject::Connection m_colorConn;
    QVector<QPointer<PaletteButton>> m_buttons;
    QVector<QMetaObject::Connection> m_links;

    QPushButton *button(QHBoxLayout *row, const QString &name, const QString &text);
    QString modeName() const;
    void updateInfo();
    void toggleTimer();
    void nextMode();
    void changeInterval(int delta);
    void reconnectTimer();
    void logTick() const;
    void reconnectColor();
    void addButton();
    void clearButtons();
};

