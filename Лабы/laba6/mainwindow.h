#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>
#include <QColor>

class DrawingCanvas;
class QLabel;

// Главное окно связывает кнопки с холстом и обновляет строку состояния.
class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void refreshStatus();

    DrawingCanvas *m_canvas;
    QLabel *m_status;
    QString m_toolName = QStringLiteral("линия");
    QColor m_color = Qt::black;
};

#endif

