#ifndef WIDGETS_H
#define WIDGETS_H

#include <QDebug>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

// Метка, которая пишет в журнал при создании и удалении.
class LogLabel : public QLabel
{
public:
    explicit LogLabel(const QString &text, QWidget *parent = nullptr)
        : QLabel(text, parent), m_name(text)
    {
        qDebug() << "[CREATE] LogLabel" << m_name;
    }

    ~LogLabel() override { qDebug() << "[DESTROY] LogLabel" << m_name; }

private:
    const QString m_name;
};

// Кнопка хранит исходное имя, даже если её надпись изменится.
class LogButton : public QPushButton
{
public:
    explicit LogButton(const QString &text, QWidget *parent = nullptr)
        : QPushButton(text, parent), m_name(text)
    {
        qDebug() << "[CREATE] LogButton" << m_name;
    }

    ~LogButton() override { qDebug() << "[DESTROY] LogButton" << m_name; }

private:
    const QString m_name;
};

// Поле ввода показывает, что у окна могут быть дети разных типов.
class LogLineEdit : public QLineEdit
{
public:
    explicit LogLineEdit(QWidget *parent = nullptr) : QLineEdit(parent)
    {
        qDebug() << "[CREATE] LogLineEdit";
    }

    ~LogLineEdit() override { qDebug() << "[DESTROY] LogLineEdit"; }
};

// Панель-владелец для вложенных виджетов.
class LogPanel : public QFrame
{
public:
    explicit LogPanel(const QString &name, QWidget *parent = nullptr)
        : QFrame(parent)
    {
        setObjectName(name);
        setFrameShape(StyledPanel);
        qDebug() << "[CREATE] LogPanel" << objectName();
    }

    ~LogPanel() override { qDebug() << "[DESTROY] LogPanel" << objectName(); }
};

#endif

