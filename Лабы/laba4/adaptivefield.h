#pragma once

#include <QLineEdit>
#include <QPlainTextEdit>

class QResizeEvent;

// Однострочное поле, которое выводит изменения размера в лог.
class AdaptiveLineEdit : public QLineEdit
{
public:
    explicit AdaptiveLineEdit(const QString &label, QWidget *parent = nullptr);
    void setHorizontalPolicy(QSizePolicy::Policy policy);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QString m_label;
};

// Многострочное поле с переключаемой вертикальной политикой.
class AdaptiveTextEdit : public QPlainTextEdit
{
public:
    explicit AdaptiveTextEdit(const QString &label, QWidget *parent = nullptr);
    void setVerticalPolicy(QSizePolicy::Policy policy);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QString m_label;
};
