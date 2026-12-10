#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QPointer>
#include <QVBoxLayout>
#include <QWidget>

#include "widgets.h"

// Главное окно опытов с деревом объектов Qt.
class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void moveMovableWidget();
    void deletePanel();
    void demoDetaching();

private:
    void setupUi();
    void setStatus(const QString &text);

    QVBoxLayout *m_rootLayout = nullptr;
    LogLabel *m_status = nullptr;
    LogButton *m_moveButton = nullptr;
    LogButton *m_deleteButton = nullptr;

    // Эти объекты могут исчезнуть, пока само окно продолжает работать.
    QPointer<LogPanel> m_panel;
    QPointer<QVBoxLayout> m_panelLayout;
    QPointer<LogButton> m_movable;
};

#endif

