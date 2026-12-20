#pragma once
#include <QDialog>
#include <QObject>
#include <QWidget>
class QPropertyAnimation;
class QCloseEvent;
class QLabel;

// Фильтрует недопустимые клавиши редактора и подсвечивает фокус мыши.
class NumericFilter : public QObject {
public:
    using QObject::QObject;
    static void attach(QWidget *spin);
protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
};

// Показывает фоновую загрузку без блокировки цикла событий.
class Spinner : public QWidget {
    Q_OBJECT
    Q_PROPERTY(int angle READ angle WRITE setAngle NOTIFY angleChanged)
public:
    explicit Spinner(QWidget *parent);
    int angle() const { return m_angle; }
    void setAngle(int next);
    void setBusy(bool busy);
signals:
    void angleChanged();
protected:
    void paintEvent(QPaintEvent *) override;
private:
    int m_angle = 0;
    QPropertyAnimation *m_spin;
};

// Диалог, который плавно появляется и закрывается.
class FadeDialog : public QDialog {
public:
    explicit FadeDialog(QWidget *parent);
    void done(int result) override;
protected:
    void showEvent(QShowEvent *event) override;
private:
    QPropertyAnimation *m_fade;
    bool m_closing = false;
};

void toast(QWidget *parent, const QString &message);

